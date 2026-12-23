#pragma once
#include <string>
#include <unordered_map>
#include <functional>
#include <vector>
#include "VegaConfig.h"
#include "VegaLifecycle.h"
#include "VegaProcess.h"

namespace reborn::vega {

struct RendererEvents {
    std::function<void(const std::wstring& tab, const std::wstring& url)> on_url;
    std::function<void(const std::wstring& tab, const std::wstring& title)> on_title;
    std::function<void(const std::wstring& tab)> on_load_start;
    std::function<void(const std::wstring& tab)> on_load_finish;
    std::function<void(const std::wstring& tab, const std::wstring& err)> on_load_fail;
    std::function<void(const std::wstring& tab, uint32_t exit_code)> on_crash;
};

struct RendererRecord {
    RendererIdentity identity;
    RendererState state = RendererState::Stopped;
    void* process_handle = nullptr; // HANDLE
    uint32_t last_exit_code = 0;
};

struct HostNavigationRequest {
    std::wstring tab_id;
    std::wstring url;
    std::wstring ticket_id; // must be issued/validated by TicketStore before send
};

// Source-only Vega host foundation. No unverified binaries launched.
// Keeps Chromium sandbox enabled by config contract.
class VegaHost {
public:
    explicit VegaHost(VegaConfig config);
    ~VegaHost();

    bool configure(VegaConfig config);
    const VegaConfig& config() const { return config_; }

    // Lifecycle
    bool start_renderer(const std::wstring& tab_id, const std::wstring& initial_url = L"about:blank");
    bool navigate(const HostNavigationRequest& req);
    bool back(const std::wstring& tab_id);
    bool forward(const std::wstring& tab_id);
    bool refresh(const std::wstring& tab_id);
    bool stop(const std::wstring& tab_id);
    void shutdown_renderer(const std::wstring& tab_id);
    void shutdown_all();
    void poll(); // checks process exits -> marks crashed/stopped

    RendererState state(const std::wstring& tab_id) const;
    const RendererRecord* record(const std::wstring& tab_id) const;
    std::vector<std::wstring> tabs() const;

    void set_events(RendererEvents ev) { events_ = std::move(ev); }

private:
    bool set_state(const std::wstring& tab_id, RendererState next);
    bool ensure_renderer_known(const std::wstring& tab_id);

    VegaConfig config_;
    VegaProcess process_;
    std::unordered_map<std::wstring, RendererRecord> renderers_;
    RendererEvents events_;
};

} // namespace reborn::vega
