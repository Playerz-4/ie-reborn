#pragma once

#include <memory>
#include <string>

#include "cef/CefLifecycleManager.h"

namespace phase73e {

// Real CEF lifecycle wrapper. Owns CEF init/shutdown state.
// Does NOT create browser windows or navigate.
class CefRuntime {
 public:
  CefRuntime();
  ~CefRuntime();

  CefRuntime(const CefRuntime&) = delete;
  CefRuntime& operator=(const CefRuntime&) = delete;

  LifecycleState state() const { return sm_.state(); }
  const std::string& last_error() const { return sm_.last_error(); }
  const LifecycleConfig& config() const { return config_; }

  // Configure must be called before Initialize. Validates config and stores it.
  bool Configure(const LifecycleConfig& config, std::string* error);

  // Early subprocess dispatch. MUST be called before any other application
  // logic in process entry (CEF bootstrap contract). Safe to call before
  // Configure(). Returns cef_exit_code>=0 when caller must exit immediately.
  static LifecycleResult EarlyExecuteSubprocessIfNeeded(void* sandbox_info);

  // Emit a minimal raw-Win32 diagnostic line (stderr plus inherited
  // IERBORN_PHASE75C_DIAG_PATH when set). Safe in sandboxed child processes.
  static void EmitEarlySubprocessDiag(const char* tag, int exit_code);

  // Instance wrapper (records state). Prefer EarlyExecuteSubprocessIfNeeded()
  // at process entry; this remains for compatibility.
  LifecycleResult ExecuteSubprocessIfNeeded(void* sandbox_info);

  // Initializes CEF browser process. Requires Configure() and successful
  // ExecuteSubprocessIfNeeded() returning "not a subprocess".
  // No browser is created.
  LifecycleResult Initialize(void* sandbox_info);

  // Shuts down CEF. Only valid after successful Initialize().
  LifecycleResult Shutdown();

 private:
  LifecycleStateMachine sm_;
  LifecycleConfig config_;
  bool configured_ = false;
  bool subprocess_checked_ = false;
  bool is_subprocess_ = false;
  bool initialized_ = false;
};

}  // namespace phase73e
