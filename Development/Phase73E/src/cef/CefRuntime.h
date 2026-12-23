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

  // Executes CEF subprocess path if this process is a CEF subprocess.
  // Returns result.ok==true and cef_exit_code>=0 when the caller should exit
  // immediately with that code (subprocess). Returns ok==false on error.
  // When not a subprocess, returns ok==true and cef_exit_code==-1.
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
