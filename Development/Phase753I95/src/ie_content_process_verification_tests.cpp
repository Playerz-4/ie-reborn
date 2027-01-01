#include <windows.h>
#include <iostream>
#include <string>
#include <vector>
#include "IeContentProcessVerification.h"

static int g_fail = 0;
#define CHECK(name, cond) do { if (cond) { std::cout << "PASS: " << name << "\n"; } else { std::cout << "FAIL: " << name << "\n"; ++g_fail; } } while(0)

static std::wstring Canon(const std::wstring& p) { return phase753i95::CanonicalFilePath(p); }

int wmain() {
  using namespace phase753i95;

  auto endsWithInsensitive = [](const std::wstring& s, const std::wstring& suffix) -> bool {
    if (s.size() < suffix.size()) return false;
    return _wcsicmp(s.c_str() + (s.size() - suffix.size()), suffix.c_str()) == 0;
  };

  // Path classification: x64 process expects Program Files IE.
  {
    bool supported = false;
    auto p = ExpectedGenuineIePathForProcessMachine(IMAGE_FILE_MACHINE_AMD64, &supported);
    CHECK("x64 path supported", supported && !p.empty());
    CHECK("x64 path ends with Program Files\\Internet Explorer\\iexplore.exe",
          endsWithInsensitive(p, L"\\Program Files\\Internet Explorer\\iexplore.exe"));
  }
  // x86 process expects Program Files (x86) on x64 Windows hosts.
  {
    bool supported = false;
    auto p = ExpectedGenuineIePathForProcessMachine(IMAGE_FILE_MACHINE_I386, &supported);
    CHECK("x86 path supported", supported && !p.empty());
    USHORT pm=0,nm=0; auto fn=(decltype(&IsWow64Process2))GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"IsWow64Process2");
    const bool hostX64 = fn && fn(GetCurrentProcess(), &pm, &nm) && nm == IMAGE_FILE_MACHINE_AMD64;
    if (hostX64) {
      CHECK("x86 path uses Program Files (x86) on x64 host",
            p.find(L"\\Program Files (x86)\\Internet Explorer\\iexplore.exe") != std::wstring::npos);
    } else {
      CHECK("x86 path uses Program Files on x86 host",
            p.find(L"\\Program Files\\Internet Explorer\\iexplore.exe") != std::wstring::npos);
    }
  }
  // Unsupported arch rejected.
  {
    bool supported = true;
    auto p = ExpectedGenuineIePathForProcessMachine(IMAGE_FILE_MACHINE_ARM64, &supported);
    CHECK("arm64 unsupported for IE content verifier", !supported && p.empty());
  }

  // ClassifyIeContentPath accepts exact canonical expected path and rejects others.
  {
    bool supported=false;
    auto expected = ExpectedGenuineIePathForProcessMachine(IMAGE_FILE_MACHINE_I386, &supported);
    auto cexpected = Canon(expected);
    // If IE not installed on runner, canonical expected may be empty; still validate rejection behavior.
    auto bad = ClassifyIeContentPath(IMAGE_FILE_MACHINE_I386, L"C:\\Windows\\System32\\notepad.exe");
    CHECK("untrusted path rejected", !bad.ok && bad.reason == "CONTENT_PROCESS_UNTRUSTED_PATH");
    auto badName = ClassifyIeContentPath(IMAGE_FILE_MACHINE_I386, L"C:\\Temp\\iexplore.exe");
    CHECK("same filename wrong dir rejected", !badName.ok && badName.reason == "CONTENT_PROCESS_UNTRUSTED_PATH");
    auto missing = ClassifyIeContentPath(IMAGE_FILE_MACHINE_I386, L"");
    CHECK("missing path rejected", !missing.ok);
    if (!cexpected.empty()) {
      auto good = ClassifyIeContentPath(IMAGE_FILE_MACHINE_I386, cexpected);
      CHECK("canonical genuine x86 IE path accepted", good.ok);
    } else {
      std::cout << "SKIP: canonical genuine x86 IE path accepted (IE x86 not present on host)\n";
    }
  }
  {
    bool supported=false;
    auto expected = ExpectedGenuineIePathForProcessMachine(IMAGE_FILE_MACHINE_AMD64, &supported);
    auto cexpected = Canon(expected);
    if (!cexpected.empty()) {
      auto good = ClassifyIeContentPath(IMAGE_FILE_MACHINE_AMD64, cexpected);
      CHECK("canonical genuine x64 IE path accepted", good.ok);
    } else {
      std::cout << "SKIP: canonical genuine x64 IE path accepted (IE x64 not present on host)\n";
    }
  }

  // PE machine detection on a known system binary.
  {
    wchar_t sysDir[MAX_PATH] = {};
    GetSystemDirectoryW(sysDir, MAX_PATH);
    std::wstring cmd = std::wstring(sysDir) + L"\\cmd.exe";
    USHORT machine = 0; std::string reason;
    bool ok = GetPeMachine(cmd, &machine, &reason);
    CHECK("GetPeMachine reads cmd.exe", ok);
    CHECK("cmd.exe PE machine is recognized", machine == IMAGE_FILE_MACHINE_AMD64 || machine == IMAGE_FILE_MACHINE_I386 || machine == IMAGE_FILE_MACHINE_ARM64);
    USHORT pm=0,nm=0; auto fn=(decltype(&IsWow64Process2))GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"IsWow64Process2");
    if (fn && fn(GetCurrentProcess(), &pm, &nm)) {
      // For a WOW64 process, GetSystemDirectoryW returns SysWOW64 (x86 binaries).
      // For a native process, it returns System32 (native binaries).
      const USHORT effective = (pm == IMAGE_FILE_MACHINE_UNKNOWN) ? nm : pm;
      if (effective == IMAGE_FILE_MACHINE_AMD64 || effective == IMAGE_FILE_MACHINE_I386 || effective == IMAGE_FILE_MACHINE_ARM64) {
        CHECK("cmd.exe PE machine matches process effective machine", machine == effective);
      } else {
        std::cout << "SKIP: effective machine id not recognized (" << effective << ")\n";
      }
    }
  }

  // Cross-bitness process inspection: from x64 test, inspect a WOW64 x86 process (SysWOW64 cmd.exe) when present.
  {
    USHORT pm=0,nm=0; auto fn=(decltype(&IsWow64Process2))GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"IsWow64Process2");
    const bool hostX64 = fn && fn(GetCurrentProcess(), &pm, &nm) && nm == IMAGE_FILE_MACHINE_AMD64 && pm == IMAGE_FILE_MACHINE_UNKNOWN;
    if (hostX64) {
      wchar_t winDir[MAX_PATH] = {};
      GetWindowsDirectoryW(winDir, MAX_PATH);
      std::wstring wow64Cmd = std::wstring(winDir) + L"\\SysWOW64\\cmd.exe";
      auto canon = Canon(wow64Cmd);
      if (!canon.empty()) {
        STARTUPINFOW si{}; si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        std::wstring cmdLine = L"\"" + wow64Cmd + L"\" /c ping -n 3 127.0.0.1 >nul";
        std::vector<wchar_t> buf(cmdLine.begin(), cmdLine.end());
        buf.push_back(L'\0');
        BOOL created = CreateProcessW(canon.c_str(), buf.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
        CHECK("spawned WOW64 x86 child process", created == TRUE);
        if (created) {
          auto arch = GetProcessArchInfo(pi.hProcess);
          CHECK("cross-bitness arch detected as x86", arch.known && arch.name == "x86" && arch.processMachine == IMAGE_FILE_MACHINE_I386);
          wchar_t procBuf[MAX_PATH*2] = {}; DWORD sz = (DWORD)std::size(procBuf);
          BOOL gotPath = QueryFullProcessImageNameW(pi.hProcess, 0, procBuf, &sz);
          CHECK("cross-bitness path query succeeded", gotPath == TRUE);
          if (gotPath) {
            auto cproc = Canon(std::wstring(procBuf, sz));
            CHECK("cross-bitness path canonicalizes to SysWOW64 cmd.exe", !cproc.empty() && _wcsicmp(cproc.c_str(), canon.c_str()) == 0);
            USHORT peMachine = 0; std::string reason;
            CHECK("cross-bitness PE machine is x86", GetPeMachine(cproc, &peMachine, &reason) && peMachine == IMAGE_FILE_MACHINE_I386);
          }
          TerminateProcess(pi.hProcess, 0);
          WaitForSingleObject(pi.hProcess, 5000);
          CloseHandle(pi.hThread);
          CloseHandle(pi.hProcess);
        }
      } else {
        std::cout << "SKIP: SysWOW64 cmd.exe not present\n";
      }
    } else {
      std::cout << "SKIP: cross-bitness WOW64 inspection (not running as x64 native process)\n";
    }
  }

  // Rejection: PID 0 / missing path / bad PE.
  {
    USHORT m = 0; std::string reason;
    CHECK("GetPeMachine rejects missing file", !GetPeMachine(L"C:\\nope\\missing.exe", &m, &reason));
    CHECK("missing file reason set", !reason.empty());
  }

  if (g_fail == 0) { std::cout << "ALL PASS\n"; return 0; }
  std::cout << "FAILURES=" << g_fail << "\n";
  return 1;
}



