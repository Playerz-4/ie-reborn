#pragma once
#include <string>
#include <cstdint>
#include <functional>
#include "VegaConfig.h"
#include "VegaLifecycle.h"

namespace reborn::vega {

struct LaunchResult {
    bool started = false;
    unsigned long process_id = 0;
    void* process_handle = nullptr; // HANDLE, owned by caller on success
    std::wstring error;
};

struct ProcessExit {
    bool exited = false;
    bool crashed = false;
    uint32_t exit_code = 0;
};

// Manages one renderer process. Source-only: does NOT launch unverified binaries.
// Real launch requires a verified Vega binary path and sandbox_enabled==true.
class VegaProcess {
public:
    explicit VegaProcess(VegaConfig config);
    ~VegaProcess();

    // Returns started=false with error when binary is missing/unverified or sandbox disabled.
    LaunchResult launch(const RendererIdentity& id, const std::wstring& initial_url);
    ProcessExit poll_exit(void* process_handle);
    bool request_graceful_shutdown(const std::wstring& pipe_name); // TODO via bridge
    void terminate(void* process_handle); // last resort; still records as forced termination
    static std::wstring build_pipe_name(const VegaConfig& cfg, const std::wstring& tab_id);
    static std::wstring build_profile_dir(const VegaConfig& cfg, const std::wstring& tab_id);

private:
    VegaConfig config_;
};

} // namespace reborn::vega
