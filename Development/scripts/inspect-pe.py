#!/usr/bin/env python3
"""Static PE inspector for the original IE11 binaries.

Pure-stdlib PE parser used to document what the original Internet Explorer 11
files actually are (architecture, subsystem, imports, resources, version info)
without modifying them.  Read-only: the script never writes to the input.

Usage:  python3 Development/scripts/inspect-pe.py Original/ie11 [--json]
"""

from __future__ import annotations

import json
import os
import struct
import sys

# ---------------------------------------------------------------------------
# Minimal PE parser
# ---------------------------------------------------------------------------

MACHINE = {
    0x014C: "IMAGE_FILE_MACHINE_I386 (x86)",
    0x8664: "IMAGE_FILE_MACHINE_AMD64 (x64)",
    0xAA64: "IMAGE_FILE_MACHINE_ARM64",
}

SUBSYSTEM = {
    2: "IMAGE_SUBSYSTEM_WINDOWS_GUI",
    3: "IMAGE_SUBSYSTEM_WINDOWS_CUI",
}


def read_u16(buf, off):
    return struct.unpack_from("<H", buf, off)[0]


def read_u32(buf, off):
    return struct.unpack_from("<I", buf, off)[0]


def read_u64(buf, off):
    return struct.unpack_from("<Q", buf, off)[0]


def cstr(buf, off):
    end = buf.find(b"\x00", off)
    if end < 0:
        end = len(buf)
    return buf[off:end].decode("latin-1", "replace")


class PE:
    def __init__(self, path):
        self.path = path
        with open(path, "rb") as fh:
            self.buf = fh.read()
        self.sections = []
        self.imports = {}
        self.exports = []
        self.version = {}
        self._parse()

    # -- parsing ---------------------------------------------------------
    def _parse(self):
        buf = self.buf
        if buf[:2] != b"MZ":
            raise ValueError("not an MZ executable")
        self.pe_off = read_u32(buf, 0x3C)
        if buf[self.pe_off : self.pe_off + 4] != b"PE\x00\x00":
            raise ValueError("not a PE image")
        coff = self.pe_off + 4
        self.machine = read_u16(buf, coff)
        self.num_sections = read_u16(buf, coff + 2)
        self.timestamp = read_u32(buf, coff + 4)
        self.characteristics = read_u16(buf, coff + 18)
        self.opt_off = coff + 20
        self.magic = read_u16(buf, self.opt_off)
        self.pe32plus = self.magic == 0x20B
        self.linker_major = buf[self.opt_off + 2]
        self.linker_minor = buf[self.opt_off + 3]

        if self.pe32plus:
            self.image_base = read_u64(buf, self.opt_off + 24)
            self.num_rva = read_u32(buf, self.opt_off + 108)
        else:
            self.image_base = read_u32(buf, self.opt_off + 28)
            self.num_rva = read_u32(buf, self.opt_off + 92)

        self.subsystem = read_u16(buf, self.opt_off + 68)
        self.dll_characteristics = read_u16(buf, self.opt_off + 70)

        size_opt = read_u16(buf, coff + 16)
        sec_off = self.opt_off + size_opt
        for i in range(self.num_sections):
            o = sec_off + i * 40
            name = buf[o : o + 8].rstrip(b"\x00").decode("latin-1", "replace")
            vsize = read_u32(buf, o + 8)
            vaddr = read_u32(buf, o + 12)
            rawsize = read_u32(buf, o + 16)
            rawptr = read_u32(buf, o + 20)
            chars = read_u32(buf, o + 36)
            self.sections.append(
                {
                    "name": name,
                    "vaddr": vaddr,
                    "vsize": vsize,
                    "rawsize": rawsize,
                    "rawptr": rawptr,
                    "chars": chars,
                }
            )

        # data directories (index -> (rva, size))
        if self.pe32plus:
            dd_off = self.opt_off + 112
        else:
            dd_off = self.opt_off + 96
        self.datadirs = []
        for i in range(16):
            self.datadirs.append((read_u32(buf, dd_off + i * 8), read_u32(buf, dd_off + i * 8 + 4)))

        self._parse_imports()
        self._parse_exports()
        self._parse_version()

    def rva_to_off(self, rva):
        for s in self.sections:
            if s["vaddr"] <= rva < s["vaddr"] + max(s["vsize"], s["rawsize"]):
                return s["rawptr"] + (rva - s["vaddr"])
        return None

    def _parse_imports(self):
        rva, size = self.datadirs[1]
        if not rva:
            return
        off = self.rva_to_off(rva)
        if off is None:
            return
        buf = self.buf
        idx = 0
        while True:
            o = off + idx * 20
            ilt = read_u32(buf, o)
            name_rva = read_u32(buf, o + 12)
            iat = read_u32(buf, o + 16)
            if name_rva == 0 and ilt == 0:
                break
            dll = cstr(buf, self.rva_to_off(name_rva))
            funcs = []
            thunk = ilt or iat
            t_off = self.rva_to_off(thunk)
            if t_off is not None:
                step = 8 if self.pe32plus else 4
                j = 0
                while True:
                    val = read_u64(buf, t_off + j * step) if self.pe32plus else read_u32(buf, t_off + j * step)
                    if val == 0:
                        break
                    ordinal_flag = 1 << 63 if self.pe32plus else 1 << 31
                    if val & ordinal_flag:
                        funcs.append("#%d" % (val & 0xFFFF))
                    else:
                        hint_off = self.rva_to_off(val & 0x7FFFFFFF)
                        if hint_off is not None:
                            funcs.append(cstr(buf, hint_off + 2))
                    j += 1
            self.imports[dll] = funcs
            idx += 1

    def _parse_exports(self):
        rva, size = self.datadirs[0]
        if not rva:
            return
        off = self.rva_to_off(rva)
        if off is None:
            return
        buf = self.buf
        num_names = read_u32(buf, off + 24)
        names_rva = read_u32(buf, off + 32)
        n_off = self.rva_to_off(names_rva)
        if n_off is None:
            return
        for i in range(num_names):
            self.exports.append(cstr(buf, read_u32(buf, n_off + i * 4)))

    def _parse_version(self):
        rva, size = self.datadirs[2]
        if not rva:
            return
        off = self.rva_to_off(rva)
        if off is None:
            return
        buf = self.buf
        # crude scan for VS_VERSION_INFO key/value pairs
        blob = buf[off : off + size]
        for key in (
            "CompanyName",
            "FileDescription",
            "FileVersion",
            "InternalName",
            "LegalCopyright",
            "OriginalFilename",
            "ProductName",
            "ProductVersion",
        ):
            kb = key.encode("utf-16-le")
            pos = blob.find(kb)
            if pos < 0:
                continue
            # value follows the key + padding, aligned to 4
            voff = pos + len(kb)
            voff = (voff + 3) & ~3
            # VS_FIXEDFILEINFO signature search
            if voff + 4 <= len(blob) and read_u32(blob, voff) == 0xFEEF04BD:
                voff += 52  # skip VS_FIXEDFILEINFO
            # find the value: scan forward for NUL-terminated utf-16 string
            end = blob.find(b"\x00\x00", voff)
            if end < 0:
                continue
            try:
                text = blob[voff:end].decode("utf-16-le", "replace").strip("\x00")
            except Exception:
                continue
            if text and all(31 < ord(c) < 127 or ord(c) == 0 for c in text):
                self.version[key] = text


