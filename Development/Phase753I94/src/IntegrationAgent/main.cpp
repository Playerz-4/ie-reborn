#include <windows.h>
#include <ole2.h>
#include <ocidl.h>
#include <exdisp.h>
#include <exdispid.h>
#include <oleauto.h>
#include <shlwapi.h>
#include <tlhelp32.h>
#include <cstdio>
#include <cstdint>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <memory>
#include <mutex>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <chrono>
#include <atomic>
#include "BrowserEventSink.h"
#include "../Common/NavigationEvent.h"

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "advapi32.lib")

namespace ie_reborn::i94 {
namespace {

std::mutex g_logMu;
std::wofstream g_log;
std::atomic<unsigned long long> g_seq{0};
std::atomic<unsigned long long> g_scanCount{0};
std::atomic<unsigned long long> g_attachCount{0};
std::atomic<unsigned long long> g_eventCount{0};
DWORD g_pid = 0;

std::wstring NowUtc() {
  using namespace std::chrono;
  auto now = system_clock::now();
  auto t = system_clock::to_time_t(now);
  auto ms = duration_cast<milliseconds>(now.time_since_epoch()) % 1000;
  std::tm tm{};
  gmtime_s(&tm, &t);
  wchar_t buf[64];
  wcsftime(buf, 64, L"%Y-%m-%dT%H:%M:%S", &tm);
  wchar_t out[96];
  swprintf_s(out, L"%s.%03lldZ", buf, static_cast<long long>(ms.count()));
  return out;
}

std::wstring ArchOfSelf() {
#if defined(_M_X64)
  return L"x64";
#elif defined(_M_IX86)
  return L"x86";
#elif defined(_M_ARM64)
  return L"arm64";
#else
  return L"unknown";
#endif
}

void LogLine(const std::wstring& component, const std::wstring& op, const std::wstring& msg) {
  std::lock_guard<std::mutex> lock(g_logMu);
  std::wstringstream ss;
  ss << NowUtc() << L" pid=" << g_pid << L" tid=" << GetCurrentThreadId()
     << L" arch=" << ArchOfSelf() << L" [" << component << L"] " << op << L" " << msg;
  std::wstring full = ss.str();
  fwprintf(stdout, L"%ls\n", full.c_str());
  fflush(stdout);
  if (g_log.is_open()) { g_log << full << L"\n"; g_log.flush(); }
}

std::wstring HrStr(HRESULT hr) {
  wchar_t buf[32]; swprintf_s(buf, L"0x%08lX", static_cast<unsigned long>(hr)); return buf;
}

std::wstring BstrToW(BSTR b) { return b ? std::wstring(b, SysStringLen(b)) : L""; }

std::wstring VarToString(const VARIANT& v) {
  VARIANT v2; VariantInit(&v2);
  if (SUCCEEDED(VariantChangeType(&v2, &v, 0, VT_BSTR)) && v2.bstrVal) {
    std::wstring s = BstrToW(v2.bstrVal);
    VariantClear(&v2);
    return s;
  }
  VariantClear(&v2);
  if (v.vt == VT_BSTR) return BstrToW(v.bstrVal);
  return L"";
}

std::wstring GetExePathByPid(DWORD pid) {
  std::wstring path;
  HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
  if (!h) return path;
  wchar_t buf[MAX_PATH * 2];
  DWORD size = static_cast<DWORD>(std::size(buf));
  if (QueryFullProcessImageNameW(h, 0, buf, &size)) path.assign(buf, size);
  CloseHandle(h);
  return path;
}

std::wstring ArchOfPid(DWORD pid) {
  BOOL wow64 = FALSE;
  HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
  if (!h) return L"unknown";
  auto fn = reinterpret_cast<decltype(&IsWow64Process)>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "IsWow64Process"));
  if (fn && fn(h, &wow64)) {
    SYSTEM_INFO si{}; GetNativeSystemInfo(&si);
    bool os64 = (si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64 || si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_ARM64);
    CloseHandle(h);
    if (!os64) return L"x86";
    return wow64 ? L"x86" : L"x64";
  }
  CloseHandle(h);
  return L"unknown";
}

