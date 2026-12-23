#pragma once
#include <string>

namespace reborn::vega {

enum class RendererState {
    NotConfigured,
    Stopped,
    Starting,
    Running,
    Navigating,
    Crashed,
    ShuttingDown
};

inline const wchar_t* to_wstring(RendererState s) {
    switch (s) {
        case RendererState::NotConfigured: return L"NotConfigured";
        case RendererState::Stopped: return L"Stopped";
        case RendererState::Starting: return L"Starting";
        case RendererState::Running: return L"Running";
        case RendererState::Navigating: return L"Navigating";
        case RendererState::Crashed: return L"Crashed";
        case RendererState::ShuttingDown: return L"ShuttingDown";
    }
    return L"Unknown";
}

struct RendererIdentity {
    std::wstring tab_id;
    std::wstring renderer_id;
    std::wstring pipe_name;
    std::wstring profile_dir;
    unsigned long process_id = 0;
};

// Explicit state machine. Invalid transitions are rejected.
inline bool can_transition(RendererState from, RendererState to) {
    switch (from) {
        case RendererState::NotConfigured:
            return to == RendererState::NotConfigured;
        case RendererState::Stopped:
            return to == RendererState::Starting || to == RendererState::Stopped;
        case RendererState::Starting:
            return to == RendererState::Running || to == RendererState::Crashed || to == RendererState::Stopped || to == RendererState::ShuttingDown;
        case RendererState::Running:
            return to == RendererState::Navigating || to == RendererState::ShuttingDown || to == RendererState::Crashed || to == RendererState::Stopped;
        case RendererState::Navigating:
            return to == RendererState::Running || to == RendererState::Crashed || to == RendererState::ShuttingDown || to == RendererState::Stopped;
        case RendererState::Crashed:
            return to == RendererState::Starting || to == RendererState::Stopped || to == RendererState::ShuttingDown;
        case RendererState::ShuttingDown:
            return to == RendererState::Stopped || to == RendererState::Crashed;
    }
    return false;
}

} // namespace reborn::vega
