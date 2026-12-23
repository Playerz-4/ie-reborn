#include "vega_host/VegaHost.h"
#include "vega_host/VegaLifecycle.h"
#include <cassert>
#include <iostream>

int main() {
    using namespace reborn::vega;
    // lifecycle transitions
    assert(can_transition(RendererState::Stopped, RendererState::Starting));
    assert(can_transition(RendererState::Starting, RendererState::Running));
    assert(can_transition(RendererState::Running, RendererState::Navigating));
    assert(can_transition(RendererState::Navigating, RendererState::Running));
    assert(can_transition(RendererState::Running, RendererState::Crashed));
    assert(can_transition(RendererState::Crashed, RendererState::Starting));
    assert(!can_transition(RendererState::Stopped, RendererState::Running));
    assert(!can_transition(RendererState::NotConfigured, RendererState::Starting));

    VegaConfig cfg;
    cfg.sandbox_enabled = true;
    cfg.profile_root = L"C:\\Users\\user\\AppData\\Local\\IE-Reborn\\Profiles";
    cfg.session_id = L"s1";
    VegaHost host(cfg);

    // no verified binary configured => start must fail safely
    bool started = host.start_renderer(L"tab1");
    assert(!started);
    assert(host.state(L"tab1") == RendererState::NotConfigured);

    // navigation must be rejected for unknown/unrunning renderer
    HostNavigationRequest req{L"tab1", L"https://example.com", L"ticket1"};
    assert(!host.navigate(req));

    // config without sandbox is forbidden
    VegaConfig bad = cfg;
    bad.sandbox_enabled = false;
    assert(!host.configure(bad));

    std::cout << "phase73_host_tests_ok\n";
    return 0;
}