bool IsIexploreExe(const std::wstring& path) {
  if (path.empty()) return false;
  const wchar_t* base = PathFindFileNameW(path.c_str());
  if (!base) return false;
  return _wcsicmp(base, L"iexplore.exe") == 0;
}

struct Attachment {
  BrowserIdentity id;
  IWebBrowser2* browser = nullptr; // AddRef'd
  IConnectionPoint* cp = nullptr;  // AddRef'd
  DWORD cookie = 0;
  bool advised = false;
};

std::map<std::wstring, Attachment> g_attachments; // key = object_key
std::mutex g_mu;
std::atomic<bool> g_shutdown{false};

std::wstring MakeObjectKey(IWebBrowser2* browser, HWND hwnd, DWORD pid) {
  IUnknown* punk = nullptr;
  std::wstring key;
  if (SUCCEEDED(browser->QueryInterface(IID_IUnknown, (void**)&punk)) && punk) {
    wchar_t buf[128];
    swprintf_s(buf, L"punk=%p;hwnd=%llu;pid=%lu", punk,
               static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(hwnd)),
               static_cast<unsigned long>(pid));
    key = buf;
    punk->Release();
  } else {
    wchar_t buf[128];
    swprintf_s(buf, L"browser=%p;hwnd=%llu;pid=%lu", static_cast<void*>(browser),
               static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(hwnd)),
               static_cast<unsigned long>(pid));
    key = buf;
  }
  return key;
}

void LogEvent(const BrowserIdentity& id, const std::wstring& name, const std::wstring& url,
              const std::wstring& frame = L"", long flags = 0) {
  unsigned long long seq = ++g_seq;
  ++g_eventCount;
  std::wstringstream ss;
  ss << L"seq=" << seq << L" type=" << name
     << L" url=\"" << url << L"\" frame=\"" << frame << L"\" flags=" << flags
     << L" hwnd=" << id.hwnd << L" pid=" << id.pid << L" arch=" << id.arch
     << L" exe=\"" << id.exe_path << L"\" key=\"" << id.object_key << L"\"";
  LogLine(L"event", L"EVENT_RECEIVED", ss.str());
}

void Detach(const std::wstring& key, const wchar_t* reason) {
  Attachment a;
  {
    std::lock_guard<std::mutex> lock(g_mu);
    auto it = g_attachments.find(key);
    if (it == g_attachments.end()) return;
    a = it->second;
    g_attachments.erase(it);
  }
  if (a.advised && a.cp) {
    HRESULT hr = a.cp->Unadvise(a.cookie);
    LogLine(L"attach", L"EVENT_UNADVISE", L"hr=" + HrStr(hr) + L" key=\"" + a.id.object_key + L"\" reason=" + reason);
  }
  if (a.cp) a.cp->Release();
  if (a.browser) a.browser->Release();
  LogLine(L"attach", L"BROWSER_DISCONNECTED", L"key=\"" + a.id.object_key + L"\" reason=" + reason);
}

