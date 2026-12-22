#include "companion_selftest.h"
#include "companion_log.h"

#include "include/cef_frame.h"
#include "include/wrapper/cef_helpers.h"

#include <chrono>
#include <cstdlib>
#include <sstream>

namespace companion {

namespace {

int g_exit_code = 0;

const char kProbeScript[] = R"JS(
(function() {
  var imgs = document.images ? document.images.length : 0;
  var loaded = 0;
  for (var i = 0; i < imgs; ++i) {
    var e = document.images[i];
    if (e.complete && e.naturalWidth > 0) loaded++;
  }
  var text = document.body ? document.body.innerText.length : -1;
  return 'math=' + (6 * 7)
      + ' ready=' + document.readyState
      + ' title=' + document.title
      + ' bodyLen=' + text
      + ' images=' + imgs
      + ' imagesLoaded=' + loaded
      + ' url=' + location.href;
})()
)JS";

int64_t NowMs() {
  return static_cast<int64_t>(GetTickCount64());
}

bool Contains(const std::string& haystack, const char* needle) {
  return haystack.find(needle) != std::string::npos;
}

std::string ToUtf8(const std::wstring& value) {
  if (value.empty()) return std::string();
  int size = WideCharToMultiByte(CP_UTF8, 0, value.c_str(), -1, nullptr, 0, nullptr, nullptr);
  if (size <= 0) return std::string();
  std::string result(static_cast<size_t>(size - 1), '\0');
  WideCharToMultiByte(CP_UTF8, 0, value.c_str(), -1, &result[0], size, nullptr, nullptr);
  return result;
}

void LogPhase(const char* name) {
  LogLine(std::string("SELFTEST phase=") + name);
}

}  // namespace

void SelfTest::ProbeVisitor::Visit(const CefString& string) {
  owner_->probe_result_ = string.ToString();
  owner_->probe_pending_ = false;
  LogLine("PROBE " + owner_->probe_result_);
}

SelfTest::SelfTest(CompanionWindow* window, CompanionHandler* handler)
    : window_(window), handler_(handler) {}

int SelfTest::exit_code() { return g_exit_code; }

void SelfTest::Start() {
  Schedule(200);
}

void SelfTest::Schedule(int delay_ms) {
  CefPostDelayedTask(TID_UI, this, delay_ms);
}

void SelfTest::Fail(const std::string& reason) {
  LogLine("SELFTEST FAIL " + reason);
  ++checks_failed_;
  if (fail_code_ == 0) fail_code_ = 2;
  Finish(false);
}

void SelfTest::Execute() {
  if (!handler_ || !window_ || !handler_->browser()) {
    Fail("browser not available");
    return;
  }
  if (NowMs() > deadline_ms_ && deadline_ms_ != 0) {
    std::ostringstream out;
    out << "timeout in phase " << static_cast<int>(phase_);
    Fail(out.str());
    return;
  }

  switch (phase_) {
    case Phase::kStart:
      LogPhase("start");
      BeginNavigate(L"about:blank", Phase::kWaitAboutBlank);
      break;

    case Phase::kWaitAboutBlank:
      HandleWait(Phase::kEvalAboutBlank, "about:blank");
      break;
    case Phase::kEvalAboutBlank:
      HandleEval(Phase::kWaitExample);
      break;

    case Phase::kWaitExample:
      HandleWait(Phase::kEvalExample, "example.com");
      break;
    case Phase::kEvalExample:
      HandleEval(Phase::kWaitBing);
      break;

    case Phase::kWaitBing:
      HandleWait(Phase::kEvalBing, "bing.com");
      break;
    case Phase::kEvalBing:
      HandleEval(Phase::kWaitWikipedia);
      break;

    case Phase::kWaitWikipedia:
      HandleWait(Phase::kEvalWikipedia, "wikipedia.org");
      break;
    case Phase::kEvalWikipedia:
      HandleEval(Phase::kWaitBack);
      break;

    case Phase::kWaitBack:
      HandleWait(Phase::kEvalBack, "bing.com");
      break;
    case Phase::kEvalBack:
      HandleEval(Phase::kWaitForward);
      break;

    case Phase::kWaitForward:
      HandleWait(Phase::kEvalForward, "wikipedia.org");
      break;
    case Phase::kEvalForward:
      HandleEval(Phase::kWaitReload);
      break;

    case Phase::kWaitReload:
      HandleWait(Phase::kEvalReload, "wikipedia.org");
      break;
    case Phase::kEvalReload:
      HandleEval(Phase::kStopActiveLoad);
      break;

    case Phase::kStopActiveLoad:
      LogPhase("stop");
      LogLineW(L"STOP_TARGET url=" + handler_->last_url());
      target_load_count_ = handler_->load_end_count();
      navigate_issued_ = true;
      window_->Navigate(L"https://www.wikipedia.org");
      phase_ = Phase::kStopCancel;
      Schedule(80);
      break;

    case Phase::kStopCancel:
      LogLine("UI Stop invoked during active navigation");
      window_->StopLoad();
      phase_ = Phase::kStopDone;
      Schedule(600);
      break;

    case Phase::kStopDone:
      LogLine("STOP_DONE loadEnds=" + std::to_string(handler_->load_end_count()) +
              " hadLoadError=" + (handler_->had_error() ? "1" : "0") +
              " lastUrl=" + ToUtf8(handler_->last_url()));
      phase_ = Phase::kFinish;
      Schedule(100);
      break;

    case Phase::kFinish:
      Finish(checks_failed_ == 0);
      break;
  }
}

