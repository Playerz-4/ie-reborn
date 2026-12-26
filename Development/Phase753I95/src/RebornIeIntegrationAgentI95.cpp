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
#include <unordered_set>`n#include <deque>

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
static std::wstring Utf8ToWide(const std::string& s) {
  if (s.empty()) return {};
  int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
  std::wstring out(n, L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), out.data(), n);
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
  // keep scheme+host+path only (no query/fragment/userinfo) for diagnostics.
  try {
    std::string s = url;
    auto hash = s.find('#'); if (hash != std::string::npos) s.resize(hash);
    auto q = s.find('?');
    std::string base = (q == std::string::npos) ? s : s.substr(0, q);
    // strip userinfo if present
    auto scheme = base.find("://");
    if (scheme != std::string::npos) {
      auto at = base.find('@', scheme + 3);
      auto slash = base.find('/', scheme + 3);
      if (at != std::string::npos && (slash == std::string::npos || at < slash)) {
        base = base.substr(0, scheme + 3) + base.substr(at + 1);
      }
    }
    if (q != std::string::npos) base += "?<redacted>";
    return base;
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
    std::thread([this, bootstrapPath]{ Worker(bootstrapPath); }).detach();
    return true;
  }
  void Stop() { stop_ = true; }
  void Enqueue(uint32_t browserInstance, uint64_t seq, const std::string& type, const std::string& url) {
    std::lock_guard<std::mutex> l(mu_);
    if (q_.size() >= 512) { dropped_++; Log("ipc", "IPC_EVENT_DROPPED", "reason=queue_full type=" + type); return; }
    q_.push_back(Item{browserInstance, seq, type, url});
  }
  uint64_t Sent() const { return sent_.load(); }
  uint64_t Dropped() const { return dropped_.load(); }
 private:
  struct Item { uint32_t browser; uint64_t seq; std::string type; std::string url; };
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
        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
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
        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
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
      if (!stop_) { Log("ipc", "IPC_RECONNECT_BEGIN", ""); std::this_thread::sleep_for(std::chrono::milliseconds(1000)); }
    }
  }
  std::atomic<bool> stop_{false};
  std::atomic<bool> connected_{false};
  std::atomic<uint64_t> sent_{0};
  std::atomic<uint64_t> dropped_{0};
  std::mutex mu_;
  std::deque<Item> q_;
};

static IpcForwarder g_ipc;

struct BrowserTarget {
  IWebBrowser2* browser = nullptr;
  DWORD cookie = 0;
  HWND hwnd = 0;
  DWORD pid = 0;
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
    g_ipc.Enqueue(BrowserInstanceIdFromHwnd(hwnd ? hwnd : (HWND)(uintptr_t)pid), seq, WideToUtf8(event), WideToUtf8(url));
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
  bool isIe = (exe.find(L"iexplore.exe") != std::wstring::npos || exe.find(L"IEXPLORE.EXE") != std::wstring::npos);
  Log("discovery", "IE_WINDOW_DISCOVERED", "hwnd=" + std::to_string((uint64_t)(uintptr_t)hwnd) + " pid=" + std::to_string(pid) + " arch=" + WideToUtf8(arch) + " exe=\"" + WideToUtf8(exe) + "\" isIexplore=" + (isIe?"true":"false") + " key=\"" + key + "\"");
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
  BrowserTarget t; t.browser = wb; t.cookie = cookie; t.hwnd = hwnd; t.pid = pid; t.exePath = exe; t.arch = arch; t.key = key;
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
  g_logPath = L"RebornIeIntegrationAgentI95.log";
  for (int i=1;i<argc;i++) {
    if (wcscmp(argv[i],L"--bootstrap")==0 && i+1<argc) bootstrap = argv[++i];
    else if (wcscmp(argv[i],L"--duration-ms")==0 && i+1<argc) durationMs = (DWORD)_wtoi(argv[++i]);
    else if (wcscmp(argv[i],L"--scan-ms")==0 && i+1<argc) scanMs = (DWORD)_wtoi(argv[++i]);
    else if (wcscmp(argv[i],L"--log")==0 && i+1<argc) g_logPath = argv[++i];
  }
  {
    std::lock_guard<std::mutex> lock(g_logMu);
    std::filesystem::create_directories(std::filesystem::path(g_logPath).parent_path());
  }
  Log("agent", "AGENT_START", "version=I95 bootstrap=\"" + WideToUtf8(bootstrap) + "\" duration_ms=" + std::to_string(durationMs) + " scan_ms=" + std::to_string(scanMs));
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
  return 0;
}



