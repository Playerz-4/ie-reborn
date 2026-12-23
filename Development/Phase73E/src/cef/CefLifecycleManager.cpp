#include "cef/CefLifecycleManager.h"

#include <windows.h>

#include <sstream>

namespace phase73e {

const char* LifecycleStateName(LifecycleState state) {
  switch (state) {
    case LifecycleState::kUninitialized:
      return "UNINITIALIZED";
    case LifecycleState::kConfiguring:
      return "CONFIGURING";
    case LifecycleState::kInitializing:
      return "INITIALIZING";
    case LifecycleState::kInitialized:
      return "INITIALIZED";
    case LifecycleState::kShuttingDown:
      return "SHUTTING_DOWN";
    case LifecycleState::kShutdown:
      return "SHUTDOWN";
    case LifecycleState::kError:
      return "ERROR";
  }
  return "UNKNOWN";
}

std::wstring DefaultPhase73EDataRoot() {
  wchar_t buf[MAX_PATH] = {};
  DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", buf, MAX_PATH);
  if (n > 0 && n < MAX_PATH && buf[0] != L'\0') {
    return std::wstring(buf) + L"\\IE-Reborn\\Phase73E";
  }
  // Fallback: temp (still per-user). Caller may treat as invalid if needed.
  wchar_t tmp[MAX_PATH] = {};
  DWORD tn = GetTempPathW(MAX_PATH, tmp);
  if (tn > 0 && tn < MAX_PATH) {
    return std::wstring(tmp) + L"IE-Reborn\\Phase73E";
  }
  return L".\\IE-Reborn-Phase73E";
}

LifecycleConfig MakeDefaultLifecycleConfig(const std::wstring& module_dir) {
  LifecycleConfig cfg;
  const std::wstring root = DefaultPhase73EDataRoot();
  cfg.cache_path = root + L"\\cache";
  cfg.root_cache_path = root;
  cfg.log_file = root + L"\\phase73e_cef.log";
  cfg.locales_dir_path = module_dir + L"\\locales";
  cfg.resources_dir_path = module_dir;
  cfg.subprocess_path.clear();  // current exe by default
  cfg.enable_logging = true;
  cfg.sandbox_enabled = true;
  return cfg;
}

std::string ValidateLifecycleConfig(const LifecycleConfig& config) {
  if (!config.sandbox_enabled) {
    return "sandbox must remain enabled (no --no-sandbox)";
  }
  if (config.root_cache_path.empty()) {
    return "root_cache_path is required";
  }
  if (config.cache_path.empty()) {
    return "cache_path is required";
  }
  // cache_path must be equal to or a child of root_cache_path (CEF requirement).
  if (config.cache_path != config.root_cache_path) {
    if (config.cache_path.size() < config.root_cache_path.size()) {
      return "cache_path must be equal to or a child of root_cache_path";
    }
    if (config.cache_path.rfind(config.root_cache_path, 0) != 0) {
      return "cache_path must be equal to or a child of root_cache_path";
    }
    const wchar_t sep = config.cache_path[config.root_cache_path.size()];
    if (sep != L'\\' && sep != L'/') {
      return "cache_path must be equal to or a child of root_cache_path";
    }
  }
  return {};
}

bool LifecycleStateMachine::CanConfigure() const {
  return state_ == LifecycleState::kUninitialized;
}

bool LifecycleStateMachine::CanInitialize() const {
  return state_ == LifecycleState::kConfiguring;
}

bool LifecycleStateMachine::CanShutdown() const {
  return state_ == LifecycleState::kInitialized;
}

bool LifecycleStateMachine::Transition(LifecycleState next, std::string* error) {
  auto fail = [&](const std::string& msg) -> bool {
    if (error) *error = msg;
    last_error_ = msg;
    return false;
  };

  switch (state_) {
    case LifecycleState::kUninitialized:
      if (next == LifecycleState::kConfiguring || next == LifecycleState::kError) break;
      return fail(std::string("invalid transition: ") + LifecycleStateName(state_) + " -> " + LifecycleStateName(next));
    case LifecycleState::kConfiguring:
      if (next == LifecycleState::kInitializing || next == LifecycleState::kError) break;
      return fail(std::string("invalid transition: ") + LifecycleStateName(state_) + " -> " + LifecycleStateName(next));
    case LifecycleState::kInitializing:
      if (next == LifecycleState::kInitialized || next == LifecycleState::kError) break;
      return fail(std::string("invalid transition: ") + LifecycleStateName(state_) + " -> " + LifecycleStateName(next));
    case LifecycleState::kInitialized:
      if (next == LifecycleState::kShuttingDown || next == LifecycleState::kError) break;
      return fail(std::string("invalid transition: ") + LifecycleStateName(state_) + " -> " + LifecycleStateName(next));
    case LifecycleState::kShuttingDown:
      if (next == LifecycleState::kShutdown || next == LifecycleState::kError) break;
      return fail(std::string("invalid transition: ") + LifecycleStateName(state_) + " -> " + LifecycleStateName(next));
    case LifecycleState::kShutdown:
      // Terminal. Reinitialization after shutdown is NOT supported by this manager.
      return fail(std::string("invalid transition: ") + LifecycleStateName(state_) + " -> " + LifecycleStateName(next) +
                  " (reinitialization after shutdown not supported)");
    case LifecycleState::kError:
      return fail(std::string("invalid transition: ") + LifecycleStateName(state_) + " -> " + LifecycleStateName(next));
  }

  state_ = next;
  if (next != LifecycleState::kError) {
    last_error_.clear();
  }
  return true;
}

bool LifecycleStateMachine::BeginConfigure(std::string* error) {
  if (state_ == LifecycleState::kInitialized) {
    return Transition(LifecycleState::kError, error); // will fail with invalid transition; mark duplicate
  }
  if (state_ == LifecycleState::kShutdown) {
    const std::string msg = "invalid transition: SHUTDOWN -> CONFIGURING (reinitialization after shutdown not supported)";
    if (error) *error = msg;
    last_error_ = msg;
    return false;
  }
  if (state_ != LifecycleState::kUninitialized) {
    std::string msg = "invalid transition: " + std::string(LifecycleStateName(state_)) + " -> CONFIGURING";
    if (state_ == LifecycleState::kConfiguring || state_ == LifecycleState::kInitializing) {
      msg = "duplicate initialization rejected: already " + std::string(LifecycleStateName(state_));
    }
    if (error) *error = msg;
    last_error_ = msg;
    return false;
  }
  return Transition(LifecycleState::kConfiguring, error);
}

bool LifecycleStateMachine::BeginInitialize(std::string* error) {
  if (state_ != LifecycleState::kConfiguring) {
    std::string msg = "invalid transition: " + std::string(LifecycleStateName(state_)) + " -> INITIALIZING";
    if (state_ == LifecycleState::kInitialized) msg = "duplicate initialization rejected: already INITIALIZED";
    if (state_ == LifecycleState::kInitializing) msg = "duplicate initialization rejected: already INITIALIZING";
    if (state_ == LifecycleState::kUninitialized) msg = "invalid transition: UNINITIALIZED -> INITIALIZING (configure first)";
    if (state_ == LifecycleState::kShutdown) msg = "reinitialization after shutdown not supported";
    if (error) *error = msg;
    last_error_ = msg;
    return false;
  }
  return Transition(LifecycleState::kInitializing, error);
}

bool LifecycleStateMachine::MarkInitialized(std::string* error) {
  if (state_ != LifecycleState::kInitializing) {
    std::string msg = "invalid transition: " + std::string(LifecycleStateName(state_)) + " -> INITIALIZED";
    if (error) *error = msg;
    last_error_ = msg;
    return false;
  }
  return Transition(LifecycleState::kInitialized, error);
}

bool LifecycleStateMachine::BeginShutdown(std::string* error) {
  if (state_ != LifecycleState::kInitialized) {
    std::string msg = "invalid transition: " + std::string(LifecycleStateName(state_)) + " -> SHUTTING_DOWN";
    if (state_ == LifecycleState::kUninitialized || state_ == LifecycleState::kConfiguring ||
        state_ == LifecycleState::kInitializing) {
      msg = "shutdown before initialization rejected (state=" + std::string(LifecycleStateName(state_)) + ")";
    }
    if (state_ == LifecycleState::kShutdown) msg = "shutdown already completed";
    if (state_ == LifecycleState::kShuttingDown) msg = "shutdown already in progress";
    if (error) *error = msg;
    last_error_ = msg;
    return false;
  }
  return Transition(LifecycleState::kShuttingDown, error);
}

bool LifecycleStateMachine::MarkShutdown(std::string* error) {
  if (state_ != LifecycleState::kShuttingDown) {
    std::string msg = "invalid transition: " + std::string(LifecycleStateName(state_)) + " -> SHUTDOWN";
    if (error) *error = msg;
    last_error_ = msg;
    return false;
  }
  return Transition(LifecycleState::kShutdown, error);
}

bool LifecycleStateMachine::Fail(const std::string& reason, std::string* error) {
  // Allow entering ERROR from any non-terminal state.
  if (state_ == LifecycleState::kShutdown) {
    std::string msg = "cannot enter ERROR after SHUTDOWN: " + reason;
    if (error) *error = msg;
    last_error_ = msg;
    return false;
  }
  if (state_ == LifecycleState::kError) {
    last_error_ = reason;
    if (error) *error = reason;
    return true;
  }
  state_ = LifecycleState::kError;
  last_error_ = reason;
  if (error) *error = reason;
  return true;
}

}  // namespace phase73e
