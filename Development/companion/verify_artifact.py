"""Verify a built IERebornCompanion Release directory (PE arch, exports, runtime files).

Usage: py -3 verify_artifact.py <release_dir> <x86|x64> [hashes_output.txt]
"""
import hashlib
import os
import struct
import sys

MACHINE = {"x86": 0x014C, "x64": 0x8664}

REQUIRED = [
    "IERebornCompanion.exe",
    "IERebornCompanion.dll",
    "libcef.dll",
    "chrome_elf.dll",
    "icudtl.dat",
    "v8_context_snapshot.bin",
    "resources.pak",
    "chrome_100_percent.pak",
    "chrome_200_percent.pak",
    "d3dcompiler_47.dll",
    "vk_swiftshader.dll",
    "vk_swiftshader_icd.json",
    "vulkan-1.dll",
    os.path.join("locales", "en-US.pak"),
]
if len(sys.argv) > 2 and sys.argv[2] == "x64":
    REQUIRED.append("dxcompiler.dll")


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def pe_machine(path):
    with open(path, "rb") as f:
        data = f.read()
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe:pe + 4] != b"PE\0\0":
        raise ValueError(f"Invalid PE signature: {path}")
    return struct.unpack_from("<H", data, pe + 4)[0]


def pe_exports(path):
    with open(path, "rb") as f:
        data = f.read()
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    n_sections = struct.unpack_from("<H", data, pe + 6)[0]
    opt_size = struct.unpack_from("<H", data, pe + 20)[0]
    opt = pe + 24
    magic = struct.unpack_from("<H", data, opt)[0]
    dd_offset = opt + (96 if magic == 0x10B else 112)
    export_rva, export_size = struct.unpack_from("<II", data, dd_offset)
    if not export_rva:
        return []

    sec_table = opt + opt_size
    sections = []
    for i in range(n_sections):
        off = sec_table + i * 40
        vsize, vaddr, raw_size, raw_ptr = struct.unpack_from("<IIII", data, off + 8)
        sections.append((vaddr, max(vsize, raw_size), raw_ptr))

    def rva_to_off(rva):
        for vaddr, span, raw_ptr in sections:
            if vaddr <= rva < vaddr + span:
                return raw_ptr + (rva - vaddr)
        raise ValueError(f"RVA 0x{rva:x} not mapped in {path}")

    ed = rva_to_off(export_rva)
    n_names = struct.unpack_from("<I", data, ed + 24)[0]
    names_rva = struct.unpack_from("<I", data, ed + 32)[0]
    names_off = rva_to_off(names_rva)
    names = []
    for i in range(n_names):
        name_rva = struct.unpack_from("<I", data, names_off + i * 4)[0]
        start = rva_to_off(name_rva)
        end = data.index(b"\0", start)
        names.append(data[start:end].decode("ascii", errors="replace"))
    return names


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 2
    release_dir, arch = sys.argv[1], sys.argv[2]
    expected_machine = MACHINE[arch]
    errors = []

    for rel in REQUIRED:
        path = os.path.join(release_dir, rel)
        if not os.path.isfile(path):
            errors.append(f"MISSING {rel}")

    for name in ("IERebornCompanion.exe", "IERebornCompanion.dll", "libcef.dll"):
        path = os.path.join(release_dir, name)
        if os.path.isfile(path):
            machine = pe_machine(path)
            if machine != expected_machine:
                errors.append(f"ARCH MISMATCH {name}: 0x{machine:04x} != 0x{expected_machine:04x}")
            print(f"PE {name}: machine=0x{machine:04x} ({arch})")

    dll = os.path.join(release_dir, "IERebornCompanion.dll")
    if os.path.isfile(dll):
        exports = pe_exports(dll)
        print("EXPORTS " + ", ".join(exports))
        if "RunWinMain" not in exports:
            errors.append("MISSING EXPORT RunWinMain in IERebornCompanion.dll")

    lines = []
    if len(sys.argv) > 3:
        out_path = sys.argv[3]
        for base, _dirs, files in os.walk(release_dir):
            for fn in sorted(files):
                p = os.path.join(base, fn)
                lines.append(f"{sha256(p)}  {os.path.relpath(p, release_dir).replace(chr(92), '/')}")
        with open(out_path, "w", encoding="utf-8") as f:
            f.write("\n".join(lines) + "\n")
        print(f"WROTE {len(lines)} SHA256 hashes to {out_path}")

    if errors:
        print("VERIFY FAILED:")
        for e in errors:
            print("  " + e)
        return 1
    print(f"VERIFY PASS arch={arch} requiredFiles={len(REQUIRED)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
