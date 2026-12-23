#include "VegaProcess.h"
#include <windows.h>
#include <sstream>

namespace reborn::vega {

VegaProcess::VegaProcess(VegaConfig config) : config_(std::move(config)) {}
VegaProcess::~VegaProcess() = default;

std::wstring VegaProcess::build_pipe_name(const VegaConfig& cfg, const std::wstring& tab_id) {
    std::wstring base = cfg.pipe_prefix.empty() ? L"reborn" : cfg.pipe_prefix;
    std::wstring sid = cfg.session_id.empty() ? L"nosession" : cfg.session_id;
    return L"\\\\.\\pipe\\" + base + L"-" + sid + L"-" + tab_id;
}

std::wstring VegaProcess::build_profile_dir(const VegaConfig& cfg, const std::wstring& tab_id) {
    std::wstring root = cfg.profile_root.empty() ? L"" : cfg.profile_root;
    if (!root.empty() && root.back() != L'\\') root += L'\\';
    return root + L"profile-" + tab_id;
}

LaunchResult VegaProcess::launch(const RendererIdentity& id, const std::wstring& initial_url) {
    LaunchResult r;
    if (!config_.sandbox_enabled) {
        r.error = L"sandbox disabled (forbidden)";
        return r;
    }
    if (config_.vega_binary_path.empty()) {
        r.error = L"vega binary not configured (verified binary required)";
        return r;
    }
    // Safety: do not launch unverified binaries in this phase.
    // Existence/provenance/signature verification must be performed by caller before enabling launch.
    // This implementation intentionally refuses to start until an explicit verified-launch path is wired.
    (void)id; (void)initial_url;
    r.error = L"launch blocked: verified Vega binary/provenance not established (source-only phase)";
    return r;

    /* Planned (disabled until provenance + verification complete):
    std::wstring cmd = L"\"" + config_.vega_binary_path + L"\""
        L" --reborn-pipe=" + id.pipe_name +
        L" --user-data-dir=\"" + id.profile_dir + L"\""
        L" --reborn-tab=" + id.tab_id;
    // NO --no-sandbox. Sandbox stays enabled.
    STARTUPINFOW si{}; si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(config_.vega_binary_path.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
        r.error = L"CreateProcessW failed";
        return r;
    }
    CloseHandle(pi.hThread);
    r.started = true; r.process_id = pi.dwProcessId; r.process_handle = pi.hProcess;
    return r;
    */
}

ProcessExit VegaProcess::poll_exit(void* process_handle) {
    ProcessExit e;
    if (!process_handle) { e.exited = true; e.crashed = true; e.exit_code = 0xFFFFFFFF; return e; }
    DWORD code = STILL_ACTIVE;
    if (!GetExitCodeProcess(static_cast<HANDLE>(process_handle), &code)) {
        e.exited = true; e.crashed = true; e.exit_code = 0xFFFFFFFF; return e;
    }
    if (code == STILL_ACTIVE) return e;
    e.exited = true; e.exit_code = code; e.crashed = (code != 0);
    return e;
}

bool VegaProcess::request_graceful_shutdown(const std::wstring& /*pipe_name*/) {
    // TODO: send SHUTDOWN over authenticated named pipe and wait for exit.
    return false;
}

void VegaProcess::terminate(void* process_handle) {
    if (!process_handle) return;
    TerminateProcess(static_cast<HANDLE>(process_handle), 1);
}

} // namespace reborn::vega
