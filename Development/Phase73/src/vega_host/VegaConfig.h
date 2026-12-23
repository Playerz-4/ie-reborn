#pragma once
#include <string>
#include <cstdint>

namespace reborn::vega {

struct VegaConfig {
    // Path to a VERIFIED Vega/Chromium content_shell binary. Empty = not configured.
    std::wstring vega_binary_path;
    // Per-user profile root: %LOCALAPPDATA%\IE-Reborn\Profiles
    std::wstring profile_root;
    // Per-session named pipe base. Actual pipe: \\.\pipe\reborn-<user>-<session>-<tab>
    std::wstring pipe_prefix;
    std::wstring session_id;
    std::wstring user_sid; // used for ACL/identity validation (not enforced here; source-only)
    uint32_t startup_timeout_ms = 10000;
    uint32_t shutdown_timeout_ms = 5000;
    bool sandbox_enabled = true; // MUST remain true. --no-sandbox is forbidden.
};

inline bool is_config_launchable(const VegaConfig& cfg) {
    return !cfg.vega_binary_path.empty() && !cfg.profile_root.empty() && cfg.sandbox_enabled;
}

} // namespace reborn::vega