void AttachToBrowser(IWebBrowser2* browser) {
  if (!browser || g_shutdown.load()) return;
  SHANDLE_PTR hwndPtr = 0;
  HRESULT hrHwnd = browser->get_HWND(&hwndPtr);
  if (FAILED(hrHwnd)) {
    LogLine(L"attach", L"GET_HWND_FAILED", L"hr=" + HrStr(hrHwnd));
    return;
  }
  HWND hwnd = reinterpret_cast<HWND>(hwndPtr);
  DWORD pid = 0;
  GetWindowThreadProcessId(hwnd, &pid);
  std::wstring exe = GetExePathByPid(pid);
  std::wstring arch = ArchOfPid(pid);
  std::wstring key = MakeObjectKey(browser, hwnd, pid);

  {
    std::lock_guard<std::mutex> lock(g_mu);
    if (g_attachments.count(key)) {
      return; // already attached
    }
  }

  BrowserIdentity id;
  id.hwnd = static_cast<unsigned long>(reinterpret_cast<uintptr_t>(hwnd));
  id.pid = pid;
  id.parent_pid = 0;
  id.exe_path = exe;
  id.arch = arch;
  id.object_key = key;

  std::wstringstream ss;
  ss << L"hwnd=" << id.hwnd << L" pid=" << id.pid << L" arch=" << id.arch
     << L" exe=\"" << id.exe_path << L"\" isIexplore=" << (IsIexploreExe(exe) ? L"true" : L"false")
     << L" key=\"" << key << L"\"";
  LogLine(L"discovery", L"IE_WINDOW_CANDIDATE", ss.str());

  if (!IsIexploreExe(exe)) return;

  LogLine(L"attach", L"BROWSER_INTERFACE_ACQUIRED", L"key=\"" + key + L"\"");

  IConnectionPointContainer* cpc = nullptr;
  HRESULT hr = browser->QueryInterface(IID_IConnectionPointContainer, (void**)&cpc);
  if (FAILED(hr) || !cpc) {
    LogLine(L"attach", L"FIND_CONNECTION_POINT_FAILED", L"stage=QI_IConnectionPointContainer hr=" + HrStr(hr) + L" key=\"" + key + L"\"");
    return;
  }
  IConnectionPoint* cp = nullptr;
  hr = cpc->FindConnectionPoint(DIID_DWebBrowserEvents2, &cp);
  cpc->Release();
  if (FAILED(hr) || !cp) {
    LogLine(L"attach", L"FIND_CONNECTION_POINT_FAILED", L"stage=FindConnectionPoint hr=" + HrStr(hr) + L" key=\"" + key + L"\"");
    return;
  }
  LogLine(L"attach", L"CONNECTION_POINT_FOUND", L"key=\"" + key + L"\"");

  SinkCallbacks cb;
  cb.on_event = [id, key](const std::wstring& event, IDispatch*, DISPPARAMS* params) {
    std::wstring url;
    std::wstring frame;
    long flags = 0;
    if (params) {
      // DWebBrowserEvents2 parameters are in reverse order.
      if (event == L\"BeforeNavigate2\" && params->cArgs >= 7) {
        // reverse: [0]=Cancel [1]=Headers [2]=PostData [3]=TargetFrameName [4]=Flags [5]=URL [6]=pDisp
        url = VarToString(params->rgvarg[5]);
        frame = VarToString(params->rgvarg[3]);
        if (params->rgvarg[4].vt == VT_I4) flags = params->rgvarg[4].lVal;
        else if (params->rgvarg[4].vt == VT_UI4) flags = static_cast<long>(params->rgvarg[4].ulVal);
      } else if ((event == L\"NavigateComplete2\" || event == L\"DocumentComplete\") && params->cArgs >= 2) {
        // reverse: [0]=URL [1]=pDisp
        url = VarToString(params->rgvarg[0]);
      } else if (event == L\"NewWindow3\" && params->cArgs >= 5) {
        // reverse: [0]=bstrUrlContext [1]=bstrUrl [2]=dwFlags [3]=Cancel [4]=ppDisp
        url = VarToString(params->rgvarg[3]);
        if (url.empty()) url = VarToString(params->rgvarg[1]);
        if (params->rgvarg[2].vt == VT_I4) flags = params->rgvarg[2].lVal;
        else if (params->rgvarg[2].vt == VT_UI4) flags = static_cast<long>(params->rgvarg[2].ulVal);
      } else if (event == L\"NavigateError\" && params->cArgs >= 5) {
        // reverse: [0]=Cancel [1]=Frame [2]=StatusCode [3]=URL [4]=pDisp
        url = VarToString(params->rgvarg[1]);
        frame = VarToString(params->rgvarg[3]);
      } else if (event == L\"OnQuit\") {
        url = L\"\";
      }
    }
    LogEvent(id, event, url, frame, flags);
    if (event == L"OnQuit") {
      LogLine(L"event", L"ONQUIT_OBSERVED", L"key=\"" + key + L"\"");
    }
  };

  BrowserEventSink* sink = new BrowserEventSink(std::move(cb)); // refcount 1
  DWORD cookie = 0;
  LogLine(L"attach", L"EVENT_ADVISE_BEGIN", L"key=\"" + key + L"\"");
  hr = cp->Advise(sink, &cookie);
  if (FAILED(hr)) {
    LogLine(L"attach", L"ADVISE_FAILED", L"hr=" + HrStr(hr) + L" key=\"" + key + L"\"");
    sink->Release();
    cp->Release();
    return;
  }

  browser->AddRef();
  Attachment a;
  a.id = id;
  a.browser = browser;
  a.cp = cp;
  a.cookie = cookie;
  a.advised = true;
  {
    std::lock_guard<std::mutex> lock(g_mu);
    if (g_attachments.count(key)) {
      // race: someone attached meanwhile
      g_mu.unlock();
      cp->Unadvise(cookie);
      cp->Release();
      browser->Release();
      sink->Release();
      g_mu.lock();
      return;
    }
    g_attachments[key] = a;
  }
  ++g_attachCount;
  LogLine(L"attach", L"EVENT_ADVISE_SUCCESS", L"cookie=" + std::to_wstring(cookie) + L" key=\"" + key + L"\"");
  sink->Release(); // CP holds its own ref
}

void ScanShellWindows() {
  unsigned long long scanNo = ++g_scanCount;
  LogLine(L"scan", L"ENUM_SCAN_BEGIN", L"scan=" + std::to_wstring(scanNo));

  IShellWindows* spWindows = nullptr;
  HRESULT hr = CoCreateInstance(CLSID_ShellWindows, nullptr, CLSCTX_LOCAL_SERVER, IID_IShellWindows, (void**)&spWindows);
  if (FAILED(hr) || !spWindows) {
    LogLine(L"scan", L"SHELLWINDOWS_CREATE_FAILED", L"hr=" + HrStr(hr));
    LogLine(L"scan", L"ENUM_SCAN_COMPLETE", L"scan=" + std::to_wstring(scanNo) + L" result=error");
    return;
  }
  LogLine(L"scan", L"SHELLWINDOWS_CREATE_SUCCESS", L"");

  long count = 0;
  hr = spWindows->get_Count(&count);
  if (FAILED(hr)) {
    LogLine(L"scan", L"ENUMERATION_FAILED", L"stage=get_Count hr=" + HrStr(hr));
    spWindows->Release();
    LogLine(L"scan", L"ENUM_SCAN_COMPLETE", L"scan=" + std::to_wstring(scanNo) + L" result=error");
    return;
  }
  LogLine(L"scan", L"SHELLWINDOWS_COUNT", L"count=" + std::to_wstring(count));

  for (long i = 0; i < count; ++i) {
    VARIANT vi; VariantInit(&vi); vi.vt = VT_I4; vi.lVal = i;
    IDispatch* disp = nullptr;
    hr = spWindows->Item(vi, &disp);
    if (FAILED(hr) || !disp) {
      LogLine(L"scan", L"ENUM_ITEM_FAILED", L"index=" + std::to_wstring(i) + L" hr=" + HrStr(hr));
      VariantClear(&vi);
      continue;
    }
    IWebBrowser2* browser = nullptr;
    hr = disp->QueryInterface(IID_IWebBrowser2, (void**)&browser);
    disp->Release();
    VariantClear(&vi);
    if (FAILED(hr) || !browser) {
      LogLine(L"scan", L"QUERY_IWEBBROWSER_FAILED", L"index=" + std::to_wstring(i) + L" hr=" + HrStr(hr));
      continue;
    }
    AttachToBrowser(browser);
    browser->Release();
  }
  spWindows->Release();

  // Cleanup dead attachments (HWND gone)
  std::vector<std::wstring> dead;
  {
    std::lock_guard<std::mutex> lock(g_mu);
    for (auto& kv : g_attachments) {
      HWND hwnd = reinterpret_cast<HWND>(static_cast<uintptr_t>(kv.second.id.hwnd));
      if (!IsWindow(hwnd)) dead.push_back(kv.first);
    }
  }
  for (auto& k : dead) Detach(k, L"hwnd_gone");

  LogLine(L"scan", L"ENUM_SCAN_COMPLETE", L"scan=" + std::to_wstring(scanNo) + L" attached=" + std::to_wstring(g_attachments.size()));
}

void LogHeartbeat() {
  size_t attached = 0;
  { std::lock_guard<std::mutex> lock(g_mu); attached = g_attachments.size(); }
  LogLine(L"agent", L"HEARTBEAT", L"scans=" + std::to_wstring(g_scanCount.load()) +
      L" attached=" + std::to_wstring(attached) +
      L" events=" + std::to_wstring(g_eventCount.load()));
}

} // namespace
} // namespace ie_reborn::i94

