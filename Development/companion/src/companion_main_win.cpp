#include "companion_handler.h"
#include "companion_ie_sync.h"
#include "companion_ie_com.h"
#include "companion_tab_manager.h"
#include "companion_log.h"
#include "companion_selftest.h"
#include "companion_window.h"

#include "include/base/cef_logging.h"
#include "include/cef_app.h"
#include "include/cef_browser.h"
#include "include/cef_sandbox_win.h"
#include "include/cef_version.h"
#include "include/cef_version_info.h"
#include "include/wrapper/cef_library_loader.h"

#include <shellapi.h>
#include <shlobj.h>
#include <sstream>
#include <string>
#include <cstdlib>

namespace companion {

namespace {

IEComController* g_iecom = nullptr;
CompanionHandler* g_handler = nullptr;
TabManager* g_tabs = nullptr;
IESyncController* g_sync = nullptr;
HWND g_ie_frame = nullptr;
std::wstring g_initial_url;

void CALLBACK SyncUiTimerProc(HWND, UINT, UINT_PTR, DWORD) {
  if (!g_iecom || !g_handler) return;
  std::wstring title = g_handler->last_title();
  std::wstring url = g_handler->last_url();
  if (!title.empty()) g_iecom->SetFrameTitle(title);
  if (!url.empty()) g_iecom->SetAddressBarText(url);
}

class CompanionApp : public CefApp {
 public:
  IMPLEMENT_REFCOUNTING(CompanionApp);
};

std::wstring ModuleDir() {
  wchar_t path[MAX_PATH] = {};
  DWORD len = GetModuleFileNameW(GetModuleHandleW(nullptr), path, MAX_PATH);
  if (len == 0 || len >= MAX_PATH) return L".";
  std::wstring full(path, len);
  size_t slash = full.find_last_of(L"\\/");
  return slash == std::wstring::npos ? L"." : full.substr(0, slash);
}

std::wstring ArgValue(int argc, LPWSTR* argv, const wchar_t* name) {
  std::wstring prefix = std::wstring(L"--") + name + L"=";
  for (int i = 0; i < argc; ++i) {
    std::wstring arg(argv[i]);
    if (arg.compare(0, prefix.size(), prefix) == 0) {
      return arg.substr(prefix.size());
    }
  }
  return L"";
}

bool HasArg(int argc, LPWSTR* argv, const wchar_t* name) {
  std::wstring flag = std::wstring(L"--") + name;
  for (int i = 0; i < argc; ++i) {
    if (flag == argv[i]) return true;
  }
  return false;
}

std::wstring FirstUrlArg(int argc, LPWSTR* argv) {
  for (int i = 1; i < argc; ++i) {
    std::wstring arg(argv[i]);
    if (!arg.empty() && arg[0] != L'-' && arg[0] != L'/') return arg;
  }
  return L"";
}

std::wstring UrlEncodeComponent(const std::wstring& s) {
  static const wchar_t* hex = L"0123456789ABCDEF";
  std::wstring out;
  for (wchar_t c : s) {
    if ((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9') ||
        c == L'-' || c == L'_' || c == L'.' || c == L'~') {
      out.push_back(c);
    } else if (c == L' ') {
      out += L"%20";
    } else {
      unsigned char b = static_cast<unsigned char>(c < 0x80 ? c : L'?');
      out.push_back(L'%');
      out.push_back(hex[(b >> 4) & 0xF]);
      out.push_back(hex[b & 0xF]);
    }
  }
  return out;
}

std::wstring NormalizeUrlOrSearch(const std::wstring& input) {
  std::wstring s = input;
  // trim
  while (!s.empty() && (s.front() == L' ' || s.front() == L'\t')) s.erase(s.begin());
  while (!s.empty() && (s.back() == L' ' || s.back() == L'\t')) s.pop_back();
  if (s.empty()) return s;
  // Already a URL with scheme
  if (s.find(L"://") != std::wstring::npos) return s;
  if (s.rfind(L"about:", 0) == 0) return s;
  // If it looks like a domain (has dot, no spaces) or localhost, treat as URL.
  bool hasSpace = s.find(L' ') != std::wstring::npos;
  bool hasDot = s.find(L'.') != std::wstring::npos;
  bool isLocalhost = (s == L"localhost" || s.rfind(L"localhost:", 0) == 0);
  if (!hasSpace && (hasDot || isLocalhost)) {
    return L"https://" + s;
  }
  // Otherwise treat as Bing search query.
  return L"https://www.bing.com/search?q=" + UrlEncodeComponent(s);
}

void ConfigureSettings(CefSettings& settings, const std::wstring& module_dir) {
  wchar_t localAppData[MAX_PATH] = {};
  std::wstring profile;
  if (SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, SHGFP_TYPE_CURRENT,
                       localAppData) == S_OK) {
    profile = std::wstring(localAppData) + L"\\IERebornCompanion\\Profile";
  } else {
    profile = module_dir + L"\\Profile";
  }
  CreateDirectoryW(profile.c_str(), nullptr);

  settings.no_sandbox = 0;  // Sandbox is initialized by bootstrap.exe.
  settings.multi_threaded_message_loop = 0;
  settings.windowless_rendering_enabled = 0;
  settings.command_line_args_disabled = 0;
  CefString(&settings.cache_path) = CefString(profile.c_str());
  CefString(&settings.resources_dir_path) = CefString(module_dir.c_str());
  CefString(&settings.locales_dir_path) = CefString((module_dir + L"\\locales").c_str());
  std::wstring cef_log = module_dir + L"\\companion-cef.log";
  CefString(&settings.log_file) = CefString(cef_log.c_str());
  settings.log_severity = LOGSEVERITY_WARNING;
}

}  // namespace

}  // namespace companion

