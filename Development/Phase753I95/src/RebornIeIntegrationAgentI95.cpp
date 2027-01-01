#include <windows.h>
#include <objbase.h>
#include <oleauto.h>
#include <exdisp.h>
#include <exdispid.h>
#ifndef DISPID_BEFORENAVIGATE2
#define DISPID_BEFORENAVIGATE2 250
#endif
#ifndef DISPID_NAVIGATECOMPLETE2
#define DISPID_NAVIGATECOMPLETE2 252
#endif
#ifndef DISPID_DOCUMENTCOMPLETE
#define DISPID_DOCUMENTCOMPLETE 259
#endif
#ifndef DISPID_ONQUIT
#define DISPID_ONQUIT 253
#endif
#include <ocidl.h>
#include <shlwapi.h>
#include <wincrypt.h>
#include <wintrust.h>
#include <softpub.h>
#include <bcrypt.h>
#include <string>
#include <thread>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <vector>
#include <cstdint>
#include <sstream>
#include <iomanip>
#include <unordered_map>
#include <unordered_set>
#include <deque>
#include <iterator>

#include "ipc/IpcBootstrap.h"
#include "ipc/IpcClient.h"
#include "ipc/IpcProtocol.h"
#include "router/NavigationIpcContract.h"

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "crypt32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "uuid.lib")
#pragma comment(lib, "wintrust.lib")

// I.9.5: external agent captures genuine IE DWebBrowserEvents2 and forwards
// normalized navigation events over existing authenticated named-pipe IPC.
// No registry writes, no injection, no security changes.

static std::mutex g_logMu;
static std::wstring g_logPath;
static std::atomic<uint64_t> g_eventSeq{0};

static std::string WideToUtf8(const std::wstring& ws) {
  if (ws.empty()) return {};
  int n = WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), (int)ws.size(), nullptr, 0, nullptr, nullptr);
  std::string out(n, '\0');
  WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), (int)ws.size(), out.data(), n, nullptr, nullptr);
  return out;
}

static std::string NowIsoUtc() {
  using namespace std::chrono;
  auto now = system_clock::now();
  auto t = system_clock::to_time_t(now);
  std::tm tm{};
  gmtime_s(&tm, &t);
  auto ms = duration_cast<milliseconds>(now.time_since_epoch()) % 1000;
  std::ostringstream os;
  os << std::put_time(&tm, "%Y-%m-%dT%H:%M:%S") << '.' << std::setfill('0') << std::setw(3) << ms.count() << "Z";
  return os.str();
}
static std::wstring GetProcessImagePath(DWORD pid) {
  std::wstring result = L"(unknown)";
  HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
  if (!h) return result;
  wchar_t buf[MAX_PATH * 2] = {};
  DWORD sz = (DWORD)std::size(buf);
  if (QueryFullProcessImageNameW(h, 0, buf, &sz)) result = buf;
  CloseHandle(h);
  return result;
}
static std::wstring GetProcessArchString(HANDLE hProcess) {
  USHORT processMachine = 0, nativeMachine = 0;
  auto fn = (decltype(&IsWow64Process2))GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "IsWow64Process2");
  if (fn && fn(hProcess, &processMachine, &nativeMachine)) {
    if (processMachine == IMAGE_FILE_MACHINE_UNKNOWN) {
      if (nativeMachine == IMAGE_FILE_MACHINE_AMD64) return L"x64";
      if (nativeMachine == IMAGE_FILE_MACHINE_I386) return L"x86";
      if (nativeMachine == IMAGE_FILE_MACHINE_ARM64) return L"arm64";
      return L"native";
    }
    if (processMachine == IMAGE_FILE_MACHINE_I386) return L"wow64-x86";
  }
  BOOL wow64 = FALSE;
  if (IsWow64Process(GetCurrentProcess(), &wow64)) return wow64 ? L"x86" : L"x64";
  return L"unknown";
}
static std::wstring CurrentArch() {
  return GetProcessArchString(GetCurrentProcess());
}

// --- Genuine IE identity verification (canonical path + native x64 + Authenticode) ---
static std::wstring StripExtendedPrefix(std::wstring p) {
  if (p.size() >= 4 && p[0] == L'\\' && p[1] == L'\\' && p[2] == L'?' && p[3] == L'\\') {
    return p.substr(4);
  }
  return p;
}
static std::wstring CanonicalFilePath(const std::wstring& path) {
  HANDLE h = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES,
                         FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                         nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
  if (h == INVALID_HANDLE_VALUE) return {};
  wchar_t buf[MAX_PATH * 2] = {};
  DWORD n = GetFinalPathNameByHandleW(h, buf, (DWORD)std::size(buf), FILE_NAME_NORMALIZED);
  CloseHandle(h);
  if (n == 0 || n >= std::size(buf)) return {};
  return StripExtendedPrefix(std::wstring(buf, n));
}
static std::wstring ExpectedGenuineIePath(bool wow64_alias = false) {
  wchar_t winDir[MAX_PATH] = {};
  if (!GetSystemWindowsDirectoryW(winDir, MAX_PATH) || winDir[1] != L':') return {};
  return std::wstring(1, winDir[0]) +
         (wow64_alias ? L":\\Program Files (x86)\\Internet Explorer\\iexplore.exe"
                      : L":\\Program Files\\Internet Explorer\\iexplore.exe");
}
static bool IsNativeX64Process(HANDLE hProcess) {
  USHORT processMachine = 0, nativeMachine = 0;
  auto fn = (decltype(&IsWow64Process2))GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "IsWow64Process2");
  if (!fn || !fn(hProcess, &processMachine, &nativeMachine)) return false;
  return processMachine == IMAGE_FILE_MACHINE_UNKNOWN && nativeMachine == IMAGE_FILE_MACHINE_AMD64;
}
static bool GetPeMachine(const std::wstring& path, USHORT* machineOut, std::string* reasonOut) {
  if (machineOut) *machineOut = 0;
  HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                         FILE_ATTRIBUTE_NORMAL, nullptr);
  if (h == INVALID_HANDLE_VALUE) {
    if (reasonOut) *reasonOut = "pe_open_failed";
    return false;
  }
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
  const USHORT machine = (USHORT)(pe[4] | (pe[5] << 8));
  if (machineOut) *machineOut = machine;
  return true;
}
static bool IsX64PeFile(const std::wstring& path) {
  USHORT machine = 0;
  return GetPeMachine(path, &machine, nullptr) && machine == IMAGE_FILE_MACHINE_AMD64;
}

