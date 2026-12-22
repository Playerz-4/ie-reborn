#ifndef IERB_COMPANION_SELFTEST_H_
#define IERB_COMPANION_SELFTEST_H_

#include "companion_handler.h"
#include "companion_window.h"
#include "include/cef_task.h"

#include <string>

namespace companion {

// Automated lifecycle / rendering / sandbox diagnostic runner.
// Activated with --selftest. Uses only CEF APIs on TID_UI.
class SelfTest : public CefTask {
 public:
  SelfTest(CompanionWindow* window, CompanionHandler* handler);

  void Start();
  void Execute() override;

  static int exit_code();

 private:
  enum class Phase {
    kStart,
    kWaitAboutBlank,
    kEvalAboutBlank,
    kWaitExample,
    kEvalExample,
    kWaitBing,
    kEvalBing,
    kWaitWikipedia,
    kEvalWikipedia,
    kWaitBack,
    kEvalBack,
    kWaitForward,
    kEvalForward,
    kWaitReload,
    kEvalReload,
    kStopActiveLoad,
    kStopCancel,
    kStopDone,
    kFinish
  };

  void Schedule(int delay_ms);
  void Fail(const std::string& reason);
  void BeginNavigate(const std::wstring& url, Phase wait_phase);
  void HandleWait(Phase eval_phase, const std::string& host_hint);
  void BeginEval(Phase next_phase, bool require_images);
  void HandleEval(Phase next_phase);
  void Finish(bool passed);

  class ProbeVisitor : public CefStringVisitor {
   public:
    explicit ProbeVisitor(SelfTest* owner) : owner_(owner) {}
    void Visit(const CefString& string) override;

   private:
    SelfTest* owner_;
    IMPLEMENT_REFCOUNTING(ProbeVisitor);
  };

  CompanionWindow* window_;
  CompanionHandler* handler_;
  Phase phase_ = Phase::kStart;
  bool navigate_issued_ = false;
  int target_load_count_ = 0;
  int64_t deadline_ms_ = 0;
  bool probe_pending_ = false;
  bool probe_has_images_ = false;
  std::string probe_result_;
  int checks_passed_ = 0;
  int checks_failed_ = 0;
  int fail_code_ = 0;

  IMPLEMENT_REFCOUNTING(SelfTest);
  DISALLOW_COPY_AND_ASSIGN(SelfTest);
};

}  // namespace companion

#endif  // IERB_COMPANION_SELFTEST_H_
