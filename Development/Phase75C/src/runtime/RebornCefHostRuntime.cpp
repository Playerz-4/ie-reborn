#include "runtime/RebornCefHostRuntime.h"
#include <iostream>
#include <utility>
#include <sstream>
#include <cstdio>
#include <cstring>
#include "include/cef_app.h"
#include "include/cef_task.h"
#include "ipc/IpcIdentity.h"
#include "ipc/IpcProtocol.h"
#include "router/NavigationIpcContract.h"
#include "runtime/Level2Evidence.h"
#include "runtime/EmbeddedWindowBinding.h"

namespace phase75c {
using namespace phase75;
using namespace phase75::ipc;

namespace {
class OnceClosureTask : public CefTask {
 public:
  explicit OnceClosureTask(std::function<void()> fn) : fn_(std::move(fn)) {}
  void Execute() override {
    if (fn_) {
      auto fn = std::move(fn_);
      fn();
    }
  }
 private:
  std::function<void()> fn_;
  IMPLEMENT_REFCOUNTING(OnceClosureTask);
  DISALLOW_COPY_AND_ASSIGN(OnceClosureTask);
};
std::string BrowserStatesForDiag(const phase73e::CefBrowserManager& manager) {
  std::string out;
  for (int id : manager.InstanceIds()) {
    auto inst = manager.GetInstance(id);
    auto snap = inst ? inst->Snapshot() : phase73e::BrowserInstanceSnapshot{};
    out += "[" + std::to_string(id) + ":" + phase73e::BrowserInstanceStateName(snap.state) + "]";
  }
  return out.empty() ? "<none>" : out;
}
void EmitLevel2BrowserMapping(uint32_t external_browser_id, uint64_t session_id,
                              int manager_instance_id, bool created_new) {
  level2_evidence::Level2Correlation c;
  c.session_id = session_id;
  c.external_browser_id = external_browser_id;
  c.manager_instance_id = manager_instance_id;
  c.cef_browser_id = -1;
  c.created_tick_ms = GetTickCount64();
  level2_evidence::UpdateBrowserMapping(manager_instance_id, external_browser_id, session_id, -1);
  level2_evidence::EmitHostEvent("BROWSER_MAPPING", c,
                                 std::string("created_new=") + (created_new ? "1" : "0"));
}
} // namespace

RebornCefHostRuntime::RebornCefHostRuntime()
    : router_(std::make_shared<NavigationRouter>(
          [](uint32_t, const std::string&, std::string*) { return true; },
          [] { return GetTickCount64(); })),
      nav_(std::make_unique<phase73e::BrowserNavigationController>(&manager_)),
      bridge_(std::make_unique<RebornNavigationBridge>(router_, nav_.get(), &manager_)) {}

RebornCefHostRuntime::~RebornCefHostRuntime() { (void)Shutdown(); }

RuntimeStatus RebornCefHostRuntime::Configure(const RuntimeConfig& cfg) {
  config_ = cfg;
  if (ui_thread_id_ == 0) ui_thread_id_ = GetCurrentThreadId();
  level2_evidence::InstallCallbackObserver();
  auto lc = phase73e::MakeDefaultLifecycleConfig(cfg.exe_dir);
  if (!cfg.cache_root_override.empty()) {
    lc.root_cache_path = cfg.cache_root_override;
    lc.cache_path = cfg.cache_root_override + L"\\cache";
    lc.log_file = cfg.cache_root_override + L"\\phase73e_cef.log";
  }
  std::string err;
  if (!cef_runtime_.Configure(lc, &err)) return {false, "CEF configure failed: " + err};
  return {true, "configured"};
}

phase73e::LifecycleResult RebornCefHostRuntime::ExecuteSubprocessIfNeeded(void* sandbox_info) {
  return cef_runtime_.ExecuteSubprocessIfNeeded(sandbox_info);
}

RuntimeStatus RebornCefHostRuntime::Initialize(void* sandbox_info) {
  if (ui_thread_id_ == 0) ui_thread_id_ = GetCurrentThreadId();
  auto r = cef_runtime_.Initialize(sandbox_info);
  if (!r.ok) return {false, r.message};
  manager_.SetCefInitialized(true);
  initialized_ = true;
  return {true, r.message};
}

RuntimeStatus RebornCefHostRuntime::StartIpc() {
  if (ui_thread_id_ == 0) ui_thread_id_ = GetCurrentThreadId();
  if (!config_.enable_ipc) return {true, "ipc disabled"};
  if (config_.pipe_name.empty() || config_.session_key.size() != kSessionKeySize) {
    return {false, "invalid ipc config"};
  }
  IpcSecurityPolicy policy;
  policy.reject_duplicate_pid = false; // allow controlled local test client in same user session
  server_ = std::make_unique<IpcServer>(config_.pipe_name, config_.session_key, policy);
  if (!server_->Start(this)) return {false, "ipc server start failed"};
  // Publish per-user DPAPI bootstrap for BHO-side discovery (no registry writes).
  bootstrap_path_ = phase75::ipc::DefaultBootstrapPath();
  phase75::ipc::IpcBootstrapData bd;
  bd.pipe_name = server_->PipeName();
  bd.protected_key = server_->ProtectedKeyForTest();
  std::string berr;
  if (!bootstrap_path_.empty() && !phase75::ipc::WriteBootstrapFile(bootstrap_path_, bd, &berr)) {
    server_->Stop();
    server_.reset();
    return {false, "ipc bootstrap publish failed: " + berr};
  }
  return {true, "ipc listening"};
}

RuntimeStatus RebornCefHostRuntime::CreateInitialBrowser(HWND parent, const RECT& bounds) {
  if (ui_thread_id_ == 0) ui_thread_id_ = GetCurrentThreadId();
  // Must run on UI thread (CEF windowed browser creation requirement).
  RuntimeStatus result{false, "not run"};
  std::string dispatch_err;
  auto work = [&]() {
    phase73e::BrowserCreateRequest req;
    req.url = config_.initial_url.empty() ? "about:blank" : config_.initial_url;
    req.parent_hwnd = parent;
    req.bounds = bounds;
    auto r = manager_.CreateBrowser(req);
    if (!r.ok) { result = {false, r.message}; return; }
    initial_browser_id_ = r.instance_id;
    initial_parent_ = parent;
    initial_bounds_ = bounds;
    result = {true, r.message};
  };
  if (IsUiThread()) { work(); }
  else if (!RunOnUiThreadSync(work, config_.ui_dispatch_timeout_ms, &dispatch_err)) {
    return {false, "UI dispatch failed: " + dispatch_err};
  }
  return result;
}

void RebornCefHostRuntime::RunMessageLoopFor(uint32_t ms) {
  if (ui_thread_id_ == 0) ui_thread_id_ = GetCurrentThreadId();
  const uint64_t end = GetTickCount64() + ms;
  while (GetTickCount64() < end) {
    CefDoMessageLoopWork();
    DrainPendingNavigationsOnUiThread();
    MSG msg;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
    Sleep(10);
  }
  // One last drain after pumping.
  CefDoMessageLoopWork();
  DrainPendingNavigationsOnUiThread();
}

void RebornCefHostRuntime::PumpUiThreadWork() {
  if (ui_thread_id_ == 0) ui_thread_id_ = GetCurrentThreadId();
  if (!IsUiThread()) return;
  DrainPendingNavigationsOnUiThread();
  ResizeEmbeddedBrowsersOnUiThread();
}

void RebornCefHostRuntime::ResizeEmbeddedBrowsersOnUiThread() {
  if (!IsUiThread()) return;
  struct Pair { int cef_id; HWND parent; };
  std::vector<Pair> pairs;
  {
    std::lock_guard<std::mutex> l(mu_);
    for (const auto& kv : external_browser_bindings_) {
      auto mit = external_to_cef_browser_.find(kv.first);
      if (mit == external_to_cef_browser_.end()) continue;
      if (!kv.second.content_hwnd || !IsWindow(kv.second.content_hwnd)) continue;
      pairs.push_back({mit->second.cef_browser_id, kv.second.content_hwnd});
    }
  }
  for (const auto& p : pairs) {
    auto inst = manager_.GetInstance(p.cef_id);
    if (!inst || !inst->browser() || !inst->browser()->GetHost()) continue;
    HWND cef = inst->browser()->GetHost()->GetWindowHandle();
    if (!cef || !IsWindow(cef)) continue;
    RECT rc{}; if (!GetClientRect(p.parent, &rc)) continue;
    const int w = rc.right - rc.left;
    const int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) continue;
    RECT cur{}; GetWindowRect(cef, &cur);
    // Compare against desired client size in parent coords.
    POINT origin{0,0}; ClientToScreen(p.parent, &origin);
    const int curW = cur.right - cur.left;
    const int curH = cur.bottom - cur.top;
    if (curW != w || curH != h) {
      SetWindowPos(cef, nullptr, 0, 0, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
    }
  }
}

IpcMessage RebornCefHostRuntime::MakeReply(const IpcMessage& req, MessageType type,
                                           uint64_t session_id, const std::string& status,
                                           const std::string& error) {
  NavigationIpcMessage c;
  c.ticket_id = req.ticket_id;
  c.browser_instance_id = req.browser_instance_id;
  c.url = req.payload;
  c.status = status;
  c.error = error;
  std::string payload;
  (void)EncodeNavigationPayload(c, &payload);
  IpcMessage out;
  out.type = type;
  out.message_id = NewMessageId();
  out.session_id = session_id;
  out.ticket_id = req.ticket_id;
  out.browser_instance_id = req.browser_instance_id;
  out.payload = std::move(payload);
  return out;
}

bool RebornCefHostRuntime::IsUiThread() const {
  return ui_thread_id_ != 0 && GetCurrentThreadId() == ui_thread_id_;
}

bool RebornCefHostRuntime::PostToUiThread(std::function<void()> fn) {
  if (!fn) return false;
  if (!initialized_) return false;
  return CefPostTask(TID_UI, new OnceClosureTask(std::move(fn)));
}

bool RebornCefHostRuntime::RunOnUiThreadSync(std::function<void()> fn, uint32_t timeout_ms, std::string* error) {
  if (IsUiThread()) { fn(); return true; }
  if (!initialized_) {
    if (error) *error = "CEF not initialized";
    return false;
  }
  auto done = std::make_shared<std::atomic<bool>>(false);
  auto ev = std::shared_ptr<void>(CreateEventW(nullptr, TRUE, FALSE, nullptr), [](void* h) { if (h) CloseHandle((HANDLE)h); });
  if (!ev || ev.get() == nullptr) {
    if (error) *error = "event creation failed";
    return false;
  }
  const bool posted = CefPostTask(TID_UI, new OnceClosureTask([fn = std::move(fn), done, ev]() mutable {
    fn();
    done->store(true);
    SetEvent((HANDLE)ev.get());
  }));
  if (!posted) {
    if (error) *error = "CefPostTask failed";
    return false;
  }
  const DWORD wait = WaitForSingleObject((HANDLE)ev.get(), timeout_ms);
  if (wait != WAIT_OBJECT_0) {
    if (error) *error = (wait == WAIT_TIMEOUT) ? "UI dispatch timeout" : "UI dispatch wait failed";
    return false;
  }
  return true;
}

void RebornCefHostRuntime::CleanupSessionLocked(uint64_t session_id) {
  for (auto it = browser_sessions_.begin(); it != browser_sessions_.end();) {
    it = (it->second == session_id) ? browser_sessions_.erase(it) : std::next(it);
  }
  for (auto it = ticket_sessions_.begin(); it != ticket_sessions_.end();) {
    if (it->second == session_id) { seen_tickets_.erase(it->first); it = ticket_sessions_.erase(it); }
    else ++it;
  }
  const std::string prefix = std::to_string(session_id) + ":";
  for (auto it = seen_client_requests_.begin(); it != seen_client_requests_.end();) {
    if (it->rfind(prefix, 0) == 0) it = seen_client_requests_.erase(it);
    else ++it;
  }
  for (auto it = reserved_client_requests_.begin(); it != reserved_client_requests_.end();) {
    if (it->rfind(prefix, 0) == 0) it = reserved_client_requests_.erase(it);
    else ++it;
  }
  for (auto it = external_to_cef_browser_.begin(); it != external_to_cef_browser_.end();) {
    if (it->second.session_id == session_id) it = external_to_cef_browser_.erase(it);
    else ++it;
  }
  for (auto it = external_browser_bindings_.begin(); it != external_browser_bindings_.end();) {
    if (it->second.session_id == session_id) it = external_browser_bindings_.erase(it);
    else ++it;
  }
  // Drop pending navs owned by this session.
  for (auto it = pending_nav_by_cef_browser_.begin(); it != pending_nav_by_cef_browser_.end();) {
    auto& q = it->second;
    for (auto qit = q.begin(); qit != q.end();) {
      if (qit->session_id == session_id) {
        if (pending_nav_total_ > 0) --pending_nav_total_;
        qit = q.erase(qit);
      } else {
        ++qit;
      }
    }
    if (q.empty()) it = pending_nav_by_cef_browser_.erase(it);
    else ++it;
  }
  session_identities_.erase(session_id);
}
void RebornCefHostRuntime::FailPendingForBrowserOnUiThread(int cef_browser_id, const std::string& reason) {
  std::deque<PendingNavigation> pending;
  {
    std::lock_guard<std::mutex> l(mu_);
    auto it = pending_nav_by_cef_browser_.find(cef_browser_id);
    if (it == pending_nav_by_cef_browser_.end()) return;
    pending.swap(it->second);
    if (pending_nav_total_ >= pending.size()) pending_nav_total_ -= pending.size();
    else pending_nav_total_ = 0;
    pending_nav_by_cef_browser_.erase(it);
  }
  for (const auto& p : pending) {
    if (router_) (void)router_->Fail(p.effective_ticket, reason);
    std::lock_guard<std::mutex> l(mu_);
    ticket_sessions_.erase(p.effective_ticket);
    seen_tickets_.erase(p.effective_ticket);
    // keep seen_client_requests_ so duplicate is not replayed as new work after failure? no: remove so caller can retry if desired?
    // Better keep client corr key as seen to avoid replay storms; failure is terminal for that request.
    (void)p;
  }
}

void RebornCefHostRuntime::DrainPendingNavigationsOnUiThread() {
  if (!IsUiThread()) return;
  // Snapshot ready browsers with pending navs.
  std::vector<int> ready_ids;
  {
    std::lock_guard<std::mutex> l(mu_);
    for (auto& kv : pending_nav_by_cef_browser_) {
      if (kv.second.empty()) continue;
      auto inst = manager_.GetInstance(kv.first);
      if (inst && inst->browser()) ready_ids.push_back(kv.first);
      else if (inst) {
        auto snap = inst->Snapshot();
        if (snap.state == phase73e::BrowserInstanceState::kClosed ||
            snap.state == phase73e::BrowserInstanceState::kError) {
          // will be failed below
          ready_ids.push_back(kv.first);
        }
      } else {
        ready_ids.push_back(kv.first);
      }
    }
  }
  for (int cef_id : ready_ids) {
    auto inst = manager_.GetInstance(cef_id);
    if (!inst) { FailPendingForBrowserOnUiThread(cef_id, "browser instance missing"); continue; }
    auto snap = inst->Snapshot();
    if (snap.state == phase73e::BrowserInstanceState::kClosed ||
        snap.state == phase73e::BrowserInstanceState::kError) {
      FailPendingForBrowserOnUiThread(cef_id, snap.last_error.empty() ? "browser creation failed" : snap.last_error);
      continue;
    }
    if (!inst->browser()) continue; // still creating

    std::deque<PendingNavigation> pending;
    {
      std::lock_guard<std::mutex> l(mu_);
      auto it = pending_nav_by_cef_browser_.find(cef_id);
      if (it == pending_nav_by_cef_browser_.end()) continue;
      pending.swap(it->second);
      if (pending_nav_total_ >= pending.size()) pending_nav_total_ -= pending.size();
      else pending_nav_total_ = 0;
      pending_nav_by_cef_browser_.erase(it);
    }
    for (const auto& p : pending) {
      level2_evidence::Level2Correlation corr;
      corr.session_id = p.session_id;
      corr.client_correlation_ticket = p.client_correlation_ticket;
      corr.router_ticket = p.effective_ticket;
      corr.external_browser_id = p.external_browser_id;
      corr.manager_instance_id = static_cast<int>(p.cef_browser_id);
      corr.cef_browser_id = snap.browser_id;
      corr.url = p.url;
      corr.created_tick_ms = GetTickCount64();
      level2_evidence::UpdateBrowserMapping(corr.manager_instance_id, corr.external_browser_id,
                                            corr.session_id, corr.cef_browser_id);
      level2_evidence::RegisterNavigation(corr);
      level2_evidence::EmitHostEvent("CEF_DISPATCH", corr, "path=queued_after_async_create");
      std::string nav_err;
      // Existing ticket was already validated/owned; execute CEF navigation now.
      if (!bridge_->NavigateExistingTicket(p.effective_ticket, p.cef_browser_id, p.url, &nav_err)) {
        if (router_) (void)router_->Fail(p.effective_ticket, nav_err.empty() ? "CEF navigation failed" : nav_err);
        std::lock_guard<std::mutex> l(mu_);
        ticket_sessions_.erase(p.effective_ticket);
        seen_tickets_.erase(p.effective_ticket);
      }
      // On success, ticket remains routed/active; completion comes from host/browser events.
    }
  }
}
bool RebornCefHostRuntime::EnsureBrowserMappingOnUiThread(uint32_t external_browser_id, uint64_t session_id,
                                                          uint32_t* cef_browser_id_out, bool* created_new,
                                                          std::string* error) {
  if (created_new) *created_new = false;
  if (!cef_browser_id_out) { if (error) *error = "null output"; return false; }
  // Existing mapping?
  {
    std::lock_guard<std::mutex> l(mu_);
    auto mapIt = external_to_cef_browser_.find(external_browser_id);
    if (mapIt != external_to_cef_browser_.end()) {
      if (mapIt->second.session_id != session_id) {
        if (error) *error = "browser mapping owned by another session";
        return false;
      }
      *cef_browser_id_out = static_cast<uint32_t>(mapIt->second.cef_browser_id);
      EmitLevel2BrowserMapping(external_browser_id, session_id, mapIt->second.cef_browser_id, false);
      return true;
    }
    // Direct match (standalone/smoke) - only if not mapped to another external id and session matches.
    if (manager_.GetInstance(static_cast<int>(external_browser_id))) {
      auto bit = browser_sessions_.find(external_browser_id);
      if (bit != browser_sessions_.end() && bit->second != session_id) {
        if (error) *error = "browser owned by another session";
        return false;
      }
      *cef_browser_id_out = external_browser_id;
      // Record mapping identity for session cleanup consistency.
      BrowserMapping bm;
      bm.cef_browser_id = static_cast<int>(external_browser_id);
      bm.session_id = session_id;
      bm.ready = !!(manager_.GetInstance(static_cast<int>(external_browser_id)) &&
                    manager_.GetInstance(static_cast<int>(external_browser_id))->browser());
      external_to_cef_browser_[external_browser_id] = bm;
      browser_sessions_[external_browser_id] = session_id;
      EmitLevel2BrowserMapping(external_browser_id, session_id, bm.cef_browser_id, false);
      return true;
    }
    // First external browser can map to initial browser if it is unowned/unmapped.
    // Skip this for Level 3 embedded bindings (must create browser in IE content HWND).
    const bool hasEmbeddedBinding = config_.embedded_host_mode &&
      (external_browser_bindings_.find(external_browser_id) != external_browser_bindings_.end());
    if (initial_browser_id_ > 0 && !hasEmbeddedBinding) {
      bool initial_mapped = false;
      for (const auto& kv : external_to_cef_browser_) {
        if (kv.second.cef_browser_id == initial_browser_id_) { initial_mapped = true; break; }
      }
      if (!initial_mapped) {
        auto bit = browser_sessions_.find(static_cast<uint32_t>(initial_browser_id_));
        if (bit == browser_sessions_.end() || bit->second == session_id) {
          BrowserMapping bm;
          bm.cef_browser_id = initial_browser_id_;
          bm.session_id = session_id;
          auto inst = manager_.GetInstance(initial_browser_id_);
          bm.ready = !!(inst && inst->browser());
          external_to_cef_browser_[external_browser_id] = bm;
          browser_sessions_[external_browser_id] = session_id;
          browser_sessions_[static_cast<uint32_t>(initial_browser_id_)] = session_id;
          *cef_browser_id_out = static_cast<uint32_t>(initial_browser_id_);
          EmitLevel2BrowserMapping(external_browser_id, session_id, initial_browser_id_, false);
          return true;
        }
      }
    }
  }

  // Need new CEF browser. Validate parent.
  HWND parentHwnd = initial_parent_;
  RECT bounds = initial_bounds_;
  if (config_.embedded_host_mode) {
    std::lock_guard<std::mutex> l(mu_);
    auto bit = external_browser_bindings_.find(external_browser_id);
    if (bit == external_browser_bindings_.end()) {
      if (error) *error = "embedded mode requires validated IE content HWND binding";
      return false;
    }
    if (bit != external_browser_bindings_.end()) {
      HWND ch = bit->second.content_hwnd;
      EmbeddedWindowBindingInput in;
      in.hwnd = ch;
      in.expected_pid = bit->second.ie_pid;
      in.frame_hwnd = bit->second.frame_hwnd;
      in.frame_pid = bit->second.frame_pid;
      auto vr = ValidateEmbeddedContentHwnd(in);
      if (vr.ok) {
        parentHwnd = ch;
        RECT rc{}; 
        if (GetClientRect(ch, &rc)) {
          bounds = rc; // client coords for SetAsChild
          // SetAsChild expects coordinates relative to parent client; for a child parent use 0,0.
          bounds.left = 0; bounds.top = 0;
        }
      } else {
        if (error) *error = std::string("bound IE content HWND no longer valid: ") + vr.reason;
        return false;
      }
    }
  }
  if (parentHwnd == nullptr) {
    if (error) *error = "no browser host window";
    return false;
  }
  phase73e::BrowserCreateRequest breq;
  breq.url = "about:blank";
  breq.parent_hwnd = parentHwnd;
  breq.bounds = bounds;
  auto created = manager_.CreateBrowser(breq);
  if (!created.ok) {
    if (error) *error = "CEF browser create failed: " + created.message;
    return false;
  }
  {
    std::lock_guard<std::mutex> l(mu_);
    // Re-check under lock to avoid duplicate mapping (concurrent UI dispatches serialized but be safe).
    auto mapIt2 = external_to_cef_browser_.find(external_browser_id);
    if (mapIt2 != external_to_cef_browser_.end()) {
      if (mapIt2->second.session_id != session_id) {
        (void)manager_.CloseBrowser(created.instance_id);
        if (error) *error = "browser mapping owned by another session";
        return false;
      }
      *cef_browser_id_out = static_cast<uint32_t>(mapIt2->second.cef_browser_id);
      (void)manager_.CloseBrowser(created.instance_id);
      EmitLevel2BrowserMapping(external_browser_id, session_id, mapIt2->second.cef_browser_id, false);
      return true;
    }
    BrowserMapping bm;
    bm.cef_browser_id = created.instance_id;
    bm.session_id = session_id;
    auto inst = manager_.GetInstance(created.instance_id);
    bm.ready = !!(inst && inst->browser());
    external_to_cef_browser_[external_browser_id] = bm;
    browser_sessions_[external_browser_id] = session_id;
    *cef_browser_id_out = static_cast<uint32_t>(created.instance_id);
    if (created_new) *created_new = true;
  }
  // Level 3 evidence: emit CEF browser HWND/parent relationship when available.
  {
    auto inst = manager_.GetInstance(created.instance_id);
    if (inst && inst->browser() && inst->browser()->GetHost()) {
      HWND cefHwnd = inst->browser()->GetHost()->GetWindowHandle();
      HWND parent = cefHwnd ? GetParent(cefHwnd) : nullptr;
      RECT wr{}; if (cefHwnd && IsWindow(cefHwnd)) GetWindowRect(cefHwnd, &wr);
      level2_evidence::Level2Correlation c;
      c.session_id = session_id;
      c.external_browser_id = external_browser_id;
      c.manager_instance_id = created.instance_id;
      c.cef_browser_id = inst->browser()->GetIdentifier();
      std::ostringstream os;
      os << "cef_hwnd=" << (uint64_t)(uintptr_t)cefHwnd
         << " parent_hwnd=" << (uint64_t)(uintptr_t)parent
         << " expected_parent=" << (uint64_t)(uintptr_t)breq.parent_hwnd
         << " is_child=" << ((cefHwnd && breq.parent_hwnd && IsWindow(breq.parent_hwnd) && IsChild(breq.parent_hwnd, cefHwnd)) ? 1 : 0)
         << " rect=" << wr.left << "," << wr.top << "," << wr.right << "," << wr.bottom;
      level2_evidence::EmitHostEvent("EMBEDDED_BROWSER_WINDOW", c, os.str());
    } else {
      level2_evidence::Level2Correlation c;
      c.session_id = session_id;
      c.external_browser_id = external_browser_id;
      c.manager_instance_id = created.instance_id;
      c.cef_browser_id = -1;
      std::ostringstream os;
      os << "expected_parent=" << (uint64_t)(uintptr_t)breq.parent_hwnd << " note=browser_hwnd_not_yet_available";
      level2_evidence::EmitHostEvent("EMBEDDED_BROWSER_WINDOW_PENDING", c, os.str());
    }
  }
  EmitLevel2BrowserMapping(external_browser_id, session_id, created.instance_id, true);
  return true;
}

bool RebornCefHostRuntime::ExecuteNavigationOnUiThread(uint32_t cef_browser_id, const std::string& url,
                                                       uint64_t effective_ticket, bool existing_ticket,
                                                       std::string* error) {
  if (existing_ticket) {
    return bridge_->NavigateExistingTicket(effective_ticket, cef_browser_id, url, error);
  }
  // New ticket path not used directly here; caller uses bridge.
  (void)cef_browser_id; (void)url; (void)effective_ticket; (void)error;
  return false;
}
RuntimeStatus RebornCefHostRuntime::HandleNavigationRequestOnUiThread(const IpcMessage& msg, uint64_t session_id,
                                                                      std::optional<IpcMessage>* response) {
  if (!response) return {false, "null response"};
  *response = std::nullopt;

  if (msg.type == MessageType::kBrowserInstance) {
    std::lock_guard<std::mutex> l(mu_);
    auto it = browser_sessions_.find(msg.browser_instance_id);
    if (it != browser_sessions_.end() && it->second != session_id) {
      *response = MakeReply(msg, MessageType::kNavigationRejected, session_id, "rejected", "browser owned by another session");
      return {true, "rejected"};
    }
    browser_sessions_[msg.browser_instance_id] = session_id;
    // Optional Level 3 binding:
    // "content_hwnd=<n>;ie_pid=<n>;frame_pid=<n>;frame_hwnd=<n>" (preferred)
    // "content_hwnd=<n>;ie_pid=<n>" (legacy)
    if (!msg.payload.empty()) {
      unsigned long long hwndVal = 0;
      unsigned long pidVal = 0;
      unsigned long framePidVal = 0;
      unsigned long long frameHwndVal = 0;
      char buf[256] = {};
      size_t n = msg.payload.size() < sizeof(buf) - 1 ? msg.payload.size() : sizeof(buf) - 1;
      memcpy(buf, msg.payload.data(), n); buf[n] = 0;
      int parsed = sscanf_s(buf, "content_hwnd=%llu;ie_pid=%lu;frame_pid=%lu;frame_hwnd=%llu", &hwndVal, &pidVal, &framePidVal, &frameHwndVal);
      if (parsed < 2) {
        parsed = sscanf_s(buf, "content_hwnd=%llu;ie_pid=%u;frame_pid=%u;frame_hwnd=%llu", &hwndVal, (unsigned*)&pidVal, (unsigned*)&framePidVal, &frameHwndVal);
      }
      bool parsedLegacy = false;
      if (parsed < 2) {
        parsedLegacy = (sscanf_s(buf, "content_hwnd=%llu;ie_pid=%lu", &hwndVal, &pidVal) == 2 ||
                        sscanf_s(buf, "content_hwnd=%llu;ie_pid=%u", &hwndVal, (unsigned*)&pidVal) == 2);
      }
      if (parsed >= 2 || parsedLegacy) {
        HWND hwnd = reinterpret_cast<HWND>(static_cast<uintptr_t>(hwndVal));
        EmbeddedWindowBindingInput in;
        in.hwnd = hwnd;
        in.expected_pid = static_cast<DWORD>(pidVal);
        if (parsed >= 4) {
          in.frame_pid = static_cast<DWORD>(framePidVal);
          in.frame_hwnd = reinterpret_cast<HWND>(static_cast<uintptr_t>(frameHwndVal));
        } else if (parsed == 3) {
          in.frame_pid = static_cast<DWORD>(framePidVal);
        }
        auto vr = ValidateEmbeddedContentHwnd(in);
        if (vr.ok) {
          ExternalBrowserBinding b;
          b.session_id = session_id;
          b.content_hwnd = hwnd;
          b.ie_pid = vr.actual_pid;
          b.frame_pid = vr.actual_frame_pid ? vr.actual_frame_pid : static_cast<DWORD>(framePidVal);
          b.frame_hwnd = in.frame_hwnd;
          external_browser_bindings_[msg.browser_instance_id] = b;
          level2_evidence::Level2Correlation c;
          c.session_id = session_id;
          c.external_browser_id = msg.browser_instance_id;
          c.manager_instance_id = 0; c.cef_browser_id = -1;
          level2_evidence::EmitHostEvent("BROWSER_BINDING", c,
            "content_hwnd=" + std::to_string(hwndVal) + " ie_pid=" + std::to_string(vr.actual_pid) +
            " frame_pid=" + std::to_string(b.frame_pid) + " frame_hwnd=" + std::to_string(frameHwndVal) +
            " validated=1 lcie_association=" + std::string((parsed >= 4) ? "frame_validated" : "legacy_payload"));
        } else {
          level2_evidence::Level2Correlation c;
          c.session_id = session_id;
          c.external_browser_id = msg.browser_instance_id;
          c.manager_instance_id = 0; c.cef_browser_id = -1;
          level2_evidence::EmitHostEvent("BROWSER_BINDING_REJECTED", c,
            "content_hwnd=" + std::to_string(hwndVal) + " ie_pid=" + std::to_string(pidVal) +
            " frame_pid=" + std::to_string(framePidVal) + " frame_hwnd=" + std::to_string(frameHwndVal) +
            " reason=" + vr.reason);
        }
      }
    }
    return {true, "browser registered"};
  }
  if (msg.type != MessageType::kNavigationRequest) return {true, "ignored"};

  if (!IsValidNavigationUrl(msg.payload)) {
    *response = MakeReply(msg, MessageType::kNavigationRejected, session_id, "rejected", "invalid navigation url");
    return {true, "invalid"};
  }

  const std::string client_corr_key = std::to_string(session_id) + ":" +
      std::to_string(msg.browser_instance_id) + ":" + std::to_string(msg.ticket_id);

  // Resolve/validate ownership and provenance under lock.
  uint32_t cef_browser_id = msg.browser_instance_id;
  bool map_ready = false;
  bool need_queue = false;
  uint64_t effective_ticket = 0;
  bool existing_ticket_path = false;

  {
    std::lock_guard<std::mutex> l(mu_);
    auto bit = browser_sessions_.find(msg.browser_instance_id);
    if (bit != browser_sessions_.end() && bit->second != session_id) {
      *response = MakeReply(msg, MessageType::kNavigationRejected, session_id, "rejected", "browser owned by another session");
      return {true, "rejected"};
    }
    // Duplicate check (seen or reserved) - reservation should already exist for normal path.
    if (seen_client_requests_.count(client_corr_key) != 0) {
      *response = MakeReply(msg, MessageType::kNavigationRejected, session_id, "rejected", "duplicate navigation request");
      return {true, "duplicate"};
    }
  }

  {
    level2_evidence::Level2Correlation c;
    c.session_id = session_id;
    c.client_correlation_ticket = msg.ticket_id;
    c.external_browser_id = msg.browser_instance_id;
    c.url = msg.payload;
    level2_evidence::EmitHostEvent("REQUEST_VALIDATION", c,
        std::string("type=NavigationRequest url_valid=1 session_ownership=verified duplicate=0"));
  }

  // Ensure CEF browser mapping on UI thread.
  bool created_new = false;
  std::string map_err;
  if (!EnsureBrowserMappingOnUiThread(msg.browser_instance_id, session_id, &cef_browser_id, &created_new, &map_err)) {
    std::lock_guard<std::mutex> l(mu_);
    reserved_client_requests_.erase(client_corr_key);
    *response = MakeReply(msg, MessageType::kNavigationRejected, session_id, "rejected", map_err.empty() ? "browser mapping failed" : map_err);
    return {true, "rejected"};
  }

  // Determine if target browser is ready now.
  {
    auto inst = manager_.GetInstance(static_cast<int>(cef_browser_id));
    map_ready = !!(inst && inst->browser());
  }

  // Provenance decision.
  if (config_.ticket_provenance == TicketProvenanceMode::kExternalAgentCorrelation) {
    // External-agent mode: client ticket_id is correlation only. Host owns router ticket.
    existing_ticket_path = false;
  } else {
    // Internal/BHO mode: accept existing router ticket only with authenticated session ownership.
    auto existing = router_->Get(msg.ticket_id);
    if (msg.ticket_id != 0 && existing.has_value()) {
      std::lock_guard<std::mutex> l(mu_);
      auto tsit = ticket_sessions_.find(msg.ticket_id);
      if (tsit != ticket_sessions_.end() && tsit->second != session_id) {
        reserved_client_requests_.erase(client_corr_key);
        *response = MakeReply(msg, MessageType::kNavigationRejected, session_id, "rejected", "ticket owned by another session");
        return {true, "rejected"};
      }
      // Ownership gate satisfied (unbound ticket may be bound to this authenticated session at commit).
      existing_ticket_path = true;
      effective_ticket = msg.ticket_id;
    } else {
      existing_ticket_path = false;
    }
  }

  std::string nav_error;
  bool ok = false;
  if (existing_ticket_path) {
    // Validate and execute existing router-owned ticket on UI thread.
    // If browser is not ready yet, queue the navigation.
    if (!map_ready) {
      need_queue = true;
      ok = true; // accepted/queued
    } else {
      ok = bridge_->NavigateExistingTicket(effective_ticket, cef_browser_id, msg.payload, &nav_error);
    }
  } else {
    // Host creates router ticket. Do this on UI thread as part of the serialized dispatch.
    // If browser not ready, create ticket now and queue CEF nav for when ready.
    // We create the ticket via router+bridge path but need to avoid ExecuteOnCef when not ready.
    if (!map_ready) {
      // Create ticket only (router ownership) then queue CEF execution.
      phase75::NavigationEvent ev;
      ev.browser_instance = cef_browser_id;
      ev.url = msg.payload;
      ev.is_top_level = true;
      ev.tick_ms = GetTickCount64();
      const auto decision = router_->HandleBeforeNavigate2(ev);
      if (decision.decision != phase75::RouteDecision::kCancelAndRouteToCef || decision.ticket_id == 0) {
        std::lock_guard<std::mutex> l(mu_);
        reserved_client_requests_.erase(client_corr_key);
        *response = MakeReply(msg, MessageType::kNavigationRejected, session_id, "rejected",
                              decision.message.empty() ? "router rejected navigation" : decision.message);
        return {true, "rejected"};
      }
      effective_ticket = decision.ticket_id;
      need_queue = true;
      ok = true;
    } else {
      effective_ticket = bridge_->NavigateNewTicket(cef_browser_id, msg.payload, &nav_error);
      ok = (effective_ticket != 0);
    }
  }

  if (!ok) {
    std::lock_guard<std::mutex> l(mu_);
    reserved_client_requests_.erase(client_corr_key);
    IpcMessage rej = MakeReply(msg, MessageType::kNavigationRejected, session_id, "rejected", nav_error.empty() ? "navigation failed" : nav_error);
    rej.ticket_id = msg.ticket_id; // preserve client correlation
    *response = rej;
    return {true, "rejected"};
  }

  {
    std::lock_guard<std::mutex> l(mu_);
    // Re-check duplicate/ownership under lock (atomic finalization).
    if (seen_client_requests_.count(client_corr_key) != 0) {
      reserved_client_requests_.erase(client_corr_key);
      // We may have created a ticket; fail it to avoid leak.
      if (!existing_ticket_path && effective_ticket != 0 && router_) (void)router_->Fail(effective_ticket, "duplicate navigation request");
      *response = MakeReply(msg, MessageType::kNavigationRejected, session_id, "rejected", "duplicate navigation request");
      return {true, "duplicate"};
    }
    auto bit = browser_sessions_.find(msg.browser_instance_id);
    if (bit != browser_sessions_.end() && bit->second != session_id) {
      reserved_client_requests_.erase(client_corr_key);
      if (!existing_ticket_path && effective_ticket != 0 && router_) (void)router_->Fail(effective_ticket, "browser owned by another session");
      *response = MakeReply(msg, MessageType::kNavigationRejected, session_id, "rejected", "browser owned by another session");
      return {true, "rejected"};
    }
    // Ensure browser mapping is still owned by this session.
    auto mapIt = external_to_cef_browser_.find(msg.browser_instance_id);
    if (mapIt != external_to_cef_browser_.end() && mapIt->second.session_id != session_id) {
      reserved_client_requests_.erase(client_corr_key);
      if (!existing_ticket_path && effective_ticket != 0 && router_) (void)router_->Fail(effective_ticket, "browser mapping owned by another session");
      *response = MakeReply(msg, MessageType::kNavigationRejected, session_id, "rejected", "browser mapping owned by another session");
      return {true, "rejected"};
    }

    if (need_queue) {
      // Bound the pending queue.
      if (pending_nav_total_ >= config_.max_pending_navigations_total) {
        reserved_client_requests_.erase(client_corr_key);
        if (!existing_ticket_path && effective_ticket != 0 && router_) (void)router_->Fail(effective_ticket, "pending navigation queue full");
        *response = MakeReply(msg, MessageType::kNavigationRejected, session_id, "rejected", "pending navigation queue full");
        return {true, "rejected"};
      }
      auto& q = pending_nav_by_cef_browser_[static_cast<int>(cef_browser_id)];
      if (q.size() >= config_.max_pending_navigations_per_browser) {
        reserved_client_requests_.erase(client_corr_key);
        if (!existing_ticket_path && effective_ticket != 0 && router_) (void)router_->Fail(effective_ticket, "pending navigation queue full");
        *response = MakeReply(msg, MessageType::kNavigationRejected, session_id, "rejected", "pending navigation queue full");
        return {true, "rejected"};
      }
      PendingNavigation pn;
      pn.effective_ticket = effective_ticket;
      pn.client_correlation_ticket = msg.ticket_id;
      pn.external_browser_id = msg.browser_instance_id;
      pn.cef_browser_id = cef_browser_id;
      pn.session_id = session_id;
      pn.url = msg.payload;
      pn.client_corr_key = client_corr_key;
      q.push_back(std::move(pn));
      pending_nav_total_++;
    }

    // Commit acceptance.
    reserved_client_requests_.erase(client_corr_key);
    seen_client_requests_.insert(client_corr_key);
    seen_tickets_.insert(effective_ticket);
    ticket_sessions_[effective_ticket] = session_id;
    browser_sessions_[msg.browser_instance_id] = session_id;
    processed_requests_++;
  }

  {
    level2_evidence::Level2Correlation corr;
    corr.session_id = session_id;
    corr.client_correlation_ticket = msg.ticket_id;
    corr.router_ticket = effective_ticket;
    corr.external_browser_id = msg.browser_instance_id;
    corr.manager_instance_id = static_cast<int>(cef_browser_id);
    auto inst = manager_.GetInstance(static_cast<int>(cef_browser_id));
    corr.cef_browser_id = inst ? inst->Snapshot().browser_id : -1;
    corr.url = msg.payload;
    corr.created_tick_ms = GetTickCount64();
    level2_evidence::RegisterNavigation(corr);
    level2_evidence::EmitHostEvent("TICKET_OWNERSHIP_COMMIT", corr,
        std::string("host_owned_router_ticket=1 ticket_provenance=external_agent_correlation") +
        " need_queue=" + (need_queue ? "1" : "0"));
    level2_evidence::EmitHostEvent("NAVIGATION_ACCEPTED", corr,
        std::string("need_queue=") + (need_queue ? "1" : "0") +
        " created_new=" + (created_new ? "1" : "0") +
        " provenance=external_agent_correlation");
    if (!need_queue) {
      level2_evidence::EmitHostEvent("CEF_DISPATCH", corr, "path=immediate_ui_dispatch");
    }
  }

  IpcMessage accepted = MakeReply(msg, MessageType::kNavigationAccepted, session_id, "accepted", "");
  accepted.ticket_id = msg.ticket_id; // preserve client correlation in ack
  *response = accepted;
  return {true, need_queue ? "accepted_queued" : "accepted"};
}
RuntimeStatus RebornCefHostRuntime::HandleNavigationRequest(const IpcMessage& msg, uint64_t session_id,
                                                            std::optional<IpcMessage>* response) {
  if (!response) return {false, "null response"};
  *response = std::nullopt;
  if (shutting_down_.load()) {
    *response = MakeReply(msg, MessageType::kNavigationRejected, session_id, "rejected", "runtime shutting down");
    return {true, "rejected"};
  }

  // Fast validation and atomic duplicate reservation on IPC thread.
  const std::string client_corr_key = std::to_string(session_id) + ":" +
      std::to_string(msg.browser_instance_id) + ":" + std::to_string(msg.ticket_id);
  if (msg.type == MessageType::kNavigationRequest) {
    if (!IsValidNavigationUrl(msg.payload)) {
      *response = MakeReply(msg, MessageType::kNavigationRejected, session_id, "rejected", "invalid navigation url");
      return {true, "invalid"};
    }
    std::lock_guard<std::mutex> l(mu_);
    auto bit = browser_sessions_.find(msg.browser_instance_id);
    if (bit != browser_sessions_.end() && bit->second != session_id) {
      *response = MakeReply(msg, MessageType::kNavigationRejected, session_id, "rejected", "browser owned by another session");
      return {true, "rejected"};
    }
    if (seen_client_requests_.count(client_corr_key) != 0 || reserved_client_requests_.count(client_corr_key) != 0) {
      *response = MakeReply(msg, MessageType::kNavigationRejected, session_id, "rejected", "duplicate navigation request");
      return {true, "duplicate"};
    }
    reserved_client_requests_.insert(client_corr_key);
  } else if (msg.type == MessageType::kBrowserInstance) {
    // no reservation needed
  } else {
    return {true, "ignored"};
  }

  // Marshal CEF/router work to UI thread (no IPC-thread CEF calls).
  RuntimeStatus status{false, "not run"};
  std::optional<IpcMessage> local_response;
  std::string dispatch_err;
  auto work = [&]() {
    status = HandleNavigationRequestOnUiThread(msg, session_id, &local_response);
  };

  bool dispatched = false;
  if (IsUiThread()) {
    work();
    dispatched = true;
  } else {
    dispatched = RunOnUiThreadSync(work, config_.ui_dispatch_timeout_ms, &dispatch_err);
  }

  if (!dispatched) {
    std::lock_guard<std::mutex> l(mu_);
    if (msg.type == MessageType::kNavigationRequest) reserved_client_requests_.erase(client_corr_key);
    *response = MakeReply(msg, MessageType::kNavigationRejected, session_id, "rejected",
                          dispatch_err.empty() ? "UI dispatch failed" : dispatch_err);
    return {true, "dispatch_failed"};
  }

  *response = std::move(local_response);
  return status;
}

std::optional<IpcMessage> RebornCefHostRuntime::OnMessage(const IpcMessage& msg,
                                                          const ProcessIdentity& client,
                                                          uint64_t session_id) {
  // Record authenticated identity (session ownership evidence).
  {
    std::lock_guard<std::mutex> l(mu_);
    session_identities_[session_id] = client;
  }

  std::optional<IpcMessage> response;
  (void)HandleNavigationRequest(msg, session_id, &response);

  // Complete/fail messages update router state. Marshal to UI thread if needed.
  if (msg.type == MessageType::kNavigationCompleted || msg.type == MessageType::kNavigationFailed) {
    // Only allow completion/failure for tickets owned by this session.
    bool owned = false;
    {
      std::lock_guard<std::mutex> l(mu_);
      auto it = ticket_sessions_.find(msg.ticket_id);
      owned = (it != ticket_sessions_.end() && it->second == session_id);
    }
    if (owned) {
      auto apply = [&]() {
        if (msg.type == MessageType::kNavigationCompleted) {
          bridge_->CompleteTicket(msg.ticket_id);
        } else {
          NavigationIpcMessage c;
          std::string reason = DecodeNavigationPayload(msg.payload, &c) && !c.error.empty() ? c.error : msg.payload;
          bridge_->FailTicket(msg.ticket_id, reason);
        }
      };
      if (IsUiThread()) apply();
      else {
        std::string derr;
        (void)RunOnUiThreadSync(apply, config_.ui_dispatch_timeout_ms, &derr);
      }
    } else {
      // Ignore unowned completion/failure (no mutation).
    }
  }
  return response;
}

void RebornCefHostRuntime::OnSessionOpened(uint64_t session_id, const ProcessIdentity& client) {
  std::lock_guard<std::mutex> l(mu_);
  session_identities_[session_id] = client;
  level2_evidence::Level2Correlation c;
  c.session_id = session_id;
  c.created_tick_ms = GetTickCount64();
  level2_evidence::EmitHostEvent("SESSION_OPENED", c,
      "client_pid=" + std::to_string(client.pid) +
      " client_session=" + std::to_string(client.session_id) +
      " client_image=" + client.image_path);
}

void RebornCefHostRuntime::OnSessionClosed(uint64_t session_id, const ProcessIdentity&) {
  std::lock_guard<std::mutex> l(mu_);
  CleanupSessionLocked(session_id);
}

std::string RebornCefHostRuntime::PipeName() const {
  return server_ ? server_->PipeName() : config_.pipe_name;
}

bool RebornCefHostRuntime::Shutdown() {
  std::cerr << "[PHASE75C_DIAG] SHUTDOWN_BEGIN pid=" << GetCurrentProcessId()
            << " ui_thread=" << ui_thread_id_ << " initialized=" << (initialized_ ? 1 : 0) << std::endl;
  bool clean = true;
  shutting_down_.store(true);
  if (server_) { server_->Stop(); server_.reset(); }
  std::cerr << "[PHASE75C_DIAG] SHUTDOWN_IPC_STOP_DONE" << std::endl;
  if (!bootstrap_path_.empty()) { phase75::ipc::DeleteBootstrapFile(bootstrap_path_); bootstrap_path_.clear(); }

  // Clear pending navs/tickets (no CEF calls after shutdown starts except close/drain below).
  {
    std::lock_guard<std::mutex> l(mu_);
    pending_nav_by_cef_browser_.clear();
    pending_nav_total_ = 0;
    reserved_client_requests_.clear();
  }

  if (initialized_) {
    auto do_close = [&]() {
      manager_.SetCefShuttingDown(true);
      auto cr = manager_.CloseAllBrowsers();
      std::cerr << "[PHASE75C_DIAG] SHUTDOWN_BROWSERS_CLOSED ok=" << (cr.ok ? 1 : 0)
                << " msg=" << cr.message << " count=" << manager_.Count()
                << " all_closed=" << (manager_.AllClosed() ? 1 : 0)
                << " states=" << BrowserStatesForDiag(manager_) << std::endl;
    };
    std::cerr << "[PHASE75C_DIAG] SHUTDOWN_BROWSER_CLOSE_BEGIN count=" << manager_.Count()
              << " states=" << BrowserStatesForDiag(manager_) << std::endl;
    if (IsUiThread()) do_close();
    else {
      std::string derr;
      clean &= RunOnUiThreadSync(do_close, 2000, &derr);
    }

    // CEF browser windows need both CefDoMessageLoopWork and Win32 message
    // dispatch to process close requests. Some browsers may still be in
    // kCreating at the first close pass, so retry close as they become ready.
    for (int i = 0; i < 300 && !manager_.AllClosed(); ++i) {
      if (IsUiThread()) {
        if (i % 10 == 0) (void)manager_.CloseAllBrowsers();
        CefDoMessageLoopWork();
        DrainPendingNavigationsOnUiThread();
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
          TranslateMessage(&msg);
          DispatchMessageW(&msg);
        }
        Sleep(10);
      } else {
        Sleep(20);
      }
    }
    std::cerr << "[PHASE75C_DIAG] SHUTDOWN_BROWSER_DRAIN_DONE all_closed=" << (manager_.AllClosed() ? 1 : 0)
              << " count=" << manager_.Count()
              << " states=" << BrowserStatesForDiag(manager_) << std::endl;

    if (!manager_.AllClosed()) {
      // CefShutdown with live browser windows crashes in libcef.dll; fail
      // explicitly instead of masking an incomplete shutdown.
      std::cerr << "[PHASE75C_DIAG] SHUTDOWN_ABORT_CEF_SHUTDOWN_BROWSERS_OPEN" << std::endl;
      clean = false;
    } else {
      std::cerr << "[PHASE75C_DIAG] SHUTDOWN_CEF_SHUTDOWN_BEGIN" << std::endl;
      bool cef_shutdown_ok = false;
      if (IsUiThread()) {
        cef_shutdown_ok = cef_runtime_.Shutdown().ok;
      } else {
        std::string derr;
        cef_shutdown_ok = RunOnUiThreadSync([&]() { cef_shutdown_ok = cef_runtime_.Shutdown().ok; }, 5000, &derr);
      }
      std::cerr << "[PHASE75C_DIAG] SHUTDOWN_CEF_SHUTDOWN_DONE ok=" << (cef_shutdown_ok ? 1 : 0) << std::endl;
      clean &= cef_shutdown_ok;
    }
    initialized_ = false;
  }

  {
    std::lock_guard<std::mutex> l(mu_);
    browser_sessions_.clear();
    ticket_sessions_.clear();
    seen_tickets_.clear();
    seen_client_requests_.clear();
    external_to_cef_browser_.clear();
    session_identities_.clear();
  }
  level2_evidence::Reset();
  std::cerr << "[PHASE75C_DIAG] SHUTDOWN_END clean=" << (clean ? 1 : 0) << std::endl;
  return clean;
}

} // namespace phase75c