struct ProcessArchInfo {
  bool known = false;
  USHORT processMachine = 0; // IMAGE_FILE_MACHINE_UNKNOWN means native process
  USHORT nativeMachine = 0;
  std::string name = "unknown";
};
static ProcessArchInfo GetProcessArchInfo(HANDLE hProcess) {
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
  // Fallback: limited; do not guess cross-bitness content processes.
  BOOL wow64 = FALSE;
  if (IsWow64Process(hProcess, &wow64)) {
    info.known = true;
    info.processMachine = wow64 ? IMAGE_FILE_MACHINE_I386 : IMAGE_FILE_MACHINE_UNKNOWN;
    info.nativeMachine = IMAGE_FILE_MACHINE_UNKNOWN;
    info.name = wow64 ? "x86" : "native";
  }
  return info;
}
static std::wstring ExpectedGenuineIePathForProcessMachine(USHORT effectiveMachine, bool* supportedOut) {
  if (supportedOut) *supportedOut = false;
  wchar_t winDir[MAX_PATH] = {};
  if (!GetSystemWindowsDirectoryW(winDir, MAX_PATH) || winDir[1] != L':') return {};
  const std::wstring drive(1, winDir[0]);
  if (effectiveMachine == IMAGE_FILE_MACHINE_AMD64) {
    if (supportedOut) *supportedOut = true;
    return drive + L":\\Program Files\\Internet Explorer\\iexplore.exe";
  }
  if (effectiveMachine == IMAGE_FILE_MACHINE_I386) {
    // On x64 Windows, genuine x86 IE lives under Program Files (x86).
    // On x86 Windows, genuine x86 IE lives under Program Files.
    USHORT pm = 0, nm = 0;
    auto fn = (decltype(&IsWow64Process2))GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "IsWow64Process2");
    const bool hostX64 = fn && fn(GetCurrentProcess(), &pm, &nm) && nm == IMAGE_FILE_MACHINE_AMD64;
    if (supportedOut) *supportedOut = true;
    return drive + (hostX64 ? L":\\Program Files (x86)\\Internet Explorer\\iexplore.exe"
                            : L":\\Program Files\\Internet Explorer\\iexplore.exe");
  }
  return {};
}
static bool VerifyMicrosoftAuthenticode(const std::wstring& path, std::wstring* signer, std::string* reason) {
  WINTRUST_FILE_INFO fileInfo{};
  fileInfo.cbStruct = sizeof(fileInfo);
  fileInfo.pcwszFilePath = path.c_str();
  GUID policy = WINTRUST_ACTION_GENERIC_VERIFY_V2;
  WINTRUST_DATA data{};
  data.cbStruct = sizeof(data);
  data.dwUIChoice = WTD_UI_NONE;
  data.fdwRevocationChecks = WTD_REVOKE_NONE; // offline signature/chain verification; no network calls
  data.dwUnionChoice = WTD_CHOICE_FILE;
  data.pFile = &fileInfo;
  data.dwStateAction = WTD_STATEACTION_VERIFY;
  data.dwProvFlags = WTD_REVOCATION_CHECK_NONE;
  const LONG status = WinVerifyTrust(static_cast<HWND>(INVALID_HANDLE_VALUE), &policy, &data);
  auto closeState = [&]() {
    data.dwStateAction = WTD_STATEACTION_CLOSE;
    (void)WinVerifyTrust(static_cast<HWND>(INVALID_HANDLE_VALUE), &policy, &data);
  };
  if (status != NO_ERROR) {
    std::ostringstream os; os << "WinVerifyTrust_failed_status=0x" << std::hex << (unsigned long)status;
    if (reason) *reason = os.str();
    closeState();
    return false;
  }
  CRYPT_PROVIDER_DATA* prov = WTHelperProvDataFromStateData(data.hWVTStateData);
  CRYPT_PROVIDER_SGNR* sig = prov ? WTHelperGetProvSignerFromChain(prov, 0, FALSE, 0) : nullptr;
  CRYPT_PROVIDER_CERT* cert = sig ? WTHelperGetProvCertFromChain(sig, 0) : nullptr;
  if (!prov || prov->dwError != 0 || !sig || !cert || !cert->pCert) {
    if (reason) *reason = "authenticode_provider_error";
    closeState();
    return false;
  }
  wchar_t subject[512] = {};
  const DWORD n = CertGetNameStringW(cert->pCert, CERT_NAME_SIMPLE_DISPLAY_TYPE, 0, nullptr, subject, (DWORD)std::size(subject));
  if (n <= 1 || !StrStrIW(subject, L"Microsoft")) {
    if (reason) *reason = "signer_not_microsoft";
    closeState();
    return false;
  }
  if (signer) *signer = subject;
  closeState();
  return true;
}
static std::wstring Sha256FileHex(const std::wstring& path) {
  BCRYPT_ALG_HANDLE alg = nullptr;
  BCRYPT_HASH_HANDLE hash = nullptr;
  if (!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0))) return {};
  DWORD hashLen = 0;
  if (!BCRYPT_SUCCESS(BCryptGetProperty(alg, BCRYPT_HASH_LENGTH, (PUCHAR)&hashLen, sizeof(hashLen), nullptr, 0))) {
    BCryptCloseAlgorithmProvider(alg, 0);
    return {};
  }
  if (!BCRYPT_SUCCESS(BCryptCreateHash(alg, &hash, nullptr, 0, nullptr, 0, 0))) {
    BCryptCloseAlgorithmProvider(alg, 0);
    return {};
  }
  HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                         FILE_ATTRIBUTE_NORMAL, nullptr);
  bool ok = (h != INVALID_HANDLE_VALUE);
  if (ok) {
    std::vector<BYTE> buf(64 * 1024);
    DWORD read = 0;
    while (ReadFile(h, buf.data(), (DWORD)buf.size(), &read, nullptr) && read > 0) {
      if (!BCRYPT_SUCCESS(BCryptHashData(hash, buf.data(), read, 0))) { ok = false; break; }
    }
    CloseHandle(h);
  }
  std::wstring out;
  if (ok) {
    std::vector<BYTE> digest(hashLen);
    if (BCRYPT_SUCCESS(BCryptFinishHash(hash, digest.data(), (DWORD)digest.size(), 0))) {
      wchar_t hex[3] = {};
      for (BYTE b : digest) { swprintf_s(hex, L"%02X", b); out += hex; }
    }
  }
  BCryptDestroyHash(hash);
  BCryptCloseAlgorithmProvider(alg, 0);
  return out;
}
struct IeContentProcessVerification {
  bool ok = false;
  std::string reason;
  std::wstring canonicalPath;
  std::wstring signer;
  std::wstring sha256;
  std::string arch = "unknown";
  DWORD actualPid = 0;
};

