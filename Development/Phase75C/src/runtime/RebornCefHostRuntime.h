#pragma once
#include <atomic>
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

struct RuntimeConfig {
  std::wstring exe_dir;
  std::string pipe_name;
  std::string session_key; // 32 bytes
  bool enable_ipc = true;
  bool create_initial_browser = true;
  std::string initial_url = "about:blank";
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
  RuntimeStatus Initialize(void* sandbox_info);
  RuntimeStatus StartIpc();
  RuntimeStatus CreateInitialBrowser(HWND parent, const RECT& bounds);
  RuntimeStatus HandleNavigationRequest(const phase75::ipc::IpcMessage& msg, uint64_t session_id,
                                        std::optional<phase75::ipc::IpcMessage>* response);
  void Shutdown();
  void RunMessageLoopFor(uint32_t ms);

  phase75::NavigationRouter& Router() { return *router_; }
  phase73e::CefBrowserManager& Manager() { return manager_; }
  phase73e::BrowserNavigationController& Nav() { return *nav_; }
  phase75::ipc::IpcServer* Server() { return server_.get(); }
  int InitialBrowserId() const { return initial_browser_id_; }
  std::string PipeName() const;

  // IpcServer::Handler
  std::optional<phase75::ipc::IpcMessage> OnMessage(const phase75::ipc::IpcMessage& msg,
                                                    const phase75::ipc::ProcessIdentity& client,
                                                    uint64_t session_id) override;
  void OnSessionOpened(uint64_t session_id, const phase75::ipc::ProcessIdentity& client) override;
  void OnSessionClosed(uint64_t session_id, const phase75::ipc::ProcessIdentity& client) override;

 private:
  phase75::ipc::IpcMessage MakeReply(const phase75::ipc::IpcMessage& req, phase75::ipc::MessageType type,
                                     uint64_t session_id, const std::string& status,
                                     const std::string& error);

  RuntimeConfig config_;
  std::shared_ptr<phase75::NavigationRouter> router_;
  phase73e::CefRuntime cef_runtime_;
  phase73e::CefBrowserManager manager_;
  std::unique_ptr<phase73e::BrowserNavigationController> nav_;
  std::unique_ptr<RebornNavigationBridge> bridge_;
  std::unique_ptr<phase75::ipc::IpcServer> server_;
  std::mutex mu_;
  std::unordered_map<uint32_t, uint64_t> browser_sessions_;
  std::unordered_map<uint64_t, uint64_t> ticket_sessions_;
  std::unordered_set<uint64_t> seen_tickets_;
  std::unordered_set<std::string> seen_client_requests_;
  std::unordered_map<uint32_t, int> external_to_cef_browser_;
  size_t processed_requests_ = 0;
  int initial_browser_id_ = 0;
  bool initialized_ = false;
  std::wstring bootstrap_path_;
  HWND initial_parent_ = nullptr;
  RECT initial_bounds_ = {0,0,800,600};
};

} // namespace phase75c



