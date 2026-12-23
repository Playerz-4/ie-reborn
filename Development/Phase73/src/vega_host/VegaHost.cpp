#include "VegaHost.h"
#include "VegaLifecycle.h"
#include <windows.h>

namespace reborn::vega {

VegaHost::VegaHost(VegaConfig config) : config_(std::move(config)), process_(config_) {}
VegaHost::~VegaHost() { shutdown_all(); }

bool VegaHost::configure(VegaConfig config) {
    if (!config.sandbox_enabled) return false; // forbidden
    config_ = std::move(config);
    process_ = VegaProcess(config_);
    return true;
}

bool VegaHost::ensure_renderer_known(const std::wstring& tab_id) {
    if (tab_id.empty()) return false;
    if (renderers_.count(tab_id)) return true;
    RendererRecord r;
    r.identity.tab_id = tab_id;
    r.identity.renderer_id = L"renderer-" + tab_id;
    r.identity.pipe_name = VegaProcess::build_pipe_name(config_, tab_id);
    r.identity.profile_dir = VegaProcess::build_profile_dir(config_, tab_id);
    r.state = config_.vega_binary_path.empty() ? RendererState::NotConfigured : RendererState::Stopped;
    renderers_[tab_id] = std::move(r);
    return true;
}

bool VegaHost::set_state(const std::wstring& tab_id, RendererState next) {
    auto it = renderers_.find(tab_id);
    if (it == renderers_.end()) return false;
    if (!can_transition(it->second.state, next)) return false;
    it->second.state = next;
    return true;
}

bool VegaHost::start_renderer(const std::wstring& tab_id, const std::wstring& initial_url) {
    if (!ensure_renderer_known(tab_id)) return false;
    auto it = renderers_.find(tab_id);
    if (it->second.state == RendererState::Running || it->second.state == RendererState::Navigating) return true;
    if (it->second.state == RendererState::NotConfigured) return false; // no verified binary/config
    if (!set_state(tab_id, RendererState::Starting)) return false;

    LaunchResult lr = process_.launch(it->second.identity, initial_url);
    if (!lr.started) {
        set_state(tab_id, RendererState::Stopped); // blocked/failed to start
        return false;
    }
    it->second.identity.process_id = lr.process_id;
    it->second.process_handle = lr.process_handle;
    return set_state(tab_id, RendererState::Running);
}

bool VegaHost::navigate(const HostNavigationRequest& req) {
    if (req.tab_id.empty() || req.url.empty() || req.ticket_id.empty()) return false;
    auto it = renderers_.find(req.tab_id);
    if (it == renderers_.end()) return false;
    if (it->second.state != RendererState::Running && it->second.state != RendererState::Navigating) return false;
    if (!set_state(req.tab_id, RendererState::Navigating)) return false;
    // TODO: send validated NAVIGATE(ticket_id,url) over authenticated pipe.
    // On ack/failure, transition handled by bridge callbacks.
    return true; // request accepted at host layer (source-only)
}

bool VegaHost::back(const std::wstring& tab_id) {
    auto it = renderers_.find(tab_id); return it != renderers_.end() && (it->second.state == RendererState::Running || it->second.state == RendererState::Navigating);
}
bool VegaHost::forward(const std::wstring& tab_id) { return back(tab_id); }
bool VegaHost::refresh(const std::wstring& tab_id) { return back(tab_id); }
bool VegaHost::stop(const std::wstring& tab_id) { return back(tab_id); }

void VegaHost::shutdown_renderer(const std::wstring& tab_id) {
    auto it = renderers_.find(tab_id);
    if (it == renderers_.end()) return;
    set_state(tab_id, RendererState::ShuttingDown);
    process_.request_graceful_shutdown(it->second.identity.pipe_name);
    // Source-only: no real process handle in blocked mode. If handle exists, terminate as last resort.
    if (it->second.process_handle) {
        process_.terminate(it->second.process_handle);
        CloseHandle(static_cast<HANDLE>(it->second.process_handle));
        it->second.process_handle = nullptr;
    }
    it->second.identity.process_id = 0;
    set_state(tab_id, RendererState::Stopped);
}

void VegaHost::shutdown_all() {
    std::vector<std::wstring> ids;
    ids.reserve(renderers_.size());
    for (auto& kv : renderers_) ids.push_back(kv.first);
    for (auto& id : ids) shutdown_renderer(id);
}

void VegaHost::poll() {
    for (auto& kv : renderers_) {
        auto& r = kv.second;
        if (!r.process_handle) continue;
        auto ex = process_.poll_exit(r.process_handle);
        if (!ex.exited) continue;
        r.last_exit_code = ex.exit_code;
        CloseHandle(static_cast<HANDLE>(r.process_handle));
        r.process_handle = nullptr;
        r.identity.process_id = 0;
        if (ex.crashed) {
            set_state(kv.first, RendererState::Crashed);
            if (events_.on_crash) events_.on_crash(kv.first, ex.exit_code);
        } else {
            set_state(kv.first, RendererState::Stopped);
        }
    }
}

RendererState VegaHost::state(const std::wstring& tab_id) const {
    auto it = renderers_.find(tab_id);
    return it == renderers_.end() ? RendererState::Stopped : it->second.state;
}

const RendererRecord* VegaHost::record(const std::wstring& tab_id) const {
    auto it = renderers_.find(tab_id);
    return it == renderers_.end() ? nullptr : &it->second;
}

std::vector<std::wstring> VegaHost::tabs() const {
    std::vector<std::wstring> out;
    for (auto& kv : renderers_) out.push_back(kv.first);
    return out;
}

} // namespace reborn::vega