extern "C" CEF_BOOTSTRAP_EXPORT int RunWinMain(HINSTANCE hInstance,
                                               LPWSTR lpCmdLine,
                                               int nCmdShow,
                                               void* sandbox_info,
                                               cef_version_info_t* version_info) {
  using namespace companion;

  int argc = 0;
  LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
  std::wstring module_dir = ModuleDir();
  std::wstring log_arg = argv ? ArgValue(argc, argv, L"log") : L"";
  std::wstring log_path = log_arg.empty() ? (module_dir + L"\\companion-run.log") : log_arg;
  InitLog(log_path);

  LogLine("BOOTSTRAP RunWinMain entered");
  LogLine(std::string("CEF_VERSION=") + CEF_VERSION);
  LogLine("CEF_API_VERSION=" + std::to_string(static_cast<int>(CEF_API_VERSION)));
#ifdef CEF_USE_BOOTSTRAP
  LogLine("CEF_USE_BOOTSTRAP=1");
#else
  LogLine("CEF_USE_BOOTSTRAP=0");
#endif
  {
    std::ostringstream out;
    out << "SANDBOX_INFO ptr=" << sandbox_info
        << " versionInfo=" << version_info;
    if (version_info && version_info->size > 0) {
      out << " cef=" << version_info->cef_version_major << "."
          << version_info->cef_version_minor << "."
          << version_info->cef_version_patch
          << " chromium=" << version_info->chrome_version_major << "."
          << version_info->chrome_version_minor << "."
          << version_info->chrome_version_build << "."
          << version_info->chrome_version_patch;
#if CEF_API_ADDED(14600)
      if (version_info->size >= CEF_VERSION_INFO_SIZE_WITH_SANDBOX_HASH) {
        out << " sandboxCompatHash=" << version_info->sandbox_compat_hash;
      }
#endif
    }
    LogLine(out.str());
  }
  FARPROC is_sandboxed = GetProcAddress(GetModuleHandleW(nullptr), "IsSandboxedProcess");
  LogLine(std::string("BOOTSTRAP IsSandboxedProcess_export=") +
          (is_sandboxed ? "present" : "missing"));

  CefMainArgs args(hInstance);
  CefRefPtr<CompanionApp> app = new CompanionApp();

  cef::logging::ScopedEarlySupport scoped_logging({});
  cef_version_info_t compiled_version_info = {};
  cef_version_info_t* loader_version_info = version_info;
  if (!loader_version_info || loader_version_info->size == 0) {
    CEF_POPULATE_VERSION_INFO(&compiled_version_info);
    loader_version_info = &compiled_version_info;
  }
  CefScopedLibraryLoader library_loader;
  if (!library_loader.LoadInSubProcessAssert(loader_version_info)) {
    std::wstring libcef = module_dir + L"\\libcef.dll";
    if (!library_loader.LoadInMainAssert(libcef.c_str(), nullptr, true,
                                         loader_version_info)) {
      LogLine("ERROR failed to load libcef.dll");
      LocalFree(argv);
      CloseLog();
      return 1;
    }
  }
  LogLine("LIBCEF loaded");

  int exit_code = CefExecuteProcess(args, app, sandbox_info);
  if (exit_code >= 0) {
    LogLine("PROCESS subprocess exit=" + std::to_string(exit_code));
    LocalFree(argv);
    CloseLog();
    return exit_code;
  }

  // Never fall back to --no-sandbox.
  if (!sandbox_info) {
    LogLine("ERROR sandbox_info is null; refusing to start browser process");
    LocalFree(argv);
    CloseLog();
    return 2;
  }

  CefSettings settings;
  ConfigureSettings(settings, module_dir);
  LogLine(std::string("CEF_INIT no_sandbox=") + (settings.no_sandbox ? "1" : "0"));
  if (!CefInitialize(args, settings, app, sandbox_info)) {
    int code = CefGetExitCode();
    LogLine("ERROR CefInitialize failed code=" + std::to_string(code));
    LocalFree(argv);
    CloseLog();
    return code != 0 ? code : 3;
  }
  LogLine("CEF_INIT succeeded");

  std::wstring url = argv ? ArgValue(argc, argv, L"url") : L"";
  if (url.empty() && argv) url = FirstUrlArg(argc, argv);
  if (url.empty()) url = L"about:blank";
  bool selftest = argv && HasArg(argc, argv, L"selftest");
  bool attach_ie = argv && HasArg(argc, argv, L"attach-ie");
  bool attach_existing = argv && HasArg(argc, argv, L"attach-existing");
  std::wstring ie_hwnd_arg = argv ? ArgValue(argc, argv, L"ie-hwnd") : L"";
  LocalFree(argv);

  if (!CompanionWindow::Register()) {
    CefShutdown();
    CloseLog();
    return 4;
  }

  CompanionWindow window;
  bool overlay = attach_ie || attach_existing || !ie_hwnd_arg.empty();
  if (overlay) {
    if (!window.CreateOverlay(url)) {
      CefShutdown();
      CloseLog();
      return 5;
    }
  } else {
    if (!window.Create(nCmdShow, url)) {
      CefShutdown();
      CloseLog();
      return 5;
    }
  }

  CefRefPtr<CompanionHandler> handler;
  CefBrowserSettings browser_settings;
  TabManager tab_manager(&window, browser_settings);

  IESyncController sync;
  IEComController iecom;

  if (!overlay) {
    handler = new CompanionHandler(&window);
    CefWindowInfo window_info;
    RECT bounds = {0, 40 + 28, 1024, 720};
    window_info.SetAsChild(window.hwnd(), CefRect(bounds.left, bounds.top,
                                                   bounds.right - bounds.left,
                                                   bounds.bottom - bounds.top));
    if (!CefBrowserHost::CreateBrowserSync(window_info, handler,
                                           CefString(url.c_str()),
                                           browser_settings, nullptr, nullptr)) {
      LogLine("ERROR CreateBrowserSync failed");
      window.Close();
      CefRunMessageLoop();
      CefShutdown();
      CloseLog();
      return 6;
    }
    LogLineW(L"BROWSER created initial_url=" + url);
  } else {
    HWND ie_frame = nullptr;
    if (!ie_hwnd_arg.empty()) {
      ie_frame = reinterpret_cast<HWND>(wcstoull(ie_hwnd_arg.c_str(), nullptr, 16));
      LogLineW(L"SYNC using ie-hwnd=" + ie_hwnd_arg);
    } else if (attach_existing) {
      ie_frame = IESyncController::FindVisibleIEFrame(0);
      if (!ie_frame) {
        LogLine("ERROR no visible IEFrame found");
        window.Close();
        CefRunMessageLoop();
        CefShutdown();
        CloseLog();
        return 7;
      }
      LogLine("SYNC attached to existing visible IEFrame");
    } else {
      std::wstring err;
      ie_frame = IESyncController::LaunchIE(url, &err);
      if (!ie_frame) {
        LogLineW(L"ERROR LaunchIE failed: " + err);
        window.Close();
        CefRunMessageLoop();
        CefShutdown();
        CloseLog();
        return 7;
      }
      LogLine("SYNC launched IE via COM");
    }
    if (!sync.Attach(ie_frame, &window)) {
      window.Close();
      CefRunMessageLoop();
      CefShutdown();
      CloseLog();
      return 8;
    }

    // Create one CEF browser per existing IE tab.
    auto tabs = IESyncController::EnumerateTabs(ie_frame);
    HWND active_tab = IESyncController::FindActiveTab(ie_frame);
    if (tabs.empty() && active_tab) tabs[active_tab] = nullptr;
    if (tabs.empty()) {
      // Fallback: no tab windows detected; create one synthetic browser.
      tabs[(HWND)ie_frame] = sync.content_hwnd();
      active_tab = (HWND)ie_frame;
      LogLine("TAB fallback: no IE tabs enumerated, using frame as single tab key");
    }
    for (auto& kv : tabs) {
      TabEntry* e = tab_manager.EnsureTab(kv.first, url);
      if (e) e->content_hwnd = kv.second;
    }
    if (active_tab) tab_manager.SetActiveTab(active_tab);
    LogLine("TAB initial count=" + std::to_string(static_cast<int>(tab_manager.count())));

    // Best-effort COM hook: cancel Trident navigations and route to active CEF tab.
    if (iecom.AttachToFrame(ie_frame)) {
      iecom.SetNavigateCallback([&tab_manager](const std::wstring& navUrl) {
        std::wstring url = NormalizeUrlOrSearch(navUrl);
        LogLineW(L"NAV route-to-chromium url=" + url);
        TabEntry* active = tab_manager.active();
        if (!active || !active->browser) return;
        CefRefPtr<CefFrame> frame = active->browser->GetMainFrame();
        if (frame) frame->LoadURL(url);
      });
      iecom.SetCommandCallback([&tab_manager](IEComController::Command cmd) {
        TabEntry* active = tab_manager.active();
        if (!active || !active->browser) return;
        switch (cmd) {
          case IEComController::Command::Back: if (active->browser->CanGoBack()) active->browser->GoBack(); break;
          case IEComController::Command::Forward: if (active->browser->CanGoForward()) active->browser->GoForward(); break;
          case IEComController::Command::Refresh: active->browser->Reload(); break;
          case IEComController::Command::Stop: active->browser->StopLoad(); break;
        }
      });
    }
    g_iecom = &iecom;
    g_handler = nullptr; // multi-tab: handlers owned per tab

    // Periodic tab sync + UI sync.
    g_tabs = &tab_manager;
    g_sync = &sync;
    g_ie_frame = ie_frame;
    g_initial_url = url;
    SetTimer(window.hwnd(), 0x4954 /*IT*/, 500, [](HWND, UINT, UINT_PTR, DWORD) {
      if (!g_tabs || !g_sync) return;
      if (g_iecom) {
        g_iecom->Refresh();
        g_iecom->PollLocationChanges(); // fallback for missed BeforeNavigate2 (e.g. Favorites)
      }
      auto live = IESyncController::EnumerateTabs(g_ie_frame);
      HWND active = IESyncController::FindActiveTab(g_ie_frame);
      if (live.empty() && active) live[active] = nullptr;
      if (live.empty()) {
        // Fallback for IE layouts where TabWindowClass is not exposed as expected.
        live[(HWND)g_ie_frame] = g_sync->content_hwnd();
        active = (HWND)g_ie_frame;
      }
      // Create any new tabs.
      for (auto& kv : live) {
        if (!g_tabs->Find(kv.first)) {
          TabEntry* e = g_tabs->EnsureTab(kv.first, L"about:blank");
          if (e) e->content_hwnd = kv.second;
        } else {
          g_tabs->SetContentHwnd(kv.first, kv.second);
        }
      }
      g_tabs->PruneMissing(live);
      if (active) g_tabs->SetActiveTab(active);

      // Best-effort UI sync to IE frame.
      if (g_iecom) {
        TabEntry* a = g_tabs->active();
        if (a) {
          if (!a->title.empty()) g_iecom->SetFrameTitle(a->title);
          if (!a->url.empty()) g_iecom->SetAddressBarText(a->url);
        }
      }
    });

    sync.Start(200);
  }

  CefRefPtr<SelfTest> test;
  if (selftest && !overlay) {
    LogLine("SELFTEST enabled");
    test = new SelfTest(&window, handler.get());
    test->Start();
  }

  CefRunMessageLoop();
  LogLine("MESSAGE_LOOP exited");
  KillTimer(window.hwnd(), 0x4954);
  if (g_tabs) g_tabs->CloseAll();
  g_tabs = nullptr;
  g_sync = nullptr;
  g_ie_frame = nullptr;
  g_iecom = nullptr;
  g_handler = nullptr;
  iecom.Detach();
  sync.Stop();
  CefShutdown();
  LogLine("SHUTDOWN complete");
  int result = selftest ? SelfTest::exit_code() : 0;
  CloseLog();
  return result;
}