// Architecture-aware verifier for a genuine IE LCIE content process.
// Accepts genuine Microsoft-signed iexplore.exe for the process's actual architecture
// (x64 or x86/WOW64 on supported Windows installs). Does NOT replace frame verification.
static IeContentProcessVerification VerifyGenuineIeContentProcess(HWND contentHwnd, DWORD expectedPid,
                                                                  HWND frameHwnd, DWORD framePid) {
  IeContentProcessVerification r;
  auto reject = [&](const std::string& reason) { r.reason = reason; return r; };
  if (!contentHwnd || !IsWindow(contentHwnd)) return reject("CONTENT_HWND_INVALID");
  if (expectedPid == 0) return reject("CONTENT_PID_MISSING");

  DWORD ownerPid = 0;
  if (!GetWindowThreadProcessId(contentHwnd, &ownerPid) || ownerPid == 0) return reject("CONTENT_HWND_OWNER_PID_UNAVAILABLE");
  r.actualPid = ownerPid;
  if (ownerPid != expectedPid) return reject("CONTENT_HWND_OWNER_PID_MISMATCH");

  // Frame/content relationship (when frame evidence is provided).
  if (frameHwnd || framePid != 0) {
    if (!frameHwnd || !IsWindow(frameHwnd)) return reject("FRAME_HWND_INVALID");
    DWORD actualFramePid = 0;
    if (!GetWindowThreadProcessId(frameHwnd, &actualFramePid) || actualFramePid == 0) return reject("FRAME_PID_UNAVAILABLE");
    if (framePid != 0 && actualFramePid != framePid) return reject("FRAME_PID_MISMATCH");
    HWND contentRoot = GetAncestor(contentHwnd, GA_ROOT);
    HWND frameRoot = GetAncestor(frameHwnd, GA_ROOT);
    if (!contentRoot || !frameRoot) return reject("FRAME_CONTENT_ROOT_UNAVAILABLE");
    if (contentRoot != frameRoot) return reject("CONTENT_HWND_NOT_IN_FRAME_HIERARCHY");
    if (contentHwnd != frameRoot && !IsChild(frameRoot, contentHwnd)) return reject("CONTENT_HWND_NOT_IN_FRAME_HIERARCHY");
  }

  HANDLE hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, ownerPid);
  if (!hp) return reject("CONTENT_PROCESS_OPEN_FAILED");

  wchar_t procBuf[MAX_PATH * 2] = {};
  DWORD sz = (DWORD)std::size(procBuf);
  const bool hasPath = QueryFullProcessImageNameW(hp, 0, procBuf, &sz) != 0;
  const ProcessArchInfo arch = GetProcessArchInfo(hp);
  if (!hasPath) { CloseHandle(hp); return reject("CONTENT_PROCESS_PATH_UNAVAILABLE"); }
  if (!arch.known) { CloseHandle(hp); return reject("CONTENT_PROCESS_ARCH_DETECTION_FAILED"); }

  const std::wstring rawPath(procBuf, sz);
  const std::wstring canonicalProc = CanonicalFilePath(rawPath);
  if (canonicalProc.empty()) { CloseHandle(hp); return reject("CONTENT_PROCESS_PATH_UNAVAILABLE"); }
  r.canonicalPath = canonicalProc;
  r.arch = arch.name;

  const USHORT effectiveMachine = (arch.processMachine == IMAGE_FILE_MACHINE_UNKNOWN) ? arch.nativeMachine : arch.processMachine;
  bool supported = false;
  const std::wstring expected = ExpectedGenuineIePathForProcessMachine(effectiveMachine, &supported);
  if (!supported || expected.empty()) { CloseHandle(hp); return reject("CONTENT_PROCESS_ARCH_UNSUPPORTED"); }
  const std::wstring canonicalExpected = CanonicalFilePath(expected);
  if (canonicalExpected.empty()) { CloseHandle(hp); return reject("CONTENT_PROCESS_UNTRUSTED_PATH"); }
  if (_wcsicmp(canonicalProc.c_str(), canonicalExpected.c_str()) != 0) {
    CloseHandle(hp);
    return reject("CONTENT_PROCESS_UNTRUSTED_PATH:" + WideToUtf8(canonicalProc));
  }

  std::string peReason;
  USHORT peMachine = 0;
  if (!GetPeMachine(canonicalProc, &peMachine, &peReason)) {
    CloseHandle(hp);
    return reject("CONTENT_PROCESS_PE_INVALID:" + peReason);
  }
  if (peMachine != effectiveMachine) {
    CloseHandle(hp);
    return reject("CONTENT_PROCESS_PE_ARCH_MISMATCH");
  }

  std::string authReason;
  if (!VerifyMicrosoftAuthenticode(canonicalProc, &r.signer, &authReason)) {
    CloseHandle(hp);
    return reject("CONTENT_PROCESS_SIGNATURE_INVALID:" + authReason);
  }
  r.sha256 = Sha256FileHex(canonicalProc);

  // TOCTOU / liveness recheck: process must still be alive and HWND must still map to same PID.
  DWORD exitCode = STILL_ACTIVE;
  if (!GetExitCodeProcess(hp, &exitCode) || exitCode != STILL_ACTIVE) {
    CloseHandle(hp);
    return reject("CONTENT_PROCESS_EXITED");
  }
  DWORD ownerPid2 = 0;
  if (!GetWindowThreadProcessId(contentHwnd, &ownerPid2) || ownerPid2 != ownerPid) {
    CloseHandle(hp);
    return reject("CONTENT_HWND_OWNER_PID_MISMATCH");
  }
  CloseHandle(hp);

  r.ok = true;
  r.reason = "ok";
  return r;
}

