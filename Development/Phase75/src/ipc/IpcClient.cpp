#include "ipc/IpcClient.h"
#include <algorithm>
#include <chrono>

namespace phase75::ipc {

IpcClient::IpcClient(std::string pipe_name, uint32_t connect_timeout_ms, uint32_t io_timeout_ms)
    : pipe_name_(std::move(pipe_name)), connect_timeout_ms_(connect_timeout_ms),
      io_timeout_ms_(io_timeout_ms) {}

IpcClient::~IpcClient() { Disconnect(); }

void IpcClient::ClosePipeOnly() {
  std::lock_guard<std::mutex> l(pipe_mu_);
  PipeTransport::ClosePipe(&pipe_);
}

void IpcClient::FailConnection(const std::string& reason) {
  bool was_connected = true;
  if (!connected_.compare_exchange_strong(was_connected, false)) return;
  stop_.store(true);
  {
    std::lock_guard<std::mutex> l(pipe_mu_);
    if (pipe_ != INVALID_HANDLE_VALUE) (void)CancelIoEx(pipe_, nullptr);
  }
  queue_cv_.notify_all();
  resp_cv_.notify_all();
  if (!disconnect_notified_.exchange(true) && on_disconnect_) on_disconnect_(reason);
}

bool IpcClient::ReceiveMessage(uint32_t timeout_ms, IpcMessage* msg, std::string* reason) {
  HANDLE h = INVALID_HANDLE_VALUE;
  { std::lock_guard<std::mutex> l(pipe_mu_); h = pipe_; }
  if (h == INVALID_HANDLE_VALUE || stop_.load()) return false;
  std::string frame;
  bool timed_out = false;
  if (!PipeTransport::ReadFrame(h, &frame, timeout_ms, &timed_out, reason)) {
    if (timed_out && reason) *reason = "timeout";
    return false;
  }
  return Deserialize(frame.data(), frame.size(), msg, reason);
}

bool IpcClient::SendFrameNow(const IpcMessage& msg) {
  HANDLE h = INVALID_HANDLE_VALUE;
  { std::lock_guard<std::mutex> l(pipe_mu_); h = pipe_; }
  if (h == INVALID_HANDLE_VALUE) return false;
  std::string frame;
  if (!Serialize(msg, &frame)) return false;
  return PipeTransport::WriteFrame(h, frame, io_timeout_ms_);
}

bool IpcClient::Connect(const std::string& protected_key,
                        ResponseCallback on_response,
                        DisconnectCallback on_disconnect) {
  last_connect_error_.clear();
  if (connected_.load() || protected_key.empty() ||
      !PipeTransport::IsLocalPipeName(pipe_name_) ||
      !GetCurrentProcessIdentity(&self_) || self_.sid.empty()) {
    last_connect_error_ = "precondition";
    return false;
  }
  stop_.store(false);
  disconnect_notified_.store(false);
  on_response_ = std::move(on_response);
  on_disconnect_ = std::move(on_disconnect);
  session_id_ = 0;

  if (!PipeTransport::OpenClientPipe(pipe_name_, connect_timeout_ms_, &pipe_)) {
    last_connect_error_ = "open pipe failed, gle=" + std::to_string(GetLastError());
    ClosePipeOnly();
    return false;
  }

  // 1. Receive server challenge (SessionInit).
  IpcMessage init;
  std::string reason;
  if (!ReceiveMessage(std::max<uint32_t>(io_timeout_ms_, 5000), &init, &reason) ||
      init.type != MessageType::kSessionInit || !IsServerToClientType(init.type) ||
      init.session_id == 0 || init.ticket_id != 0 || init.browser_instance_id != 0) {
    last_connect_error_ = "session init failed: " + reason;
    ClosePipeOnly();
    return false;
  }
  SessionInitPayload init_payload;
  if (!UnpackSessionInit(init.payload, &init_payload)) {
    last_connect_error_ = "unpack init failed";
    ClosePipeOnly();
    return false;
  }
  if (!ConstantTimeEqual(init_payload.protected_key, protected_key)) {
    last_connect_error_ = "protected key mismatch";
    ClosePipeOnly();
    return false;
  }
  if (!UnprotectUserBlob(init_payload.protected_key, &session_key_) ||
      session_key_.size() != kSessionKeySize) {
    last_connect_error_ = "dpapi unprotect failed";
    SecureClear(&session_key_);
    ClosePipeOnly();
    return false;
  }

  // 2. Prove possession of the DPAPI-protected session key via OS-bound HMAC.
  const std::string client_nonce = GenerateRandomString(kNonceSize);
  std::string hmac;
  if (client_nonce.size() != kNonceSize ||
      !ComputeClientAuthHmac(session_key_, init_payload.server_nonce, client_nonce,
                             init.session_id, self_, pipe_name_, &hmac)) {
    SecureClear(&session_key_);
    ClosePipeOnly();
    return false;
  }
  SessionAuthPayload auth_payload{client_nonce, hmac};
  std::string packed_auth;
  IpcMessage auth;
  auth.type = MessageType::kSessionAuth;
  auth.message_id = NewMessageId();
  auth.session_id = init.session_id;
  if (!PackSessionAuth(auth_payload, &packed_auth)) {
    SecureClear(&session_key_);
    ClosePipeOnly();
    return false;
  }
  auth.payload = packed_auth;
  SecureClear(&hmac);
  if (!SendFrameNow(auth)) {
    last_connect_error_ = "send auth failed";
    SecureClear(&session_key_);
    ClosePipeOnly();
    return false;
  }

  // 3. Confirm server accepted the handshake.
  IpcMessage ready;
  if (!ReceiveMessage(std::max<uint32_t>(io_timeout_ms_, 5000), &ready, &reason) ||
      ready.type != MessageType::kSessionReady || ready.session_id != init.session_id) {
    last_connect_error_ = "session ready failed: " + reason;
    SecureClear(&session_key_);
    ClosePipeOnly();
    return false;
  }
  session_id_ = init.session_id;
  connected_.store(true);
  try {
    writer_thread_ = std::thread(&IpcClient::WriterLoop, this);
    reader_thread_ = std::thread(&IpcClient::ReaderLoop, this);
  } catch (...) {
    Disconnect();
    return false;
  }
  return true;
}

void IpcClient::WriterLoop() {
  auto nextHeartbeat = std::chrono::steady_clock::now() + std::chrono::seconds(15);
  while (!stop_.load()) {
    IpcMessage msg;
    bool hasMsg = false;
    {
      std::unique_lock<std::mutex> l(queue_mu_);
      queue_cv_.wait_until(l, nextHeartbeat, [&] { return stop_.load() || !out_queue_.empty(); });
      if (stop_.load()) break;
      if (!out_queue_.empty()) {
        msg = std::move(out_queue_.front());
        out_queue_.pop_front();
        hasMsg = true;
      }
    }
    if (hasMsg) {
      if (!SendFrameNow(msg)) { FailConnection("write failed"); break; }
      // Application traffic was sent; reset idle heartbeat timer.
      nextHeartbeat = std::chrono::steady_clock::now() + std::chrono::seconds(15);
      continue;
    }
    // Idle: send heartbeat to keep server session alive (server idle_timeout_ms=60000).
    IpcMessage hb;
    hb.type = MessageType::kHeartbeat;
    hb.message_id = NewMessageId();
    hb.session_id = session_id_;
    if (!SendFrameNow(hb)) { FailConnection("heartbeat write failed"); break; }
    nextHeartbeat = std::chrono::steady_clock::now() + std::chrono::seconds(15);
  }
}

void IpcClient::ReaderLoop() {
  while (!stop_.load()) {
    IpcMessage msg;
    std::string reason;
    // Poll in 1s slices so Stop()/Disconnect() is responsive even if CancelIoEx
    // cannot interrupt a pending message-mode read on some pipe implementations.
    if (!ReceiveMessage(1000, &msg, &reason)) {
      if (stop_.load()) break;
      if (reason == "timeout") continue;
      FailConnection(reason.empty() ? "pipe disconnected" : reason);
      break;
    }
    if (msg.session_id != session_id_ || !IsServerToClientType(msg.type)) {
      FailConnection("invalid server message");
      break;
    }
    {
      std::lock_guard<std::mutex> l(resp_mu_);
      if (responses_.size() >= 1024) responses_.clear();
      responses_[msg.message_id] = msg;
    }
    resp_cv_.notify_all();
    if (on_response_) on_response_(msg);
  }
}

bool IpcClient::SendAsync(const IpcMessage& msg) {
  if (!connected_.load() || msg.session_id != session_id_ ||
      !IsClientToServerType(msg.type)) return false;
  IpcMessage copy = msg;
  if (copy.message_id == 0) copy.message_id = NewMessageId();
  std::string reason;
  if (!ValidateMessage(copy, &reason)) return false;
  {
    std::lock_guard<std::mutex> l(queue_mu_);
    if (out_queue_.size() >= 256) return false;
    out_queue_.push_back(std::move(copy));
  }
  queue_cv_.notify_one();
  return true;
}

bool IpcClient::WaitForResponse(uint64_t message_id, IpcMessage* out, uint32_t timeout_ms) {
  if (!out || message_id == 0) return false;
  std::unique_lock<std::mutex> l(resp_mu_);
  if (!resp_cv_.wait_for(l, std::chrono::milliseconds(timeout_ms),
                         [&] { return responses_.count(message_id) != 0 || !connected_.load(); })) {
    return false;
  }
  auto it = responses_.find(message_id);
  if (it == responses_.end()) return false;
  *out = it->second;
  return true;
}

void IpcClient::Disconnect() {
  stop_.store(true);
  connected_.store(false);
  {
    std::lock_guard<std::mutex> l(pipe_mu_);
    if (pipe_ != INVALID_HANDLE_VALUE) (void)CancelIoEx(pipe_, nullptr);
  }
  queue_cv_.notify_all();
  resp_cv_.notify_all();
  if (writer_thread_.joinable() && writer_thread_.get_id() != std::this_thread::get_id()) {
    writer_thread_.join();
  }
  if (reader_thread_.joinable() && reader_thread_.get_id() != std::this_thread::get_id()) {
    reader_thread_.join();
  }
  ClosePipeOnly();
  SecureClear(&session_key_);
  {
    std::lock_guard<std::mutex> l(queue_mu_);
    out_queue_.clear();
  }
  {
    std::lock_guard<std::mutex> l(resp_mu_);
    responses_.clear();
  }
  if (!disconnect_notified_.exchange(true) && on_disconnect_) on_disconnect_("disconnected");
}

} // namespace phase75::ipc
