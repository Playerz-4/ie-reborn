#pragma once
#include <string>
#include <unordered_map>
#include <memory>
#include <functional>

namespace reborn::vega {

struct RendererEvents {
    std::function<void(const std::wstring& tab, const std::wstring& url)> on_url;
    std::function<void(const std::wstring& tab, const std::wstring& title)> on_title;
    std::function<void(const std::wstring& tab)> on_load_start;
    std::function<void(const std::wstring& tab)> on_load_finish;
    std::function<void(const std::wstring& tab, const std::wstring& err)> on_load_fail;
};

struct RendererInstance {
    std::wstring tab_id;
    std::wstring renderer_id;
    unsigned long process_id = 0;
    void* process_handle = nullptr; // HANDLE
};

// Source-only Vega host foundation. No binaries downloaded/launched.
class VegaHost {
public:
    explicit VegaHost(std::wstring vega_path);
    ~VegaHost();

    bool start_renderer(const std::wstring& tab_id);
    bool navigate(const std::wstring& tab_id, const std::wstring& url);
    bool back(const std::wstring& tab_id);
    bool forward(const std::wstring& tab_id);
    bool refresh(const std::wstring& tab_id);
    bool stop(const std::wstring& tab_id);
    void shutdown_renderer(const std::wstring& tab_id);
    void shutdown_all();

    void set_events(RendererEvents ev) { events_ = std::move(ev); }

private:
    std::wstring vega_path_;
    std::unordered_map<std::wstring, RendererInstance> renderers_;
    RendererEvents events_;
};

} // namespace reborn::vega
