#include "VegaHost.h"
#include <windows.h>

namespace reborn::vega {

VegaHost::VegaHost(std::wstring vega_path) : vega_path_(std::move(vega_path)) {}
VegaHost::~VegaHost() { shutdown_all(); }

bool VegaHost::start_renderer(const std::wstring& tab_id) {
    if (tab_id.empty() || vega_path_.empty()) return false;
    if (renderers_.count(tab_id)) return true;
    // TODO: CreateProcessW for Vega/content_shell with per-user profile dir under %LOCALAPPDATA%\IE-Reborn\Profiles
    // TODO: pass named pipe name, tab id, sandbox on. No --no-sandbox.
    RendererInstance inst;
    inst.tab_id = tab_id;
    inst.renderer_id = L"renderer-" + tab_id;
    inst.process_id = 0;
    inst.process_handle = nullptr;
    renderers_[tab_id] = inst;
    return false; // not actually launched (source-only)
}

bool VegaHost::navigate(const std::wstring& tab_id, const std::wstring& url) {
    if (!renderers_.count(tab_id) || url.empty()) return false;
    // TODO: send NAVIGATE over Bridge
    return false;
}
bool VegaHost::back(const std::wstring& tab_id) { return renderers_.count(tab_id) != 0; }
bool VegaHost::forward(const std::wstring& tab_id) { return renderers_.count(tab_id) != 0; }
bool VegaHost::refresh(const std::wstring& tab_id) { return renderers_.count(tab_id) != 0; }
bool VegaHost::stop(const std::wstring& tab_id) { return renderers_.count(tab_id) != 0; }

void VegaHost::shutdown_renderer(const std::wstring& tab_id) {
    auto it = renderers_.find(tab_id);
    if (it == renderers_.end()) return;
    // TODO: graceful shutdown message, then terminate handle if needed.
    if (it->second.process_handle) {
        CloseHandle(static_cast<HANDLE>(it->second.process_handle));
    }
    renderers_.erase(it);
}
void VegaHost::shutdown_all() {
    std::vector<std::wstring> ids;
    for (auto& kv : renderers_) ids.push_back(kv.first);
    for (auto& id : ids) shutdown_renderer(id);
}

} // namespace reborn::vega
