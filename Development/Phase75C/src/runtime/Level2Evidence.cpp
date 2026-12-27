#include "runtime/Level2Evidence.h"

#include <windows.h>

#include <algorithm>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <sstream>
#include <vector>

namespace phase75c {
namespace level2_evidence {
namespace {

std::mutex g_mu;
std::vector<Level2Correlation> g_correlations;
std::mutex g_emit_mu;
constexpr size_t kMaxCorrelations = 4096;

std::string NowIsoUtc() {
  using namespace std::chrono;
  const auto now = system_clock::now();
  auto t = system_clock::to_time_t(now);
  std::tm utc{};
  gmtime_s(&utc, &t);
  const auto ms = duration_cast<milliseconds>(now.time_since_epoch()) % 1000;
  char buf[32] = {};
  std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%S", &utc);
  std::ostringstream os;
  os << buf << '.' << std::setfill('0') << std::setw(3) << ms.count() << 'Z';
  return os.str();
}

std::string SanitizeUrl(const std::string& url) {
  std::string s = url;
  const auto scheme = s.find("://");
  if (scheme != std::string::npos) {
    const auto at = s.find('@', scheme + 3);
    const auto slash = s.find('/', scheme + 3);
    const auto q = s.find('?', scheme + 3);
    size_t bound = std::string::npos;
    if (slash != std::string::npos) bound = slash;
    if (q != std::string::npos && (bound == std::string::npos || q < bound)) bound = q;
    if (at != std::string::npos && (bound == std::string::npos || at < bound)) {
      s = s.substr(0, scheme + 3) + s.substr(at + 1);
    }
  }
  if (s.size() > 2048) s = s.substr(0, 2048) + "...<truncated>";
  return s;
}

void EmitLine(const std::string& line) {
  std::lock_guard<std::mutex> lock(g_emit_mu);
  std::cout << "[LEVEL2_EVIDENCE] " << line << std::endl;
}

std::string CommonFields(const Level2Correlation& c) {
  std::ostringstream os;
  os << "host_pid=" << GetCurrentProcessId()
     << " session_id=" << c.session_id
     << " client_corr_ticket=" << c.client_correlation_ticket
     << " router_ticket=" << c.router_ticket
     << " external_browser_id=" << c.external_browser_id
     << " manager_instance_id=" << c.manager_instance_id
     << " cef_browser_id=" << c.cef_browser_id;
  return os.str();
}

}  // namespace

void InstallCallbackObserver() {
  phase73e::SetCefCallbackDiagnosticLogger([](const phase73e::CefCallbackDiagnostic& d) {
    EmitCefCallback(d);
  });
}

void RegisterNavigation(const Level2Correlation& correlation) {
  std::lock_guard<std::mutex> lock(g_mu);
  for (auto& existing : g_correlations) {
    if (existing.router_ticket == correlation.router_ticket && correlation.router_ticket != 0) {
      if (correlation.cef_browser_id > 0) existing.cef_browser_id = correlation.cef_browser_id;
      if (correlation.manager_instance_id > 0) existing.manager_instance_id = correlation.manager_instance_id;
      if (!correlation.url.empty()) existing.url = correlation.url;
      return;
    }
  }
  if (g_correlations.size() >= kMaxCorrelations) g_correlations.erase(g_correlations.begin());
  g_correlations.push_back(correlation);
}

void UpdateBrowserMapping(int manager_instance_id, uint32_t external_browser_id,
                          uint64_t session_id, int cef_browser_id) {
  std::lock_guard<std::mutex> lock(g_mu);
  for (auto& c : g_correlations) {
    if (c.manager_instance_id == manager_instance_id &&
        (c.external_browser_id == external_browser_id || c.session_id == session_id)) {
      if (cef_browser_id > 0) c.cef_browser_id = cef_browser_id;
      if (external_browser_id != 0) c.external_browser_id = external_browser_id;
      if (session_id != 0) c.session_id = session_id;
    }
  }
}

bool ResolveForCallback(int manager_instance_id, int cef_browser_id,
                        const std::string& url, Level2Correlation* out) {
  if (!out) return false;
  std::lock_guard<std::mutex> lock(g_mu);
  const Level2Correlation* best = nullptr;
  for (const auto& c : g_correlations) {
    if (manager_instance_id > 0 && c.manager_instance_id != manager_instance_id) continue;
    if (cef_browser_id > 0 && c.cef_browser_id > 0 && c.cef_browser_id != cef_browser_id) continue;
    if (!url.empty() && !c.url.empty() && c.url == url) { best = &c; break; }
    if (!best) best = &c;
  }
  if (!best) return false;
  *out = *best;
  return true;
}

void EmitHostEvent(const char* event, const Level2Correlation& correlation,
                   const std::string& detail) {
  std::ostringstream os;
  os << "ts=" << NowIsoUtc() << " phase=host event=" << (event ? event : "unknown")
     << ' ' << CommonFields(correlation)
     << " url=" << SanitizeUrl(correlation.url);
  if (!detail.empty()) os << " detail=" << detail;
  EmitLine(os.str());
}

void EmitCefCallback(const phase73e::CefCallbackDiagnostic& diagnostic) {
  Level2Correlation c;
  const bool resolved = ResolveForCallback(diagnostic.manager_instance_id,
                                           diagnostic.cef_browser_id,
                                           diagnostic.url, &c);
  std::ostringstream os;
  os << "ts=" << NowIsoUtc() << " phase=cef_callback event=" << diagnostic.event
     << " manager_instance_id=" << diagnostic.manager_instance_id
     << " cef_browser_id=" << diagnostic.cef_browser_id
     << " frame_id=" << SanitizeUrl(diagnostic.frame_id)
     << " correlation=" << (resolved ? "RESOLVED" : "UNRESOLVED")
     << ' ' << CommonFields(c)
     << " url=" << SanitizeUrl(diagnostic.url.empty() ? c.url : diagnostic.url);
  if (diagnostic.has_http_status) os << " http_status=" << diagnostic.http_status;
  if (diagnostic.has_error_code) {
    os << " error_code=" << diagnostic.error_code
       << " error_text=" << SanitizeUrl(diagnostic.error_text);
  }
  if (diagnostic.has_loading_state) os << " is_loading=" << (diagnostic.is_loading ? 1 : 0);
  if (!diagnostic.title.empty()) os << " title=" << SanitizeUrl(diagnostic.title);
  EmitLine(os.str());
}

void Reset() {
  std::lock_guard<std::mutex> lock(g_mu);
  g_correlations.clear();
}

}  // namespace level2_evidence
}  // namespace phase75c
