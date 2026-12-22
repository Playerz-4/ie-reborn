#include "ierb_host.h"
#include "ierb_app.h"
#include "ierb_cefengine.h"
#include "ierb_config.h"
#include "ierb_dialogs.h"
#include "ierb_frame.h"
#include "include/base/cef_logging.h"
#include "include/cef_sandbox_win.h"
#include "include/cef_version_info.h"
#include "include/wrapper/cef_library_loader.h"
#include <cstdlib>
#include <cwchar>
#include <shellapi.h>
#include <string>

extern CefRefPtr<IERebornClient> g_client;

namespace {

std::wstring ArgValue(LPCWSTR cmdLine, const wchar_t* name) {
    if (!cmdLine) return L"";
    std::wstring line(cmdLine);
    std::wstring prefix = std::wstring(L"--") + name + L"=";
    size_t pos = line.find(prefix);
    if (pos == std::wstring::npos) return L"";
    pos += prefix.size();
    size_t end = line.find(L" --", pos);
    std::wstring value = line.substr(pos, end == std::wstring::npos ? std::wstring::npos : end - pos);
    // The value may be quoted, either on its own ("--name=value") or because
    // the whole argument was quoted ("--name=value with spaces").
    if (value.size() >= 2 && value.front() == L'"' && value.back() == L'"') {
        value = value.substr(1, value.size() - 2);
    } else if (!value.empty() && value.back() == L'"') {
        value.pop_back();
    }
    return value;
}

// True when the command line contains the given switch, with or without a
// value.  "--poc" does not match "--poc-timeout".
bool HasSwitch(LPCWSTR cmdLine, const wchar_t* name) {
    if (!cmdLine) return false;
    const std::wstring line(cmdLine);
    const std::wstring prefix = std::wstring(L"--") + name;
    size_t pos = line.find(prefix);
    while (pos != std::wstring::npos) {
        const size_t after = pos + prefix.size();
        if (after >= line.size() || line[after] == L' ' || line[after] == L'\t' ||
            line[after] == L'=' || line[after] == L'"') {
            return true;
        }
        pos = line.find(prefix, pos + 1);
    }
    return false;
}

HWND HwndFromHex(const std::wstring& value) {
    if (value.empty()) return NULL;
    return reinterpret_cast<HWND>(wcstoull(value.c_str(), NULL, 16));
}

std::wstring FirstUrlArg(LPCWSTR cmdLine) {
    if (!cmdLine) return L"";
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(cmdLine, &argc);
    if (!argv) return L"";
    std::wstring result;
    for (int i = 1; i < argc; ++i) {
        std::wstring a(argv[i]);
        if (!a.empty() && a.front() != L'-' && a.front() != L'/') {
            result = a;
            break;
        }
    }
    LocalFree(argv);
    return result;
}

std::wstring SanitizeProfileName(const std::wstring& value) {
    std::wstring name;
    for (wchar_t ch : value) {
        if ((ch >= L'a' && ch <= L'z') || (ch >= L'A' && ch <= L'Z') ||
            (ch >= L'0' && ch <= L'9') || ch == L'_' || ch == L'-') {
            name += ch;
        }
    }
    return name.empty() ? L"Default" : name;
}

// The number of seconds after which the browser closes itself.  It is used by
// the proof of concept so that an automated run terminates on its own.
int g_autoCloseSeconds = 0;

void ConfigureSettings(CefSettings& settings) {
    std::wstring dir = ierb::GetModuleDir(GetModuleHandleW(NULL));
    std::wstring root = ierb::config::Root();
    std::wstring profiles = root + L"\\Profiles";
    std::wstring profileName = SanitizeProfileName(ierb::config::ReadValue(L"profile", L"Default"));
    std::wstring profile = profiles + L"\\" + profileName;
    CreateDirectoryW(profile.c_str(), NULL);

    settings.no_sandbox = 0; // Sandbox is initialized by bootstrap.exe.
    settings.multi_threaded_message_loop = 0;
    settings.windowless_rendering_enabled = 0;
    settings.command_line_args_disabled = 0;
    CefString(&settings.root_cache_path) = profiles;
    CefString(&settings.cache_path) = profile;
    settings.persist_session_cookies = 1;
    CefString(&settings.resources_dir_path) = dir;
    CefString(&settings.locales_dir_path) = dir + L"\\locales";
    CefString(&settings.log_file) = root + L"\\cef.log";
    // The proof of concept mode logs verbosely, because a build agent is
    // exactly the place where the engine has to be diagnosed.
    settings.log_severity = ierb::app::Application::Instance().ProofOfConceptMode()
                                ? LOGSEVERITY_INFO
                                : LOGSEVERITY_WARNING;
}

} // namespace

