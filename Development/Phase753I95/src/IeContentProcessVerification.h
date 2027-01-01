#pragma once
#include <windows.h>
#include <string>
#include <cstdint>
#include <sstream>

namespace phase753i95 {

struct ProcessArchInfo {
  bool known = false;
  USHORT processMachine = 0; // IMAGE_FILE_MACHINE_UNKNOWN means native process
  USHORT nativeMachine = 0;
  std::string name = "unknown";
};

inline bool GetPeMachine(const std::wstring& path, USHORT* machineOut, std::string* reasonOut) {
  if (machineOut) *machineOut = 0;
  HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                         FILE_ATTRIBUTE_NORMAL, nullptr);
  if (h == INVALID_HANDLE_VALUE) { if (reasonOut) *reasonOut = "pe_open_failed"; return false; }
  BYTE dos[0x40] = {};
  DWORD read = 0;
  bool ok = ReadFile(h, dos, sizeof(dos), &read, nullptr) && read >= 0x40;
  if (!ok || dos[0] != 'M' || dos[1] != 'Z') { CloseHandle(h); if (reasonOut) *reasonOut = "pe_invalid_dos"; return false; }
  const DWORD peOff = (DWORD)(dos[0x3C] | (dos[0x3D] << 8) | (dos[0x3E] << 16) | (dos[0x3F] << 24));
  if (peOff > 16 * 1024 * 1024) { CloseHandle(h); if (reasonOut) *reasonOut = "pe_offset_invalid"; return false; }
  if (SetFilePointer(h, (LONG)peOff, nullptr, FILE_BEGIN) == INVALID_SET_FILE_POINTER && GetLastError() != NO_ERROR) {
    CloseHandle(h); if (reasonOut) *reasonOut = "pe_seek_failed"; return false;
  }
  BYTE pe[8] = {};
  ok = ReadFile(h, pe, sizeof(pe), &read, nullptr) && read >= 8;
  CloseHandle(h);
  if (!ok || pe[0] != 'P' || pe[1] != 'E' || pe[2] != 0 || pe[3] != 0) { if (reasonOut) *reasonOut = "pe_signature_invalid"; return false; }
  if (machineOut) *machineOut = (USHORT)(pe[4] | (pe[5] << 8));
  return true;
}

inline ProcessArchInfo GetProcessArchInfo(HANDLE hProcess) {
  ProcessArchInfo info;
  USHORT processMachine = 0, nativeMachine = 0;
  auto fn = (decltype(&IsWow64Process2))GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "IsWow64Process2");
  if (fn && fn(hProcess, &processMachine, &nativeMachine)) {
    info.known = true;
    info.processMachine = processMachine;
    info.nativeMachine = nativeMachine;
    const USHORT effective = (processMachine == IMAGE_FILE_MACHINE_UNKNOWN) ? nativeMachine : processMachine;
    if (effective == IMAGE_FILE_MACHINE_AMD64) info.name = "x64";
    else if (effective == IMAGE_FILE_MACHINE_I386) info.name = "x86";
    else if (effective == IMAGE_FILE_MACHINE_ARM64) info.name = "arm64";
    else info.name = "machine_" + std::to_string((unsigned)effective);
    return info;
  }
  BOOL wow64 = FALSE;
  if (IsWow64Process(hProcess, &wow64)) {
    info.known = true;
    info.processMachine = wow64 ? IMAGE_FILE_MACHINE_I386 : IMAGE_FILE_MACHINE_UNKNOWN;
    info.nativeMachine = IMAGE_FILE_MACHINE_UNKNOWN;
    info.name = wow64 ? "x86" : "native";
  }
  return info;
}

inline std::wstring ExpectedGenuineIePathForProcessMachine(USHORT effectiveMachine, bool* supportedOut) {
  if (supportedOut) *supportedOut = false;
  wchar_t winDir[MAX_PATH] = {};
  if (!GetSystemWindowsDirectoryW(winDir, MAX_PATH) || winDir[1] != L':') return {};
  const std::wstring drive(1, winDir[0]);
  if (effectiveMachine == IMAGE_FILE_MACHINE_AMD64) {
    if (supportedOut) *supportedOut = true;
    return drive + L":\\Program Files\\Internet Explorer\\iexplore.exe";
  }
  if (effectiveMachine == IMAGE_FILE_MACHINE_I386) {
    USHORT pm = 0, nm = 0;
    auto fn = (decltype(&IsWow64Process2))GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "IsWow64Process2");
    const bool hostX64 = fn && fn(GetCurrentProcess(), &pm, &nm) && nm == IMAGE_FILE_MACHINE_AMD64;
    if (supportedOut) *supportedOut = true;
    return drive + (hostX64 ? L":\\Program Files (x86)\\Internet Explorer\\iexplore.exe"
                            : L":\\Program Files\\Internet Explorer\\iexplore.exe");
  }
  return {};
}

inline std::wstring CanonicalFilePath(const std::wstring& path) {
  auto stripExtendedPrefix = [](std::wstring p) -> std::wstring {
    if (p.size() >= 4 && p[0] == L'\\' && p[1] == L'\\' && p[2] == L'?' && p[3] == L'\\') return p.substr(4);
    return p;
  };
  HANDLE h = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES,
                         FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                         nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
  if (h == INVALID_HANDLE_VALUE) return {};
  wchar_t buf[MAX_PATH * 2] = {};
  DWORD n = GetFinalPathNameByHandleW(h, buf, (DWORD)std::size(buf), FILE_NAME_NORMALIZED);
  CloseHandle(h);
  if (n == 0 || n >= std::size(buf)) return {};
  return stripExtendedPrefix(std::wstring(buf, n));
}

struct IeContentPathDecision {
  bool ok = false;
  std::string reason;
  std::wstring expectedCanonical;
};

inline IeContentPathDecision ClassifyIeContentPath(USHORT effectiveMachine, const std::wstring& canonicalProcPath) {
  IeContentPathDecision d;
  bool supported = false;
  const std::wstring expected = ExpectedGenuineIePathForProcessMachine(effectiveMachine, &supported);
  if (!supported || expected.empty()) { d.reason = "CONTENT_PROCESS_ARCH_UNSUPPORTED"; return d; }
  const std::wstring canonicalExpected = CanonicalFilePath(expected);
  d.expectedCanonical = canonicalExpected;
  if (canonicalExpected.empty()) { d.reason = "CONTENT_PROCESS_UNTRUSTED_PATH"; return d; }
  if (canonicalProcPath.empty()) { d.reason = "CONTENT_PROCESS_PATH_UNAVAILABLE"; return d; }
  if (_wcsicmp(canonicalProcPath.c_str(), canonicalExpected.c_str()) != 0) {
    d.reason = "CONTENT_PROCESS_UNTRUSTED_PATH";
    return d;
  }
  d.ok = true;
  d.reason = "ok";
  return d;
}

} // namespace phase753i95
