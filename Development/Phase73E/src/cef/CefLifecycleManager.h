#pragma once

#include <string>

namespace phase73e {

enum class LifecycleState {
  kUninitialized,
  kConfiguring,
  kInitializing,
  kInitialized,
  kShuttingDown,
  kShutdown,
  kError,
};

const char* LifecycleStateName(LifecycleState state);

struct LifecycleConfig {
  std::wstring subprocess_path;     // empty => current exe (default)
  std::wstring cache_path;          // required for init
  std::wstring root_cache_path;    // required for init
  std::wstring log_file;            // optional
  std::wstring locales_dir_path;    // optional (defaults to CEF layout)
  std::wstring resources_dir_path;  // optional
  bool enable_logging = true;
  bool sandbox_enabled = true;  // MUST remain true
};

struct LifecycleResult {
  bool ok = false;
  std::string message;
  int cef_exit_code = 0;  // set when CefExecuteProcess indicates subprocess exit
};

std::wstring DefaultPhase73EDataRoot();
LifecycleConfig MakeDefaultLifecycleConfig(const std::wstring& module_dir);
std::string ValidateLifecycleConfig(const LifecycleConfig& config);

// State machine only (no CEF calls). Used by unit tests and by the runtime manager.
class LifecycleStateMachine {
 public:
  LifecycleState state() const { return state_; }
  const std::string& last_error() const { return last_error_; }

  // Returns false and sets error on invalid transition.
  bool BeginConfigure(std::string* error);
  bool BeginInitialize(std::string* error);
  bool MarkInitialized(std::string* error);
  bool BeginShutdown(std::string* error);
  bool MarkShutdown(std::string* error);
  bool Fail(const std::string& reason, std::string* error);

  // Allowed: Uninitialized/Shutdown -> Configuring? No. Only Uninitialized may configure.
  bool CanConfigure() const;
  bool CanInitialize() const;
  bool CanShutdown() const;

 private:
  bool Transition(LifecycleState next, std::string* error);

  LifecycleState state_ = LifecycleState::kUninitialized;
  std::string last_error_;
};

}  // namespace phase73e
