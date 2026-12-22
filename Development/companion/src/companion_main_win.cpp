#include "companion_handler.h"
#include "companion_ie_sync.h"
#include "companion_ie_com.h"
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

  CefRefPtr<CompanionHandler> handler = new CompanionHandler(&window);
  CefBrowserSettings browser_settings;
  CefWindowInfo window_info;
  RECT bounds = {0, 0, 1024, 720};
  if (!overlay) {
    bounds = {0, 40 + 28, 1024, 720};
  }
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

  IESyncController sync;
  IEComController iecom;
  if (overlay) {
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
    // Best-effort COM hook: cancel Trident navigations and route to Chromium.
    if (iecom.AttachToFrame(ie_frame)) {
      iecom.SetNavigateCallback([&handler](const std::wstring& navUrl) {
        if (!handler || !handler->browser()) return;
        CefRefPtr<CefFrame> frame = handler->browser()->GetMainFrame();
        if (frame) frame->LoadURL(navUrl);
      });
    }
    g_iecom = &iecom;
    g_handler = handler.get();
    SetTimer(window.hwnd(), 0x4954 /*IT*/, 500, &SyncUiTimerProc);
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
