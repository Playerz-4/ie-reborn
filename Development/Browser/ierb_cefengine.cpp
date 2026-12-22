#include "ierb_cefengine.h"

#include "ierb_host.h"
#include "ierb_text.h"

#include <windows.h>

#include <string>

namespace ierb::browser {
namespace {

bool g_probe_enabled = false;

// The Chromium version the browser was built against.  The CEF distribution
// is pinned, so the build time version is the version that runs.  The build
// passes it in as IERB_CHROMIUM_VERSION so that this adapter does not have
// to include a Chromium header at all.
std::wstring ChromiumVersion() {
#ifdef IERB_CHROMIUM_VERSION
    return ierb::text::Utf8ToWide(IERB_CHROMIUM_VERSION);
#else
    return L"unknown";
#endif
}

// The Chromium content engine as seen by the application layer.
class CefEngine : public engine::IContentEngine {
public:
    engine::TabHandle CreateTab(uintptr_t view, const std::wstring& url) override {
        if (!view) return nullptr;
        return HostCreateBrowser(reinterpret_cast<HWND>(view), url.c_str());
    }

    void DestroyTab(engine::TabHandle tab) override {
        if (tab) HostCloseBrowser(tab);
    }

    engine::NavigateResult Navigate(engine::TabHandle tab, const std::wstring& url) override {
        if (!tab || url.empty()) return engine::NavigateResult::NotAvailable;
        HostNavigate(tab, url.c_str());
        return engine::NavigateResult::Accepted;
    }

    engine::NavigateResult GoBack(engine::TabHandle tab) override {
        if (!tab) return engine::NavigateResult::NotAvailable;
        HostGoBack(tab);
        return engine::NavigateResult::Accepted;
    }

    engine::NavigateResult GoForward(engine::TabHandle tab) override {
        if (!tab) return engine::NavigateResult::NotAvailable;
        HostGoForward(tab);
        return engine::NavigateResult::Accepted;
    }

    engine::NavigateResult Stop(engine::TabHandle tab) override {
        if (!tab) return engine::NavigateResult::NotAvailable;
        HostStop(tab);
        return engine::NavigateResult::Accepted;
    }

    engine::NavigateResult Reload(engine::TabHandle tab) override {
        if (!tab) return engine::NavigateResult::NotAvailable;
        HostReload(tab);
        return engine::NavigateResult::Accepted;
    }

    engine::NavigateResult SetZoom(engine::TabHandle tab, int level) override {
        if (!tab) return engine::NavigateResult::NotAvailable;
        if (level <= 0) level = 100;
        HostSetZoom(tab, static_cast<double>(level) / 100.0);
        return engine::NavigateResult::Accepted;
    }

    engine::NavigateResult ShowDevTools(engine::TabHandle tab, uintptr_t parent) override {
        if (!tab) return engine::NavigateResult::NotAvailable;
        HostShowDevTools(tab, reinterpret_cast<HWND>(parent));
        return engine::NavigateResult::Accepted;
    }

    engine::NavigateResult Focus(engine::TabHandle tab) override {
        if (!tab) return engine::NavigateResult::NotAvailable;
        HostFocus(tab);
        return engine::NavigateResult::Accepted;
    }

    engine::NavigateResult Resize(engine::TabHandle tab, int width, int height) override {
        if (!tab) return engine::NavigateResult::NotAvailable;
        HostResize(tab, width, height);
        return engine::NavigateResult::Accepted;
    }

    engine::NavigateResult Execute(engine::TabHandle tab, const std::wstring& command) override {
        if (!tab) return engine::NavigateResult::NotAvailable;
        HostCommand(tab, command.c_str());
        return engine::NavigateResult::Accepted;
    }

    std::wstring Version() const override {
        return L"Chromium " + ChromiumVersion();
    }

    std::wstring EngineName() const override {
        return L"Chromium (Blink/V8)";
    }
};

} // namespace

engine::IContentEngine* CreateCefEngine() {
    return new CefEngine();
}

void SetEngineProbeEnabled(bool enabled) {
    g_probe_enabled = enabled;
}

bool EngineProbeEnabled() {
    return g_probe_enabled;
}

} // namespace ierb::browser
