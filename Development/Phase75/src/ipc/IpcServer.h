#pragma once
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <unordered_map>
#include <vector>
#include <windows.h>
#include "ipc/IpcAuth.h"
#include "ipc/IpcIdentity.h"
#include "ipc/IpcProtocol.h"

namespace phase75::ipc {

// Host-side authenticated named-pipe server. Performs OS-level client identity
// checks and nonce/HMAC authentication before dispatching any validated message
// to the handler (navigation processing). Independent of genuine IE and CEF.
class IpcServer {
 public:
  class Handler {
   public:
    virtual ~Handler() = default;
    virtual std::optional<IpcMessage> OnMessage(const IpcMessage& msg,
                                                const ProcessIdentity& client,
                                                uint64_t session_id) = 0;
    virtual void OnSessionOpened(uint64_t session_id, const ProcessIdentity& client) {
      (void)session_id; (void)client;
    }
    virtual void OnSessionClosed(uint64_t session_id, const ProcessIdentity& client) {
      (void)session_id; (void)client;
    }
  };

  IpcServer(std::string pipe_name, std::string session_key, IpcSecurityPolicy policy = {});
  ~IpcServer();

  IpcServer(const IpcServer&) = delete;
  IpcServer& operator=(const IpcServer&) = delete;

  bool Start(Handler* handler);
  void Stop();
  bool IsRunning() const { return running_.load(); }
  const std::string& PipeName() const { return pipe_name_; }
  const std::string& ProtectedKeyForTest() const { return protected_key_; }
  const std::string& SessionKeyForTest() const { return session_key_; }
  IpcAuthCounters Counters() const;
  std::string LastAcceptErrorForTest() const;
  std::string LastErrorForTest() const;
  size_t ActiveSessionsForTest() const;
  void SetClockForTest(std::function<uint64_t()> clock);

 private:
  void AcceptLoop();
  void ConnectionLoop(HANDLE pipe);
  bool SendFrame(HANDLE pipe, const IpcMessage& msg);
  bool ReceiveFrame(HANDLE pipe, uint32_t timeout_ms, IpcMessage* msg, std::string* reason);
  bool MarkMessageSeen(uint64_t session_id, uint64_t message_id);
  void TrackAcceptPipe(HANDLE pipe);
  void UntrackAcceptPipe(HANDLE pipe);
  void TrackSessionPipe(HANDLE pipe);
  void UntrackSessionPipe(HANDLE pipe);
  uint64_t NowMs() const;
  void BumpUnauthorized();
  void BumpFailedHandshake();
  void BumpReplay();
  void BumpExpired();
  void BumpDuplicate();
  void BumpAuthenticated();
  void BumpProtocol();
  void BumpNavigation();
  void BumpHeartbeatReceived();
  void BumpHeartbeatAckSent();

  std::string pipe_name_;
  std::string session_key_;
  std::string protected_key_;
  IpcSecurityPolicy policy_;
  Handler* handler_ = nullptr;
  std::atomic<bool> running_{false};
  ProcessIdentity server_identity_;
  std::string user_sddl_;
  std::string last_accept_error_;
  std::string last_error_;
  NonceReplayGuard replay_;
  std::function<uint64_t()> clock_;

  mutable std::mutex mu_;
  std::unordered_map<uint32_t, uint32_t> active_pid_counts_;
  std::unordered_map<uint64_t, std::unordered_set<uint64_t>> seen_message_ids_;
  std::vector<HANDLE> accept_pipes_;
  std::vector<HANDLE> session_pipes_;
  IpcAuthCounters counters_{};
  std::vector<std::thread> threads_;
  std::mutex threads_mu_;
};

} // namespace phase75::ipc
