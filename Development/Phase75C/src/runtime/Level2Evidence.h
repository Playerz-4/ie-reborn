#pragma once

#include <cstdint>
#include <string>

#include "browser/CefBrowserDiagnostics.h"

namespace phase75c {
namespace level2_evidence {

// Diagnostic-only correlation metadata. Router state remains the single source
// of truth for ticket ownership and lifecycle; this struct only carries IDs
// through asynchronous browser creation and CEF callbacks for evidence.
struct Level2Correlation {
  uint64_t session_id = 0;
  uint64_t client_correlation_ticket = 0;
  uint64_t router_ticket = 0;
  uint32_t external_browser_id = 0;
  int manager_instance_id = 0;
  int cef_browser_id = -1;
  std::string url;
  uint64_t created_tick_ms = 0;
};

// Installs the Phase73E CEF callback observer (idempotent).
void InstallCallbackObserver();

void RegisterNavigation(const Level2Correlation& correlation);
void UpdateBrowserMapping(int manager_instance_id, uint32_t external_browser_id,
                          uint64_t session_id, int cef_browser_id);
bool ResolveForCallback(int manager_instance_id, int cef_browser_id,
                        const std::string& url, Level2Correlation* out);

void EmitHostEvent(const char* event, const Level2Correlation& correlation,
                   const std::string& detail = {});
void EmitCefCallback(const phase73e::CefCallbackDiagnostic& diagnostic);
void Reset();

}  // namespace level2_evidence
}  // namespace phase75c