static bool VerifyGenuineIeTarget(HWND hwnd, DWORD pid, const std::wstring& exeFromCom,
                                  std::wstring* signerOut, std::wstring* sha256Out,
                                  std::string* reasonOut) {
  auto reject = [&](const std::string& reason) { if (reasonOut) *reasonOut = reason; return false; };
  if (!hwnd || pid == 0) return reject("missing_hwnd_or_pid");
  const std::wstring expected = ExpectedGenuineIePath();
  if (expected.empty()) return reject("system_windows_directory_unavailable");
  const std::wstring canonicalExpected = CanonicalFilePath(expected);
  if (canonicalExpected.empty()) return reject("expected_ie_path_not_found");
  const std::wstring canonicalCom = CanonicalFilePath(exeFromCom);
  if (canonicalCom.empty()) return reject("com_exe_path_unreadable");
  // ShellWindows may report the WOW64 alias path; the PID's actual image must
  // still be the exact native x64 canonical executable below.
  const std::wstring canonicalExpectedAlias = CanonicalFilePath(ExpectedGenuineIePath(true));
  const bool comPathOk = _wcsicmp(canonicalCom.c_str(), canonicalExpected.c_str()) == 0 ||
                         (!canonicalExpectedAlias.empty() &&
                          _wcsicmp(canonicalCom.c_str(), canonicalExpectedAlias.c_str()) == 0);
  if (!comPathOk) {
    return reject("unexpected_executable_path:" + WideToUtf8(canonicalCom));
  }
  HANDLE hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
  if (!hp) return reject("process_query_denied");
  wchar_t procBuf[MAX_PATH * 2] = {};
  DWORD sz = (DWORD)std::size(procBuf);
  const bool hasPath = QueryFullProcessImageNameW(hp, 0, procBuf, &sz) != 0;
  const bool nativeX64 = IsNativeX64Process(hp);
  CloseHandle(hp);
  if (!hasPath) return reject("query_full_process_image_name_failed");
  const std::wstring canonicalProc = CanonicalFilePath(std::wstring(procBuf, sz));
  if (_wcsicmp(canonicalProc.c_str(), canonicalExpected.c_str()) != 0) {
    return reject("process_image_mismatch:" + WideToUtf8(canonicalProc));
  }
  if (!nativeX64) return reject("not_native_x64_process");
  if (!IsX64PeFile(canonicalProc)) return reject("not_x64_pe_file");
  HWND root = GetAncestor(hwnd, GA_ROOT);
  DWORD rootPid = 0;
  if (root) (void)GetWindowThreadProcessId(root, &rootPid);
  if (rootPid != 0 && rootPid != pid) return reject("hwnd_root_pid_mismatch");
  std::wstring signer;
  std::string authReason;
  if (!VerifyMicrosoftAuthenticode(canonicalProc, &signer, &authReason)) return reject("authenticode_" + authReason);
  if (signerOut) *signerOut = signer;
  if (sha256Out) *sha256Out = Sha256FileHex(canonicalProc);
  return true;
}

static void Log(const std::string& component, const std::string& milestone, const std::string& detail = {}) {
  std::lock_guard<std::mutex> lock(g_logMu);
  std::ofstream out(g_logPath, std::ios::app);
  out << NowIsoUtc()
      << " pid=" << GetCurrentProcessId()
      << " tid=" << GetCurrentThreadId()
      << " arch=" << WideToUtf8(CurrentArch())
      << " [" << component << "] " << milestone;
  if (!detail.empty()) out << " " << detail;
  out << "\n";
  out.flush();
}

static std::string SanitizeUrlForLog(const std::string& url) {
  // Strip userinfo; keep query for controlled-test correlation (no credentials).
  try {
    std::string s = url;
    // strip userinfo if present
    auto scheme = s.find("://");
    if (scheme != std::string::npos) {
      auto at = s.find('@', scheme + 3);
      auto slash = s.find('/', scheme + 3);
      auto q = s.find('?', scheme + 3);
      auto bound = std::string::npos;
      if (slash != std::string::npos) bound = slash;
      if (q != std::string::npos && (bound == std::string::npos || q < bound)) bound = q;
      if (at != std::string::npos && (bound == std::string::npos || at < bound)) {
        s = s.substr(0, scheme + 3) + s.substr(at + 1);
      }
    }
    if (s.size() > 2048) s = s.substr(0, 2048) + "...<truncated>";
    return s;
  } catch (...) { return "<url>"; }
}

static uint32_t BrowserInstanceIdFromHwnd(HWND hwnd) {
  // Stable per-window id for this agent process lifetime; avoids raw pointer identity.
  return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(hwnd) & 0xFFFFFFFFu);
}

static std::string Hex64(uint64_t v) {
  std::ostringstream os; os << "0x" << std::hex << v; return os.str();
}