def describe(path):
    pe = PE(path)
    return {
        "file": os.path.basename(path),
        "size": os.path.getsize(path),
        "machine": MACHINE.get(pe.machine, "0x%04X" % pe.machine),
        "bitness": 64 if pe.pe32plus else 32,
        "subsystem": SUBSYSTEM.get(pe.subsystem, str(pe.subsystem)),
        "linker": "%d.%d" % (pe.linker_major, pe.linker_minor),
        "image_base": "0x%X" % pe.image_base,
        "is_dll": bool(pe.characteristics & 0x2000),
        "dll_characteristics": "0x%04X" % pe.dll_characteristics,
        "sections": [
            {"name": s["name"], "vaddr": "0x%X" % s["vaddr"], "rawsize": s["rawsize"]}
            for s in pe.sections
        ],
        "imports": {k: v for k, v in sorted(pe.imports.items())},
        "exports": pe.exports,
        "version": pe.version,
    }


def main(argv):
    root = argv[1] if len(argv) > 1 else "Original/ie11"
    as_json = "--json" in argv
    targets = []
    for dirpath, _dirnames, filenames in os.walk(root):
        for fn in filenames:
            if fn.lower().endswith((".exe", ".dll")):
                targets.append(os.path.join(dirpath, fn))
    targets.sort()

    results = []
    for t in targets:
        try:
            results.append(describe(t))
        except Exception as exc:  # pragma: no cover - diagnostics only
            results.append({"file": t, "error": str(exc)})

    if as_json:
        print(json.dumps(results, indent=2))
        return 0

    for r in results:
        if "error" in r:
            print("%-24s  ERROR: %s" % (r["file"], r["error"]))
            continue
        print("=" * 78)
        print("%s  (%d bytes)" % (r["file"], r["size"]))
        print("  machine      : %s" % r["machine"])
        print("  subsystem    : %s" % r["subsystem"])
        print("  kind         : %s" % ("DLL" if r["is_dll"] else "EXE"))
        print("  image base   : %s" % r["image_base"])
        print("  sections     : %s" % ", ".join(s["name"] for s in r["sections"]))
        if r["version"]:
            print("  version info :")
            for k, v in r["version"].items():
                print("      %-20s %s" % (k, v))
        if r["exports"]:
            print("  exports      : %s" % ", ".join(r["exports"][:24]))
        print("  imports      :")
        for dll, funcs in r["imports"].items():
            print("      %-34s (%d)" % (dll, len(funcs)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
