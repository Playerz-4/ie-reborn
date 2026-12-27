#pragma once

#include <cstdint>
#include <functional>
#include <string>

namespace phase73e {

// Diagnostic-only observation of real CEF client callbacks. Does not alter
// navigation behavior or router state; used by the Phase75C host to attach
// authenticated session/router-ticket correlation to real CEF callbacks.
struct CefCallbackDiagnostic {
  std::string event;
  int manager_instance_id = 0;
  int cef_browser_id = -1;
  int64_t frame_id = -1;
  std::string url;
  bool has_http_status = false;
  int http_status = 0;
  bool has_error_code = false;
  int error_code = 0;
  bool has_loading_state = false;
  bool is_loading = false;
  std::string error_text;
  std::string title;
};

using CefCallbackDiagnosticLogger = std::function<void(const CefCallbackDiagnostic&)>;

void SetCefCallbackDiagnosticLogger(CefCallbackDiagnosticLogger logger);
void EmitCefCallbackDiagnostic(const CefCallbackDiagnostic& diagnostic);

}  // namespace phase73e
