#pragma once
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include "ipc/IpcAuth.h"
#include "ipc/IpcClient.h"
#include "router/NavigationRouter.h"

namespace phase75::ipc {

struct BhoIpcConfig {
  std::string pipe_name;
  std::string protected_key;
  uint32_t connect_timeout_ms = 3000;
  uint32_t io_timeout_ms = 5000;
  uint32_t request_timeout_ms = 5000;
  uint32_t allowed_pid = 0;
  std::vector<std::string> allowed_image_paths;
};

// Bridges the existing NavigationRouter/NavigationTickets to the authenticated
// IPC client. All network I/O and connection retries occur on background threads;
// SendNavigationRequest is non-blocking for the browser UI thread.
class BhoIpcBridge {
 public:
  BhoIpcBridge(std::shared_ptr<NavigationRouter> router, const BhoIpcConfig& config);
  BhoIpcBridge(std::shared_ptr<NavigationRouter> router, std::shared_ptr<IpcClient> client,
               uint32_t request_timeout_ms = 5000);
  ~BhoIpcBridge();

  BhoIpcBridge(const BhoIpcBridge&) = delete;
  BhoIpcBridge& operator=(const BhoIpcBridge&) = delete;

  void Start();
  void Stop();
  bool SendNavigationRequest(uint64_t ticket_id, uint32_t browser_instance_id, const std::string& url);
  bool ReportCompleted(uint64_t ticket_id, uint32_t browser_instance_id);
  bool ReportFailed(uint64_t ticket_id, uint32_t browser_instance_id, const std::string& error);
  bool SendBrowserInstance(uint32_t browser_instance_id);
  void OnBrowserShutdown(uint32_t browser_instance_id);

  bool IsConnected() const { return client_ && client_->IsConnected(); }
  size_t InFlightCountForTest() const;
  void SetRequestTimeoutMsForTest(uint32_t ms);
  std::shared_ptr<IpcClient> ClientForTest() const { return client_; }

 private:
  struct InFlight {
    uint32_t browser_instance = 0;
    uint64_t message_id = 0;
    uint64_t deadline_ms = 0;
  };

  void ConnectThread(const std::string& protected_key);
  void MonitorLoop();
  void OnResponse(const IpcMessage& msg);
  void OnDisconnect(const std::string& reason);
  void FailInFlightLocked(const std::string& reason, uint32_t browser_instance_filter);

  std::shared_ptr<NavigationRouter> router_;
  std::shared_ptr<IpcClient> client_;
  std::string protected_key_;
  uint32_t request_timeout_ms_;
  std::atomic<bool> running_{false};
  mutable std::mutex mu_;
  std::unordered_map<uint64_t, InFlight> in_flight_;
  std::unordered_set<uint64_t> seen_tickets_;
  std::condition_variable monitor_cv_;
  std::thread connect_thread_;
  std::thread monitor_thread_;
};

} // namespace phase75::ipc
