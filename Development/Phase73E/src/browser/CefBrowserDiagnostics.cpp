#include "browser/CefBrowserDiagnostics.h"

#include <mutex>
#include <utility>

namespace phase73e {
namespace {
std::mutex g_logger_mu;
CefCallbackDiagnosticLogger g_logger;
}  // namespace

void SetCefCallbackDiagnosticLogger(CefCallbackDiagnosticLogger logger) {
  std::lock_guard<std::mutex> lock(g_logger_mu);
  g_logger = std::move(logger);
}

void EmitCefCallbackDiagnostic(const CefCallbackDiagnostic& diagnostic) {
  CefCallbackDiagnosticLogger copy;
  {
    std::lock_guard<std::mutex> lock(g_logger_mu);
    copy = g_logger;
  }
  if (copy) copy(diagnostic);
}

}  // namespace phase73e