void SelfTest::BeginNavigate(const std::wstring& url, Phase wait_phase) {
  target_load_count_ = handler_->load_end_count();
  navigate_issued_ = true;
  deadline_ms_ = NowMs() + 30000;
  LogLineW(L"NAVIGATE " + url);
  window_->Navigate(url);
  phase_ = wait_phase;
  Schedule(150);
}

void SelfTest::HandleWait(Phase eval_phase, const std::string& host_hint) {
  if (!navigate_issued_) {
    LogLine("SELFTEST FAIL navigation not issued");
    Fail("navigation not issued");
    return;
  }
  bool loaded = handler_->load_end_count() > target_load_count_ && !handler_->is_loading();
  std::string url_utf8;
  if (handler_->browser() && handler_->browser()->GetMainFrame()) {
    url_utf8 = handler_->browser()->GetMainFrame()->GetURL().ToString();
  }
  if (loaded && Contains(url_utf8, host_hint.c_str())) {
    LogLine("WAIT_OK url=" + url_utf8);
    phase_ = eval_phase;
    Schedule(100);
    return;
  }
  if (loaded) {
    LogLine("WAIT_MISMATCH expected=" + host_hint + " actual=" + url_utf8);
  }
  Schedule(150);
}

void SelfTest::BeginEval(Phase next_phase, bool require_images) {
  CefRefPtr<CefFrame> frame = handler_->browser()->GetMainFrame();
  if (!frame) {
    Fail("no main frame for JS evaluation");
    return;
  }
  probe_result_.clear();
  probe_has_images_ = require_images;
  probe_pending_ = true;
  frame->ExecuteJavaScript(CefString(kProbeScript), CefString(), 0);
  phase_ = next_phase;
  Schedule(200);
}

void SelfTest::HandleEval(Phase next_phase) {
  if (probe_pending_) {
    Schedule(150);
    return;
  }
  if (!Contains(probe_result_, "math=42") || !Contains(probe_result_, "ready=complete")) {
    Fail("JavaScript execution or DOM readiness check failed: " + probe_result_);
    return;
  }
  if (probe_has_images_) {
    size_t pos = probe_result_.find("imagesLoaded=");
    int loaded = 0;
    if (pos != std::string::npos) {
      loaded = std::atoi(probe_result_.c_str() + pos + 13);
    }
    if (loaded <= 0) {
      Fail("no decoded images detected: " + probe_result_);
      return;
    }
  }
  ++checks_passed_;
  LogLine("EVAL_OK");
  phase_ = next_phase;
  Schedule(150);
}

void SelfTest::Finish(bool passed) {
  std::ostringstream summary;
  summary << "SELFTEST_RESULT=" << (passed ? "PASS" : "FAIL")
          << " checksPassed=" << checks_passed_
          << " checksFailed=" << checks_failed_
          << " loadEnds=" << handler_->load_end_count()
          << " hadLoadError=" << (handler_->had_error() ? 1 : 0);
  LogLine(summary.str());
  g_exit_code = passed ? 0 : (fail_code_ ? fail_code_ : 1);
  window_->Close();
}

}  // namespace companion