extern "C" CEF_BOOTSTRAP_EXPORT int RunWinMain(HINSTANCE hInstance,
                                               LPWSTR lpCmdLine,
                                               int nCmdShow,
                                               void* sandbox_info,
                                               cef_version_info_t* version_info) {
    CefMainArgs args(hInstance);
    CefRefPtr<IERebornApp> app = new IERebornApp();

    // CEF 156 delay-loads libcef.dll. The bootstrap passes version information
    // when installer resolution is active; fall back to our compile-time
    // version otherwise without overwriting bootstrap-owned fields.
    cef::logging::ScopedEarlySupport scoped_logging({});
    cef_version_info_t compiledVersionInfo = {};
    cef_version_info_t* loaderVersionInfo = version_info;
    if (!loaderVersionInfo || loaderVersionInfo->size == 0) {
        CEF_POPULATE_VERSION_INFO(&compiledVersionInfo);
        loaderVersionInfo = &compiledVersionInfo;
    }
    CefScopedLibraryLoader library_loader;
    if (!library_loader.LoadInSubProcessAssert(loaderVersionInfo)) {
        std::wstring dir = ierb::GetModuleDir(GetModuleHandleW(NULL));
        std::wstring libcef = dir + L"\\libcef.dll";
        if (!library_loader.LoadInMainAssert(libcef.c_str(), nullptr, true, loaderVersionInfo)) {
            return 1;
        }
    }

    // The application layer is set up before Chromium is initialised, because
    // the browser process command line - which carries the extension
    // directories the engine has to load - is prepared while the command
    // line is processed.
    ierb::app::Application& application = ierb::app::Application::Instance();
    static ierb::engine::IContentEngine* contentEngine = ierb::browser::CreateCefEngine();
    application.SetEngine(contentEngine);
    application.SetHstsStore(ierb::config::LoadHsts());
    // The installed extensions, including their enabled state, are read
    // from the file that the add-on manager writes.
    application.LoadExtensionRecords(ierb::config::ExtensionRecords());

    // The observable session file.  It lets a test (or a person) verify from
    // outside the process what the browser really did.
    const std::wstring sessionFile = ArgValue(lpCmdLine, L"session-file");
    if (!sessionFile.empty()) application.SetSessionPath(sessionFile);

    // An importable theme.
    const std::wstring themeFile = ArgValue(lpCmdLine, L"theme");
    if (!themeFile.empty()) {
        std::wstring themeError;
        if (!application.ImportTheme(themeFile, &themeError)) {
            OutputDebugStringW((L"IE Reborn: the theme could not be imported: " +
                                themeError).c_str());
        }
    }

    // The engine trace.  It records every engine event, so that the
    // behaviour of the content engine can be read from outside the process.
    const std::wstring traceFile = ArgValue(lpCmdLine, L"trace-file");
    if (!traceFile.empty()) SetEngineTracePath(traceFile);

    // The file the automation commands are read from.
    const std::wstring commandFile = ArgValue(lpCmdLine, L"command-file");
    if (!commandFile.empty()) ierb::frame::SetCommandFile(commandFile);

    // The automation channel lets another process drive the browser.  It is
    // opened by --automation, by the proof of concept mode and by the
    // command file, because naming the command file is already an explicit
    // request to be driven.
    const bool automationRequested = HasSwitch(lpCmdLine, L"automation") ||
                                      !commandFile.empty();
    if (automationRequested) ierb::frame::EnableAutomation(true);

    // The proof of concept mode turns the Blink/V8 probe on, opens the
    // automation channel and lets the browser close itself after a while.
    const std::wstring timeoutText = ArgValue(lpCmdLine, L"poc-timeout");
    if (!timeoutText.empty()) {
        g_autoCloseSeconds = static_cast<int>(std::wcstol(timeoutText.c_str(), nullptr, 10));
    }
    if (HasSwitch(lpCmdLine, L"poc") || g_autoCloseSeconds > 0) {
        ierb::browser::SetEngineProbeEnabled(true);
        ierb::frame::EnableAutomation(true);
        application.SetProofOfConceptMode(true);
    }
    TraceEngine(std::wstring(L"start poc=") +
                (application.ProofOfConceptMode() ? L"1" : L"0") +
                L" timeout=" + std::to_wstring(g_autoCloseSeconds) +
                L" cmd=" + std::wstring(GetCommandLineW()));

    int exitCode = CefExecuteProcess(args, app, sandbox_info);
    if (exitCode >= 0) return exitCode;

    // Never fall back to --no-sandbox. A missing bootstrap sandbox object is a
    // hard failure so an unsafe browser process cannot be started accidentally.
    if (!sandbox_info) return 2;

    ierb::config::EnsureDirectories();
    ierb::dialogs::SetDownloadController([](unsigned int id, const wchar_t* action) -> bool {
        if (!g_client) return false;
        g_client->ControlDownload(id, std::wstring(action));
        return true;
    });

    CefSettings settings;
    ConfigureSettings(settings);
    if (!CefInitialize(args, settings, app, sandbox_info)) {
        return CefGetExitCode();
    }

    HWND container = HwndFromHex(ArgValue(lpCmdLine, L"container"));
    std::wstring url = ArgValue(lpCmdLine, L"url");
    if (url.empty()) url = FirstUrlArg(lpCmdLine);
    if (url.empty()) url = L"about:blank";

    g_client = new IERebornClient(container);
    if (container) {
        // BHO overlay mode: render inside the real IE window's container HWND.
        g_client->CreateBrowser(container, url);
        HWND msgWindow = CreateHostMessageWindow(container);
        if (msgWindow) {
            wchar_t hex[32] = {0};
            swprintf_s(hex, L"%p", (void*)msgWindow);
            ierb::SendText(container, ierb::IERB_HOST_READY, hex);
        }
    } else {
        if (!ierb::frame::CreateFrame(nCmdShow, url, g_autoCloseSeconds)) return 3;
    }

    CefRunMessageLoop();
    g_client->Close();
    g_client = nullptr;
    CefShutdown();
    return 0;
}