int wmain(int argc, wchar_t** argv) {
  using namespace ie_reborn::i94;
  g_pid = GetCurrentProcessId();
  std::wstring logPath = L"i94_agent.log";
  DWORD maxMs = 0;
  DWORD scanIntervalMs = 1000;
  for (int i = 1; i < argc; ++i) {
    if (wcscmp(argv[i], L"--log") == 0 && i + 1 < argc) { logPath = argv[++i]; }
    else if (wcscmp(argv[i], L"--duration-ms") == 0 && i + 1 < argc) { maxMs = static_cast<DWORD>(_wtoi(argv[++i])); }
    else if (wcscmp(argv[i], L"--scan-ms") == 0 && i + 1 < argc) { scanIntervalMs = static_cast<DWORD>(_wtoi(argv[++i])); if (scanIntervalMs < 250) scanIntervalMs = 250; }
  }
  g_log.open(logPath, std::ios::out | std::ios::app);
  LogLine(L"agent", L"AGENT_START", L"log=\"" + logPath + L"\" scan_ms=" + std::to_wstring(scanIntervalMs) + L" duration_ms=" + std::to_wstring(maxMs));
  LogLine(L"agent", L"PROCESS_IDENTITY", L"exe_arch=" + ArchOfSelf());

  LogLine(L"com", L"COM_INITIALIZE_BEGIN", L"model=STA");
  HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  if (FAILED(hr)) {
    LogLine(L"com", L"COM_INITIALIZE_FAILED", L"hr=" + HrStr(hr));
    if (g_log.is_open()) g_log.close();
    return 2;
  }
  LogLine(L"com", L"COM_INITIALIZE_SUCCESS", L"hr=" + HrStr(hr));

  // Initial scan (zero windows is normal).
  ScanShellWindows();
  LogLine(L"agent", L"MESSAGE_LOOP_START", L"");

  UINT_PTR timer = SetTimer(nullptr, 0, scanIntervalMs, nullptr);
  if (timer == 0) {
    LogLine(L"agent", L"TIMER_CREATE_FAILED", L"GetLastError=" + std::to_wstring(GetLastError()));
  } else {
    LogLine(L"agent", L"TIMER_CREATED", L"timer_id=" + std::to_wstring(static_cast<unsigned long long>(timer)) + L" interval_ms=" + std::to_wstring(scanIntervalMs));
  }

  MSG msg;
  auto start = GetTickCount64();
  ULONGLONG lastHeartbeat = start;
  while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
    if (msg.message == WM_TIMER && msg.hwnd == nullptr && msg.wParam == timer) {
      ScanShellWindows();
      ULONGLONG now = GetTickCount64();
      if (now - lastHeartbeat >= 5000) {
        LogHeartbeat();
        lastHeartbeat = now;
      }
      if (maxMs > 0 && (now - start) >= maxMs) {
        LogLine(L"agent", L"AGENT_SHUTDOWN", L"reason=duration_elapsed");
        PostQuitMessage(0);
      }
    } else if (msg.message == WM_QUIT) {
      break;
    }
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  if (timer) KillTimer(nullptr, timer);

  // cleanup
  std::vector<std::wstring> keys;
  { std::lock_guard<std::mutex> lock(g_mu); for (auto& kv : g_attachments) keys.push_back(kv.first); }
  LogLine(L"agent", L"AGENT_SHUTDOWN", L"cleanup_attachments=" + std::to_wstring(keys.size()));
  for (auto& k : keys) Detach(k, L"shutdown");
  CoUninitialize();
  LogLine(L"agent", L"AGENT_EXIT", L"scans=" + std::to_wstring(g_scanCount.load()) + L" events=" + std::to_wstring(g_eventCount.load()));
  if (g_log.is_open()) g_log.close();
  return 0;
}