class IpcForwarder {
 public:
  bool Start(const std::wstring& bootstrapPath) {
    stop_ = false;
    worker_ = std::thread([this, bootstrapPath]{ Worker(bootstrapPath); });
    return true;
  }
  void Stop() {
    stop_ = true;
    if (worker_.joinable()) worker_.join();
  }
  void Enqueue(uint32_t browserInstance, uint64_t seq, const std::string& type, const std::string& url, uint64_t contentHwnd = 0, uint32_t iePid = 0, uint32_t framePid = 0, uint64_t frameHwnd = 0) {
    std::lock_guard<std::mutex> l(mu_);
    if (q_.size() >= 512) { dropped_++; Log("ipc", "IPC_EVENT_DROPPED", "reason=queue_full type=" + type); return; }
    Item it; it.browser=browserInstance; it.seq=seq; it.type=type; it.url=url; it.content_hwnd=contentHwnd; it.ie_pid=iePid; it.frame_pid=framePid; it.frame_hwnd=frameHwnd;
    q_.push_back(it);
  }
  uint64_t Sent() const { return sent_.load(); }
  uint64_t Dropped() const { return dropped_.load(); }
 private:
  struct Item { uint32_t browser; uint64_t seq; std::string type; std::string url; uint64_t content_hwnd = 0; uint32_t ie_pid = 0; uint32_t frame_pid = 0; uint64_t frame_hwnd = 0; };
  void Worker(const std::wstring& bootstrapPath) {
    using namespace phase75::ipc;
    std::unique_ptr<IpcClient> client;
    for (;;) {
      if (stop_) return;
      // load bootstrap
      IpcBootstrapData bd;
      std::string err;
      if (!ReadBootstrapFile(bootstrapPath, &bd, &err)) {
        Log("ipc", "IPC_CONNECT_BEGIN", "state=waiting_bootstrap err=" + err);
        for (int i = 0; i < 10 && !stop_; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
        continue;
      }
      Log("ipc", "IPC_CONNECT_BEGIN", "pipe=" + bd.pipe_name);
      client = std::make_unique<IpcClient>(bd.pipe_name);
      bool ok = client->Connect(bd.protected_key,
        [this](const IpcMessage& msg){
          Log("ipc", "IPC_MESSAGE_ACKNOWLEDGED", "type=" + std::to_string((int)msg.type) + " ticket=" + std::to_string(msg.ticket_id));
        },
        [this](const std::string& reason){ Log("ipc", "IPC_DISCONNECTED", "reason=" + reason); connected_ = false; });
      if (!ok) {
        Log("ipc", "IPC_CONNECT_FAILED", "state=connect_failed");
        for (int i = 0; i < 10 && !stop_; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
        continue;
      }
      connected_ = true;
      Log("ipc", "IPC_AUTHENTICATION_SUCCESS", "session_id=" + std::to_string(client->SessionId()));
      Log("ipc", "IPC_SESSION_READY", "session_id=" + std::to_string(client->SessionId()));

      // drain queue
      while (!stop_ && client->IsConnected()) {
        Item item;
        {
          std::lock_guard<std::mutex> l(mu_);
          if (q_.empty()) { /* idle */ }
          else { item = q_.front(); q_.pop_front(); goto send; }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        continue;
      send:
        // Only forward BeforeNavigate as NavigationRequest (router contract expects URL request).
        // Other lifecycle events are logged locally; full typed forwarding is future protocol extension.
        if (item.type != "BeforeNavigate2" && item.type != "BeforeNavigate") {
          Log("ipc", "IPC_MESSAGE_SKIPPED", "reason=non_navigate type=" + item.type + " browser=" + std::to_string(item.browser));
          continue;
        }
        if (item.content_hwnd != 0) {
          IpcMessage bind;
          bind.type = MessageType::kBrowserInstance;
          bind.message_id = NewMessageId();
          bind.session_id = client->SessionId();
          bind.browser_instance_id = item.browser;
          // ie_pid = owner PID of content HWND (may differ from frame PID under LCIE).
          bind.payload = "content_hwnd=" + std::to_string((unsigned long long)item.content_hwnd)
                       + ";ie_pid=" + std::to_string(item.ie_pid)
                       + ";frame_pid=" + std::to_string(item.frame_pid)
                       + ";frame_hwnd=" + std::to_string((unsigned long long)item.frame_hwnd);
          Log("ipc", "IPC_MESSAGE_SEND", "type=BrowserInstanceBind browser=" + std::to_string(item.browser)
              + " content_hwnd=" + std::to_string((unsigned long long)item.content_hwnd)
              + " content_pid=" + std::to_string(item.ie_pid)
              + " frame_pid=" + std::to_string(item.frame_pid)
              + " frame_hwnd=" + std::to_string((unsigned long long)item.frame_hwnd));
          (void)client->SendAsync(bind);
        }
        IpcMessage msg;
        msg.type = MessageType::kNavigationRequest;
        msg.message_id = NewMessageId();
        msg.session_id = client->SessionId();
        msg.ticket_id = item.seq; // agent correlation id
        msg.browser_instance_id = item.browser;
        msg.payload = item.url;
        Log("ipc", "IPC_MESSAGE_SEND", "type=NavigationRequest browser=" + std::to_string(item.browser) + " ticket=" + std::to_string(item.seq) + " url=" + SanitizeUrlForLog(item.url));
        if (client->SendAsync(msg)) { sent_++; }
        else { Log("ipc", "IPC_SEND_FAILED", "type=NavigationRequest"); std::lock_guard<std::mutex> l(mu_); q_.push_front(item); std::this_thread::sleep_for(std::chrono::milliseconds(300)); }
      }
      connected_ = false;
      if (!stop_) {
        Log("ipc", "IPC_RECONNECT_BEGIN", "");
        for (int i = 0; i < 10 && !stop_; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
      }
    }
  }
  std::atomic<bool> stop_{false};
  std::atomic<bool> connected_{false};
  std::atomic<uint64_t> sent_{0};
  std::atomic<uint64_t> dropped_{0};
  std::mutex mu_;
  std::deque<Item> q_;
  std::thread worker_;
};

static IpcForwarder g_ipc;

struct BrowserTarget {
  IWebBrowser2* browser = nullptr;
  DWORD cookie = 0;
  HWND hwnd = 0;
  DWORD pid = 0;
  HWND contentHwnd = 0;
  std::wstring exePath;
  std::wstring arch;
  std::string key;
};
static std::unordered_map<std::string, BrowserTarget> g_attached;

static std::string MakeBrowserKey(IUnknown* punk, HWND hwnd, DWORD pid) {
  std::ostringstream os;
  os << "punk=" << Hex64((uint64_t)(uintptr_t)punk) << ";hwnd=" << (uint64_t)(uintptr_t)hwnd << ";pid=" << pid;
  return os.str();
}

static std::wstring WndClass(HWND hwnd) {
  wchar_t buf[256] = {};
  GetClassNameW(hwnd, buf, 255);
  return std::wstring(buf);
}
static std::string HwndHex(HWND hwnd) { std::ostringstream os; os << "0x" << std::hex << (uint64_t)(uintptr_t)hwnd; return os.str(); }
static std::string RectStr(RECT rc) { std::ostringstream os; os << rc.left << "," << rc.top << "," << rc.right << "," << rc.bottom; return os.str(); }

struct WindowDumpCtx { std::string* out; DWORD iePid; int depth; int count; };
static BOOL CALLBACK DumpEnumChild(HWND hwnd, LPARAM lp) {
  auto* ctx = reinterpret_cast<WindowDumpCtx*>(lp);
  if (ctx->count++ > 400) return FALSE;
  DWORD pid = 0; GetWindowThreadProcessId(hwnd, &pid);
  RECT rc{}; GetWindowRect(hwnd, &rc);
  std::ostringstream line;
  for (int i=0;i<ctx->depth;i++) line << "  ";
  line << "HWND=" << HwndHex(hwnd) << " class=\"" << WideToUtf8(WndClass(hwnd)) << "\" pid=" << pid
       << " rect=" << RectStr(rc) << " visible=" << (IsWindowVisible(hwnd)?"1":"0");
  *ctx->out += line.str() + "\n";
  WindowDumpCtx child{ctx->out, ctx->iePid, ctx->depth + 1, ctx->count};
  EnumChildWindows(hwnd, DumpEnumChild, reinterpret_cast<LPARAM>(&child));
  ctx->count = child.count;
  return TRUE;
}

static std::string DumpWindowTree(HWND top, DWORD iePid) {
  std::string out;
  DWORD pid = 0; GetWindowThreadProcessId(top, &pid);
  RECT rc{}; GetWindowRect(top, &rc);
  std::ostringstream line;
  line << "TOP HWND=" << HwndHex(top) << " class=\"" << WideToUtf8(WndClass(top)) << "\" pid=" << pid
       << " rect=" << RectStr(rc) << " visible=" << (IsWindowVisible(top)?"1":"0") << "\n";
  out += line.str();
  WindowDumpCtx ctx{&out, iePid, 1, 0};
  EnumChildWindows(top, DumpEnumChild, reinterpret_cast<LPARAM>(&ctx));
  return out;
}

static HWND FindDescendantByClass(HWND root, const wchar_t* cls) {
  HWND found = nullptr;
  struct Ctx { const wchar_t* cls; HWND* found; } ctx{cls, &found};
  EnumChildWindows(root, [](HWND hwnd, LPARAM lp)->BOOL {
    auto* c = reinterpret_cast<Ctx*>(lp);
    wchar_t buf[256] = {}; GetClassNameW(hwnd, buf, 255);
    if (_wcsicmp(buf, c->cls) == 0) { *c->found = hwnd; return FALSE; }
    return TRUE;
  }, reinterpret_cast<LPARAM>(&ctx));
  return found;
}

static HWND FindIeContentHwnd(HWND ieTopHwnd, std::string* reason) {
  // IE11 typical hierarchy: IEFrame -> Frame Tab -> TabWindowClass -> Shell DocObject View -> Internet Explorer_Server
  HWND server = FindDescendantByClass(ieTopHwnd, L"Internet Explorer_Server");
  if (server && IsWindow(server)) {
    HWND docView = GetParent(server);
    wchar_t cls[256] = {}; GetClassNameW(docView, cls, 255);
    if (docView && _wcsicmp(cls, L"Shell DocObject View") == 0) {
      if (reason) *reason = "selected=Shell DocObject View(parent of Internet Explorer_Server)";
      return docView;
    }
    if (reason) *reason = "selected=Internet Explorer_Server";
    return server;
  }
  HWND docView = FindDescendantByClass(ieTopHwnd, L"Shell DocObject View");
  if (docView && IsWindow(docView)) { if (reason) *reason = "selected=Shell DocObject View"; return docView; }
  HWND tab = FindDescendantByClass(ieTopHwnd, L"TabWindowClass");
  if (tab && IsWindow(tab)) { if (reason) *reason = "selected=TabWindowClass(fallback)"; return tab; }
  if (reason) *reason = "selected=top_level_fallback";
  return ieTopHwnd;
}
static std::wstring VariantToString(const VARIANT& v) {
  if (v.vt == VT_BSTR && v.bstrVal) return std::wstring(v.bstrVal, SysStringLen(v.bstrVal));
  if (v.vt == (VT_BYREF | VT_VARIANT) && v.pvarVal) return VariantToString(*v.pvarVal);
  VARIANT s; VariantInit(&s);
  if (SUCCEEDED(VariantChangeType(&s, &v, 0, VT_BSTR)) && s.bstrVal) {
    std::wstring out(s.bstrVal, SysStringLen(s.bstrVal));
    VariantClear(&s);
    return out;
  }
  VariantClear(&s);
  return L"";
}

class Sink : public IDispatch {
 public:
  explicit Sink(std::string key) : key_(std::move(key)) {}
  // IUnknown
  STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
    if (!ppv) return E_POINTER;
    *ppv = nullptr;
    if (riid == IID_IUnknown || riid == IID_IDispatch || riid == DIID_DWebBrowserEvents2) {
      *ppv = static_cast<IDispatch*>(this);
      AddRef();
      return S_OK;
    }
    return E_NOINTERFACE;
  }
  STDMETHODIMP_(ULONG) AddRef() override { return ++ref_; }
  STDMETHODIMP_(ULONG) Release() override { ULONG r = --ref_; if (r == 0) delete this; return r; }
  // IDispatch
  STDMETHODIMP GetTypeInfoCount(UINT* pctinfo) override { if (pctinfo) *pctinfo = 0; return S_OK; }
  STDMETHODIMP GetTypeInfo(UINT, LCID, ITypeInfo**) override { return E_NOTIMPL; }
  STDMETHODIMP GetIDsOfNames(REFIID, LPOLESTR*, UINT, LCID, DISPID*) override { return E_NOTIMPL; }
  STDMETHODIMP Invoke(DISPID dispIdMember, REFIID, LCID, WORD, DISPPARAMS* pDispParams, VARIANT*, EXCEPINFO*, UINT*) override {
    std::wstring event;
    std::wstring url;
    long flags = 0;
    if (dispIdMember == DISPID_BEFORENAVIGATE2) {
      event = L"BeforeNavigate2";
      if (pDispParams && pDispParams->cArgs >= 7) {
        // reverse: [0]=Cancel [1]=Headers [2]=PostData [3]=TargetFrameName [4]=Flags [5]=URL [6]=pDisp
        url = VariantToString(pDispParams->rgvarg[5]);
        if (pDispParams->rgvarg[4].vt == VT_I4) flags = pDispParams->rgvarg[4].lVal;
      }
    } else if (dispIdMember == DISPID_NAVIGATECOMPLETE2) {
      event = L"NavigateComplete2";
      if (pDispParams && pDispParams->cArgs >= 2) url = VariantToString(pDispParams->rgvarg[0]);
    } else if (dispIdMember == DISPID_DOCUMENTCOMPLETE) {
      event = L"DocumentComplete";
      if (pDispParams && pDispParams->cArgs >= 2) url = VariantToString(pDispParams->rgvarg[0]);
    } else if (dispIdMember == DISPID_ONQUIT) {
      event = L"OnQuit";
    } else {
      return S_OK;
    }
    uint64_t seq = ++g_eventSeq;
    auto it = g_attached.find(key_);
    HWND hwnd = 0; DWORD pid = 0; std::wstring exe; std::wstring arch;
    if (it != g_attached.end()) { hwnd = it->second.hwnd; pid = it->second.pid; exe = it->second.exePath; arch = it->second.arch; }
    std::ostringstream detail;
    detail << "seq=" << seq << " type=" << WideToUtf8(event) << " url=\"" << SanitizeUrlForLog(WideToUtf8(url)) << "\""
           << " flags=" << flags << " hwnd=" << (uint64_t)(uintptr_t)hwnd << " pid=" << pid
           << " arch=" << WideToUtf8(arch) << " exe=\"" << WideToUtf8(exe) << "\" key=\"" << key_ << "\"";
    Log("event", "NAVIGATION_EVENT_RECEIVED", detail.str());
    Log("event", "NAVIGATION_EVENT_NORMALIZED", detail.str());
    uint64_t contentHwnd = 0; uint32_t contentPid = 0; uint32_t framePid = 0;
    if (it != g_attached.end()) {
      contentHwnd = (uint64_t)(uintptr_t)it->second.contentHwnd;
      framePid = (uint32_t)it->second.pid;
      DWORD ownerPid = 0;
      if (it->second.contentHwnd && IsWindow(it->second.contentHwnd)) {
        GetWindowThreadProcessId(it->second.contentHwnd, &ownerPid);
      }
      contentPid = ownerPid ? (uint32_t)ownerPid : framePid;
      // LCIE: content HWND may be owned by a different iexplore.exe process than the frame.
      // Verify content process identity when it differs from the verified frame process.
      if (ownerPid && ownerPid != it->second.pid) {
        const auto vr = VerifyGenuineIeContentProcess(it->second.contentHwnd, ownerPid, hwnd, it->second.pid);
        if (vr.ok) {
          Log("identity", "GENUINE_IE_CONTENT_PROCESS_VERIFIED",
              "frame_hwnd=" + std::to_string((unsigned long long)(uintptr_t)hwnd) +
              " frame_pid=" + std::to_string(framePid) +
              " content_hwnd=" + std::to_string((unsigned long long)(uintptr_t)it->second.contentHwnd) +
              " content_pid=" + std::to_string(vr.actualPid) +
              " content_arch=" + vr.arch +
              " exe=\"" + WideToUtf8(vr.canonicalPath) + "\" signer=\"" + WideToUtf8(vr.signer) + "\"");
        } else {
          Log("identity", "CONTENT_PROCESS_NOT_VERIFIED",
              "frame_hwnd=" + std::to_string((unsigned long long)(uintptr_t)hwnd) +
              " frame_pid=" + std::to_string(framePid) +
              " content_hwnd=" + std::to_string((unsigned long long)(uintptr_t)it->second.contentHwnd) +
              " content_pid=" + std::to_string(ownerPid) +
              " reason=" + vr.reason);
          contentHwnd = 0; contentPid = 0; // do not bind unverified content process
        }
      } else if (ownerPid && ownerPid == it->second.pid) {
        // Same-PID case: frame already verified; still record explicit content association.
        Log("identity", "CONTENT_PROCESS_SAME_AS_FRAME", "frame_pid=" + std::to_string(framePid) + " content_pid=" + std::to_string(ownerPid) + " content_hwnd=" + std::to_string((unsigned long long)(uintptr_t)it->second.contentHwnd));
      }
    }
    g_ipc.Enqueue(BrowserInstanceIdFromHwnd(hwnd ? hwnd : (HWND)(uintptr_t)pid), seq, WideToUtf8(event), WideToUtf8(url), contentHwnd, contentPid, framePid, (uint64_t)(uintptr_t)hwnd);
    if (dispIdMember == DISPID_ONQUIT) {
      Log("lifecycle", "BROWSER_CLOSED", "key=\"" + key_ + "\"");
    }
    return S_OK;
  }
 private:
  std::atomic<ULONG> ref_{1};
  std::string key_;
};

static void TryAttachBrowser(IUnknown* punk) {
  if (!punk) return;
  IWebBrowser2* wb = nullptr;
  if (FAILED(punk->QueryInterface(IID_IWebBrowser2, (void**)&wb)) || !wb) return;
  SHANDLE_PTR hwndPtr = 0;
  HWND hwnd = 0;
  if (SUCCEEDED(wb->get_HWND(&hwndPtr))) hwnd = (HWND)(uintptr_t)hwndPtr;
  DWORD pid = 0;
  GetWindowThreadProcessId(hwnd, &pid);
  std::wstring exe = pid ? GetProcessImagePath(pid) : L"(unknown)";
  std::wstring arch = L"unknown";
  if (pid) { HANDLE hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); if (hp) { arch = GetProcessArchString(hp); CloseHandle(hp);} }
  std::string key = MakeBrowserKey(punk, hwnd, pid);
  std::wstring signer, sha256;
  std::string identityReason;
  const bool identityOk = VerifyGenuineIeTarget(hwnd, pid, exe, &signer, &sha256, &identityReason);
  Log("discovery", "IE_WINDOW_DISCOVERED",
      "hwnd=" + std::to_string((uint64_t)(uintptr_t)hwnd) + " pid=" + std::to_string(pid) +
      " arch=" + WideToUtf8(arch) + " exe=\"" + WideToUtf8(exe) + "\"" +
      " genuine_ie_verified=" + (identityOk ? "true" : "false") +
      " refusal_reason=" + (identityOk ? "none" : identityReason) + " key=\"" + key + "\"");
  if (!identityOk) {
    Log("identity", "GENUINE_IE_REJECTED",
        "hwnd=" + std::to_string((uint64_t)(uintptr_t)hwnd) + " pid=" + std::to_string(pid) +
        " reason=" + identityReason + " action=refuse_no_advise");
    wb->Release();
    return;
  }
  Log("identity", "GENUINE_IE_VERIFIED",
      "hwnd=" + std::to_string((uint64_t)(uintptr_t)hwnd) + " pid=" + std::to_string(pid) +
      " arch=" + WideToUtf8(arch) + " exe=\"" + WideToUtf8(exe) + "\"" +
      " signer=\"" + WideToUtf8(signer) + "\" sha256=" + WideToUtf8(sha256) +
      " checks=canonical_path,native_x64,pe_x64,authenticode_microsoft,hwnd_pid");
  if (g_attached.count(key)) { wb->Release(); return; }
  Log("attach", "BROWSER_INTERFACE_ACQUIRED", "key=\"" + key + "\"");
  IConnectionPointContainer* cpc = nullptr;
  HRESULT hr = wb->QueryInterface(IID_IConnectionPointContainer, (void**)&cpc);
  if (FAILED(hr) || !cpc) { Log("attach", "CPC_QI_FAILED", "hr=0x" + [] (HRESULT h){ std::ostringstream o; o<<std::hex<<(unsigned)h; return o.str(); }(hr)); wb->Release(); return; }
  IConnectionPoint* cp = nullptr;
  hr = cpc->FindConnectionPoint(DIID_DWebBrowserEvents2, &cp);
  if (FAILED(hr) || !cp) { Log("attach", "FIND_CONNECTION_POINT_FAILED", "hr=0x" + [] (HRESULT h){ std::ostringstream o; o<<std::hex<<(unsigned)h; return o.str(); }(hr)); cpc->Release(); wb->Release(); return; }
  Sink* sink = new Sink(key);
  DWORD cookie = 0;
  hr = cp->Advise(sink, &cookie);
  if (FAILED(hr)) { Log("attach", "ADVISE_FAILED", "hr=0x" + [] (HRESULT h){ std::ostringstream o; o<<std::hex<<(unsigned)h; return o.str(); }(hr)); sink->Release(); cp->Release(); cpc->Release(); wb->Release(); return; }
  Log("attach", "EVENT_ADVISE_SUCCESS", "cookie=" + std::to_string(cookie) + " key=\"" + key + "\"");
  std::string contentReason;
  HWND contentHwnd = FindIeContentHwnd(hwnd, &contentReason);
  std::string tree = DumpWindowTree(hwnd, pid);
  Log("window", "IE_WINDOW_HIERARCHY", "ie_hwnd=" + std::to_string((uint64_t)(uintptr_t)hwnd) + " ie_pid=" + std::to_string(pid) + " content_hwnd=" + std::to_string((uint64_t)(uintptr_t)contentHwnd) + " reason=" + contentReason + "\n" + tree);
  BrowserTarget t; t.browser = wb; t.cookie = cookie; t.hwnd = hwnd; t.pid = pid; t.contentHwnd = contentHwnd; t.exePath = exe; t.arch = arch; t.key = key;
  g_attached[key] = t;
  cp->Release(); cpc->Release();
  // sink kept alive by connection point; release our local ref
  sink->Release();
}

static void ScanShellWindows() {
  IShellWindows* sw = nullptr;
  HRESULT hr = CoCreateInstance(CLSID_ShellWindows, nullptr, CLSCTX_ALL, IID_IShellWindows, (void**)&sw);
  if (FAILED(hr) || !sw) { Log("scan", "SHELLWINDOWS_CREATE_FAILED", "hr=0x" + [] (HRESULT h){ std::ostringstream o; o<<std::hex<<(unsigned)h; return o.str(); }(hr)); return; }
  long count = 0; sw->get_Count(&count);
  Log("scan", "SHELLWINDOWS_COUNT", "count=" + std::to_string(count));
  for (long i = 0; i < count; i++) {
    VARIANT idx; VariantInit(&idx); idx.vt = VT_I4; idx.lVal = i;
    IDispatch* disp = nullptr;
    if (SUCCEEDED(sw->Item(idx, &disp)) && disp) {
      TryAttachBrowser(disp);
      disp->Release();
    }
    VariantClear(&idx);
  }
  sw->Release();
}

static void CleanupDead() {
  for (auto it = g_attached.begin(); it != g_attached.end(); ) {
    HWND hwnd = it->second.hwnd;
    if (hwnd && !IsWindow(hwnd)) {
      Log("lifecycle", "BROWSER_DISCONNECTED", "reason=hwnd_gone key=\"" + it->first + "\"");
      if (it->second.browser) it->second.browser->Release();
      it = g_attached.erase(it);
    } else ++it;
  }
}

int wmain(int argc, wchar_t** argv) {
  std::wstring bootstrap = phase75::ipc::DefaultBootstrapPath();
  DWORD durationMs = 60000;
  DWORD scanMs = 1000;
  std::wstring shutdownEventName;
  g_logPath = L"RebornIeIntegrationAgentI95.log";
  for (int i=1;i<argc;i++) {
    if (wcscmp(argv[i],L"--bootstrap")==0 && i+1<argc) bootstrap = argv[++i];
    else if (wcscmp(argv[i],L"--duration-ms")==0 && i+1<argc) durationMs = (DWORD)_wtoi(argv[++i]);
    else if (wcscmp(argv[i],L"--scan-ms")==0 && i+1<argc) scanMs = (DWORD)_wtoi(argv[++i]);
    else if (wcscmp(argv[i],L"--log")==0 && i+1<argc) g_logPath = argv[++i];
    else if (wcscmp(argv[i],L"--shutdown-event")==0 && i+1<argc) shutdownEventName = argv[++i];
  }
  {
    std::lock_guard<std::mutex> lock(g_logMu);
    auto parent = std::filesystem::path(g_logPath).parent_path();
    if (!parent.empty()) std::filesystem::create_directories(parent);
  }
  Log("agent", "AGENT_START", "version=I95 bootstrap=\"" + WideToUtf8(bootstrap) + "\" duration_ms=" + std::to_string(durationMs) + " scan_ms=" + std::to_string(scanMs) + " shutdown_event=" + WideToUtf8(shutdownEventName));
  HANDLE shutdownEvent = nullptr;
  if (!shutdownEventName.empty()) {
    shutdownEvent = OpenEventW(SYNCHRONIZE, FALSE, shutdownEventName.c_str());
    if (!shutdownEvent) {
      shutdownEvent = CreateEventW(nullptr, TRUE, FALSE, shutdownEventName.c_str());
    }
    if (shutdownEvent) Log("agent", "SHUTDOWN_EVENT_READY", "name=" + WideToUtf8(shutdownEventName));
    else Log("agent", "SHUTDOWN_EVENT_OPEN_FAILED", "name=" + WideToUtf8(shutdownEventName) + " gle=" + std::to_string(GetLastError()));
  }
  HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  if (FAILED(hr)) { Log("agent", "COM_INIT_FAILED", "hr=0x"); return 2; }
  Log("com", "COM_INITIALIZE_SUCCESS", "apartment=STA");

  g_ipc.Start(bootstrap);

  DWORD start = GetTickCount();
  DWORD lastScan = 0;
  DWORD lastHeartbeat = 0;
  uint64_t scanCount = 0;
  MSG msg;
  while ((GetTickCount() - start) < durationMs) {
    if (shutdownEvent && WaitForSingleObject(shutdownEvent, 0) == WAIT_OBJECT_0) {
      Log("agent", "SHUTDOWN_EVENT_SIGNALED", "reason=shutdown_event");
      break;
    }
    DWORD now = GetTickCount();
    if (now - lastScan >= scanMs) {
      scanCount++;
      ScanShellWindows();
      CleanupDead();
      Log("scan", "ENUM_SCAN_COMPLETE", "scan=" + std::to_string(scanCount) + " attached=" + std::to_string(g_attached.size()) + " ipc_sent=" + std::to_string(g_ipc.Sent()) + " ipc_dropped=" + std::to_string(g_ipc.Dropped()));
      lastScan = now;
    }
    if (now - lastHeartbeat >= 5000) {
      Log("heartbeat", "HEARTBEAT", "attached=" + std::to_string(g_attached.size()) + " sent=" + std::to_string(g_ipc.Sent()));
      lastHeartbeat = now;
    }
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
      if (msg.message == WM_QUIT) { Log("agent","WM_QUIT",""); goto done; }
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
    MsgWaitForMultipleObjectsEx(0, nullptr, 100, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
  }
done:
  Log("agent", "AGENT_SHUTDOWN", "reason=duration_or_quit sent=" + std::to_string(g_ipc.Sent()) + " dropped=" + std::to_string(g_ipc.Dropped()));
  g_ipc.Stop();
  // best-effort unadvise
  for (auto& kv : g_attached) {
    auto& t = kv.second;
    if (t.browser) {
      IConnectionPointContainer* cpc=nullptr;
      if (SUCCEEDED(t.browser->QueryInterface(IID_IConnectionPointContainer,(void**)&cpc)) && cpc) {
        IConnectionPoint* cp=nullptr;
        if (SUCCEEDED(cpc->FindConnectionPoint(DIID_DWebBrowserEvents2,&cp)) && cp) { cp->Unadvise(t.cookie); cp->Release(); }
        cpc->Release();
      }
      t.browser->Release();
      t.browser=nullptr;
    }
  }
  g_attached.clear();
  CoUninitialize();
  if (shutdownEvent) CloseHandle(shutdownEvent);
  return 0;
}










