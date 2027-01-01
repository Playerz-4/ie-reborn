#pragma once
#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <windows.h>

#include "browser/CefBrowserManager.h"
#include "cef/CefRuntime.h"
#include "host/BrowserHostWindow.h"
#include "ipc/IpcServer.h"
#include "navigation/BrowserNavigationController.h"
#include "router/NavigationRouter.h"
#include "runtime/RebornNavigationBridge.h"
#include "ipc/IpcBootstrap.h"

namespace phase75c {

enum class TicketProvenanceMode {
  kInternalBho = 0,          // existing router ticket must be session-owned/bound (no existence-only trust)
  kExternalAgentCorrelation, // client ticket_id is correlation only; host owns router ticket
};

struct RuntimeConfig {
  std::wstring exe_dir;
  std::string pipe_name;
  std::string session_key; // 32 bytes
  bool enable_ipc = true;
  bool create_initial_browser = true;
  std::string initial_url = "about:blank";
  TicketProvenanceMode ticket_provenance = TicketProvenanceMode::kExternalAgentCorrelation;
  uint32_t ui_dispatch_timeout_ms = 5000;
  size_t max_pending_navigations_per_browser = 16;
  size_t max_pending_navigations_total = 128;
  std::wstring cache_root_override; // optional: isolate CEF cache/log per run
  bool embedded_host_mode = false; // Level 3: create CEF in bound IE content HWND
};

struct RuntimeStatus {
  bool ok = false;
  std::string message;
};

class RebornCefHostRuntime : public phase75::ipc::IpcServer::Handler {
 public:
  RebornCefHostRuntime();
  ~RebornCefHostRuntime() override;

  RuntimeStatus Configure(const RuntimeConfig& cfg);
  // Must be called before Initialize(). Returns cef_exit_code >= 0 when caller should exit (subprocess).
  phase73e::LifecycleResult ExecuteSubprocessIfNeeded(void* sandbox_info);
  RuntimeStatus Initialize(void* sandbox_info);
  RuntimeStatus StartIpc();
  RuntimeStatus CreateInitialBrowser(HWND parent, const RECT& bounds);
  RuntimeStatus HandleNavigationRequest(const phase75::ipc::IpcMessage& msg, uint64_t session_id,
                                        std::optional<phase75::ipc::IpcMessage>* response);
  // Returns true only when IPC, all CEF browsers and CEF shutdown completed cleanly.
  bool Shutdown();
  void RunMessageLoopFor(uint32_t ms);
  // Call on CEF UI thread to drain pending navigations after async browser creation.
  void PumpUiThreadWork();

  phase75::NavigationRouter& Router() { return *router_; }
  phase73e::CefBrowserManager& Manager() { return manager_; }
  phase73e::BrowserNavigationController& Nav() { return *nav_; }
  phase75::ipc::IpcServer* Server() { return server_.get(); }
  int InitialBrowserId() const { return initial_browser_id_; }
  std::string PipeName() const;
  void SetTicketProvenanceForTest(TicketProvenanceMode m) { config_.ticket_provenance = m; }
  RuntimeConfig& MutableConfigForTest() { return config_; }

  // IpcServer::Handler
  std::optional<phase75::ipc::IpcMessage> OnMessage(const phase75::ipc::IpcMessage& msg,
                                                    const phase75::ipc::ProcessIdentity& client,
                                                    uint64_t session_id) override;
  void OnSessionOpened(uint64_t session_id, const phase75::ipc::ProcessIdentity& client) override;
  void OnSessionClosed(uint64_t session_id, const phase75::ipc::ProcessIdentity& client) override;

 private:
  struct PendingNavigation {
    uint64_t effective_ticket = 0;
    uint64_t client_correlation_ticket = 0;
    uint32_t external_browser_id = 0;
    uint32_t cef_browser_id = 0;
    uint64_t session_id = 0;
    std::string url;
    std::string client_corr_key;
  };

  struct BrowserMapping {
    int cef_browser_id = 0;
    uint64_t session_id = 0; // owning authenticated session
    bool ready = false;       // browser object created (OnAfterCreated observed)
    bool creation_failed = false;
    std::string failure_reason;
  };

  phase75::ipc::IpcMessage MakeReply(const phase75::ipc::IpcMessage& req, phase75::ipc::MessageType type,
                                     uint64_t session_id, const std::string& status,
                                     const std::string& error);

  // UI-thread-only operations (must run on CEF UI thread).
  void DrainPendingNavigationsOnUiThread();
  void ResizeEmbeddedBrowsersOnUiThread();
  RuntimeStatus HandleNavigationRequestOnUiThread(const phase75::ipc::IpcMessage& msg, uint64_t session_id,
                                                  std::optional<phase75::ipc::IpcMessage>* response);
  bool ExecuteNavigationOnUiThread(uint32_t cef_browser_id, const std::string& url, uint64_t effective_ticket,
                                   bool existing_ticket, std::string* error);
  bool EnsureBrowserMappingOnUiThread(uint32_t external_browser_id, uint64_t session_id,
                                      uint32_t* cef_browser_id_out, bool* created_new,
                                      std::string* error);
  void FailPendingForBrowserOnUiThread(int cef_browser_id, const std::string& reason);

  // Thread-affinity helpers.
  bool IsUiThread() const;
  bool PostToUiThread(std::function<void()> fn);
  bool RunOnUiThreadSync(std::function<void()> fn, uint32_t timeout_ms, std::string* error);

  // Session cleanup (call with mu_ held where noted).
  void CleanupSessionLocked(uint64_t session_id);

  RuntimeConfig config_;
  std::shared_ptr<phase75::NavigationRouter> router_;
  phase73e::CefRuntime cef_runtime_;
  phase73e::CefBrowserManager manager_;
  std::unique_ptr<phase73e::BrowserNavigationController> nav_;
  std::unique_ptr<RebornNavigationBridge> bridge_;
  std::unique_ptr<phase75::ipc::IpcServer> server_;
  std::mutex mu_;
  std::unordered_map<uint32_t, uint64_t> browser_sessions_;        // external/browser id -> session
  std::unordered_map<uint64_t, uint64_t> ticket_sessions_;         // effective router ticket -> session
  std::unordered_set<uint64_t> seen_tickets_;                      // effective router tickets accepted
  std::unordered_set<std::string> seen_client_requests_;            // session:browser:client_ticket correlation
  std::unordered_set<std::string> reserved_client_requests_;        // in-flight reservation to prevent concurrent dup race
  struct ExternalBrowserBinding {
    uint64_t session_id = 0;
    HWND content_hwnd = nullptr;
    DWORD ie_pid = 0; // content HWND owner PID (LCIE content process)
    HWND frame_hwnd = nullptr;
    DWORD frame_pid = 0; // IE frame/tab process PID
  };
  std::unordered_map<uint32_t, BrowserMapping> external_to_cef_browser_;
  std::unordered_map<uint32_t, ExternalBrowserBinding> external_browser_bindings_;
  std::unordered_map<int, std::deque<PendingNavigation>> pending_nav_by_cef_browser_;
  std::unordered_map<uint64_t, phase75::ipc::ProcessIdentity> session_identities_;
  size_t processed_requests_ = 0;
  size_t pending_nav_total_ = 0;
  int initial_browser_id_ = 0;
  bool initialized_ = false;
  std::wstring bootstrap_path_;
  HWND initial_parent_ = nullptr;
  RECT initial_bounds_ = {0,0,800,600};
  DWORD ui_thread_id_ = 0;
  std::atomic<bool> shutting_down_{false};
};

} // namespace phase75c



