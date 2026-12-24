#pragma once
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <windows.h>
#include "ipc/IpcAuth.h"
#include "ipc/IpcIdentity.h"
#include "ipc/IpcProtocol.h"
#include "ipc/NamedPipe.h"

namespace phase75::ipc {

// BHO-side authenticated named-pipe client with background writer/reader threads.
// SendAsync never waits for a host response, keeping the browser UI thread free.
class IpcClient {
 public:
  using ResponseCallback = std::function<void(const IpcMessage&)>;
  using DisconnectCallback = std::function<void(const std::string& reason)>;

  explicit IpcClient(std::string pipe_name,
                     uint32_t connect_timeout_ms = 3000,
                     uint32_t io_timeout_ms = 5000);
  ~IpcClient();

  IpcClient(const IpcClient&) = delete;
  IpcClient& operator=(const IpcClient&) = delete;

  bool Connect(const std::string& protected_key,
               ResponseCallback on_response = {},
               DisconnectCallback on_disconnect = {});
  bool SendAsync(const IpcMessage& msg);
  void Disconnect();

  bool IsConnected() const { return connected_.load(); }
  const std::string& PipeName() const { return pipe_name_; }
  uint64_t SessionId() const { return session_id_; }
  ProcessIdentity SelfIdentityForTest() const { return self_; }
  std::string LastConnectErrorForTest() const { return last_connect_error_; }

  // Test helper: wait for a specific server response message ID.
  bool WaitForResponse(uint64_t message_id, IpcMessage* out, uint32_t timeout_ms);

 private:
  void WriterLoop();
  void ReaderLoop();
  void FailConnection(const std::string& reason);
  void ClosePipeOnly();
  bool SendFrameNow(const IpcMessage& msg);
  bool ReceiveMessage(uint32_t timeout_ms, IpcMessage* msg, std::string* reason);

  std::string pipe_name_;
  uint32_t connect_timeout_ms_;
  uint32_t io_timeout_ms_;
  HANDLE pipe_ = INVALID_HANDLE_VALUE;
  std::string session_key_;
  std::string last_connect_error_;
  ProcessIdentity self_;
  uint64_t session_id_ = 0;
  std::atomic<bool> connected_{false};
  std::atomic<bool> stop_{false};
  std::atomic<bool> disconnect_notified_{false};

  ResponseCallback on_response_;
  DisconnectCallback on_disconnect_;

  std::mutex queue_mu_;
  std::condition_variable queue_cv_;
  std::deque<IpcMessage> out_queue_;

  std::mutex resp_mu_;
  std::condition_variable resp_cv_;
  std::unordered_map<uint64_t, IpcMessage> responses_;

  std::mutex pipe_mu_;
  std::thread writer_thread_;
  std::thread reader_thread_;
};

} // namespace phase75::ipc
