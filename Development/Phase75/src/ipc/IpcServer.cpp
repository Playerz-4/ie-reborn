#include "ipc/IpcServer.h"
#include "ipc/NamedPipe.h"
#include <algorithm>

namespace phase75::ipc {

IpcServer::IpcServer(std::string pipe_name, std::string session_key, IpcSecurityPolicy policy)
    : pipe_name_(std::move(pipe_name)), session_key_(std::move(session_key)),
      policy_(std::move(policy)), replay_(policy_.nonce_replay_ttl_ms) {}

IpcServer::~IpcServer() {
  Stop();
  SecureClear(&session_key_);
  SecureClear(&protected_key_);
}

uint64_t IpcServer::NowMs() const {
  return clock_ ? clock_() : GetTickCount64();
}

void IpcServer::BumpUnauthorized() { std::lock_guard<std::mutex> l(mu_); counters_.unauthorized_connections++; }
void IpcServer::BumpFailedHandshake() { std::lock_guard<std::mutex> l(mu_); counters_.failed_handshakes++; }
void IpcServer::BumpReplay() { std::lock_guard<std::mutex> l(mu_); counters_.replay_rejections++; }
void IpcServer::BumpExpired() { std::lock_guard<std::mutex> l(mu_); counters_.expired_rejections++; }
void IpcServer::BumpDuplicate() { std::lock_guard<std::mutex> l(mu_); counters_.duplicate_connections++; }
void IpcServer::BumpAuthenticated() { std::lock_guard<std::mutex> l(mu_); counters_.authenticated_sessions++; }
void IpcServer::BumpProtocol() { std::lock_guard<std::mutex> l(mu_); counters_.protocol_rejections++; }
void IpcServer::BumpNavigation() { std::lock_guard<std::mutex> l(mu_); counters_.navigation_messages++; }
void IpcServer::BumpHeartbeatReceived() { std::lock_guard<std::mutex> l(mu_); counters_.heartbeats_received++; }
void IpcServer::BumpHeartbeatAckSent() { std::lock_guard<std::mutex> l(mu_); counters_.heartbeat_acks_sent++; }

IpcAuthCounters IpcServer::Counters() const {
  std::lock_guard<std::mutex> l(mu_);
  return counters_;
}

std::string IpcServer::LastAcceptErrorForTest() const {
  std::lock_guard<std::mutex> l(mu_);
  return last_accept_error_;
}

std::string IpcServer::LastErrorForTest() const {
  std::lock_guard<std::mutex> l(mu_);
  return last_error_;
}

size_t IpcServer::ActiveSessionsForTest() const {
  std::lock_guard<std::mutex> l(mu_);
  size_t total = 0;
  for (const auto& kv : active_pid_counts_) total += kv.second;
  return total;
}

void IpcServer::SetClockForTest(std::function<uint64_t()> clock) {
  std::lock_guard<std::mutex> l(mu_);
  clock_ = std::move(clock);
}

void IpcServer::TrackAcceptPipe(HANDLE pipe) {
  std::lock_guard<std::mutex> l(mu_);
  accept_pipes_.push_back(pipe);
}
void IpcServer::UntrackAcceptPipe(HANDLE pipe) {
  std::lock_guard<std::mutex> l(mu_);
  accept_pipes_.erase(std::remove(accept_pipes_.begin(), accept_pipes_.end(), pipe), accept_pipes_.end());
}
void IpcServer::TrackSessionPipe(HANDLE pipe) {
  std::lock_guard<std::mutex> l(mu_);
  session_pipes_.push_back(pipe);
}
void IpcServer::UntrackSessionPipe(HANDLE pipe) {
  std::lock_guard<std::mutex> l(mu_);
  session_pipes_.erase(std::remove(session_pipes_.begin(), session_pipes_.end(), pipe), session_pipes_.end());
}

bool IpcServer::Start(Handler* handler) {
  if (running_.load() || !handler || session_key_.size() != kSessionKeySize ||
      !PipeTransport::IsLocalPipeName(pipe_name_)) return false;
  if (!GetCurrentProcessIdentity(&server_identity_) || server_identity_.sid.empty()) return false;
  if (!BuildUserOnlySddl(&user_sddl_)) return false;
  if (!ProtectUserBlob(session_key_, &protected_key_)) return false;
  handler_ = handler;
  running_.store(true);
  try {
    threads_.emplace_back(&IpcServer::AcceptLoop, this);
  } catch (...) {
    running_.store(false);
    SecureClear(&protected_key_);
    return false;
  }
  return true;
}

void IpcServer::Stop() {
  running_.store(false);
  std::vector<HANDLE> cancels;
  {
    std::lock_guard<std::mutex> l(mu_);
    cancels = accept_pipes_;
    cancels.insert(cancels.end(), session_pipes_.begin(), session_pipes_.end());
  }
  for (HANDLE h : cancels) (void)CancelIoEx(h, nullptr);
  // Drain repeatedly: AcceptLoop may still be finishing a spawn that raced
  // with running_=false. No joinable thread may survive into destruction.
  for (;;) {
    std::vector<std::thread> to_join;
    {
      std::lock_guard<std::mutex> l(threads_mu_);
      to_join.swap(threads_);
    }
    if (to_join.empty()) break;
    for (auto& t : to_join) { if (t.joinable()) t.join(); }
  }
}

void IpcServer::AcceptLoop() {
  while (running_.load()) {
    HANDLE pipe = INVALID_HANDLE_VALUE;
    if (!PipeTransport::CreateServerPipe(pipe_name_, user_sddl_, &pipe)) {
      {
        std::lock_guard<std::mutex> l(mu_);
        last_accept_error_ = "create pipe failed gle=" + std::to_string(GetLastError()) +
                             " sddl=" + user_sddl_ + " name=" + pipe_name_;
      }
      return; // cannot create pipe (ACL/policy/network failure); never fall back to insecure ACL
    }
    TrackAcceptPipe(pipe);
    bool timed_out = false;
    const bool connected = PipeTransport::WaitForConnect(pipe, 150, &timed_out);
    UntrackAcceptPipe(pipe);
    if (!running_.load()) {
      PipeTransport::ClosePipe(&pipe);
      break;
    }
    if (!connected) {
      PipeTransport::ClosePipe(&pipe);
      continue;
    }
    bool spawned = false;
    bool stopping = false;
    try {
      std::lock_guard<std::mutex> l(threads_mu_);
      if (!running_.load()) {
        stopping = true;
      } else {
        threads_.emplace_back(&IpcServer::ConnectionLoop, this, pipe);
        spawned = true;
      }
    } catch (...) {
      BumpUnauthorized();
    }
    if (!spawned) {
      PipeTransport::ClosePipe(&pipe);
      if (stopping) break;
    }
  }
}

bool IpcServer::SendFrame(HANDLE pipe, const IpcMessage& msg) {
  std::string frame;
  if (!Serialize(msg, &frame)) return false;
  return PipeTransport::WriteFrame(pipe, frame, policy_.io_timeout_ms);
}

bool IpcServer::ReceiveFrame(HANDLE pipe, uint32_t timeout_ms, IpcMessage* msg, std::string* reason) {
  std::string frame;
  bool timed_out = false;
  if (!PipeTransport::ReadFrame(pipe, &frame, timeout_ms, &timed_out, reason)) return false;
  return Deserialize(frame.data(), frame.size(), msg, reason);
}

bool IpcServer::MarkMessageSeen(uint64_t session_id, uint64_t message_id) {
  std::lock_guard<std::mutex> l(mu_);
  auto& set = seen_message_ids_[session_id];
  if (set.size() >= kMaxSeenMessageIds) return false;
  return set.insert(message_id).second;
}

void IpcServer::ConnectionLoop(HANDLE pipe) {
  TrackSessionPipe(pipe);
  bool registered_pid = false;
  uint32_t client_pid = 0;
  uint64_t session_id = 0;
  ProcessIdentity client;
  std::string session_key_copy = session_key_;

  auto cleanup = [&]() {
    if (handler_ && session_id != 0) handler_->OnSessionClosed(session_id, client);
    if (session_id != 0) replay_.MarkSessionExpired(session_id, NowMs());
    {
      std::lock_guard<std::mutex> l(mu_);
      if (registered_pid) {
        auto it = active_pid_counts_.find(client_pid);
        if (it != active_pid_counts_.end()) {
          if (it->second <= 1) active_pid_counts_.erase(it);
          else --it->second;
        }
      }
      seen_message_ids_.erase(session_id);
    }
    UntrackSessionPipe(pipe);
    PipeTransport::ClosePipe(&pipe);
    SecureClear(&session_key_copy);
  };

  // 1. OS-level client identity (PID, SID, session, executable image).
  if (!GetNamedPipeClientIdentity(pipe, &client)) {
    BumpUnauthorized();
    cleanup();
    return;
  }
  std::string id_reason;
  if (!VerifyClientIdentity(client, server_identity_, policy_.allowed_image_paths,
                            policy_.allowed_pid, &id_reason)) {
    BumpUnauthorized();
    cleanup();
    return;
  }
  client_pid = client.pid;

  // 2. Duplicate connection from same OS client PID while session is active.
  // Never call BumpDuplicate()/cleanup() while holding mu_: both acquire mu_.
  bool duplicate = false;
  {
    std::lock_guard<std::mutex> l(mu_);
    const auto it = active_pid_counts_.find(client_pid);
    const bool already_active = (it != active_pid_counts_.end() && it->second > 0);
    if (policy_.reject_duplicate_pid && already_active) {
      duplicate = true;
    } else {
      active_pid_counts_[client_pid] += 1;
      registered_pid = true;
    }
  }
  if (duplicate) {
    BumpDuplicate();
    cleanup();
    return;
  }

  session_id = NewSessionId();
  const std::string server_nonce = GenerateRandomString(kNonceSize);
  if (server_nonce.size() != kNonceSize) {
    BumpFailedHandshake();
    cleanup();
    return;
  }
  const uint64_t auth_deadline = NowMs() + policy_.auth_timeout_ms;
  SessionInitPayload init_payload{server_nonce, protected_key_};
  std::string packed_init;
  IpcMessage init;
  init.type = MessageType::kSessionInit;
  init.message_id = NewMessageId();
  init.session_id = session_id;
  if (!PackSessionInit(init_payload, &packed_init)) {
    BumpFailedHandshake();
    cleanup();
    return;
  }
  init.payload = packed_init;
  if (!SendFrame(pipe, init)) {
    { std::lock_guard<std::mutex> l(mu_); last_error_ = "send init failed gle=" + std::to_string(GetLastError()); }
    BumpFailedHandshake();
    cleanup();
    return;
  }

  // 3. Receive and verify the nonce/HMAC challenge response.
  IpcMessage auth;
  std::string reason;
  const uint32_t auth_wait = std::max<uint32_t>(100, policy_.auth_timeout_ms);
  const bool got_auth = ReceiveFrame(pipe, auth_wait, &auth, &reason);
  const uint64_t auth_now = NowMs();
  SessionAuthPayload auth_payload;
  std::string expected_hmac;
  bool auth_ok = false;
  if (!got_auth) {
    { std::lock_guard<std::mutex> l(mu_); last_error_ = "recv auth failed: " + reason; }
    if (auth_now >= auth_deadline) BumpExpired();
    else BumpFailedHandshake();
  } else if (auth.type != MessageType::kSessionAuth || auth.session_id != session_id ||
             !IsClientToServerType(auth.type) || !MarkMessageSeen(session_id, auth.message_id)) {
    BumpProtocol();
  } else if (replay_.IsSessionExpired(session_id, auth_now) || auth_now >= auth_deadline) {
    BumpExpired();
  } else if (!UnpackSessionAuth(auth.payload, &auth_payload) ||
             !ComputeClientAuthHmac(session_key_copy, server_nonce, auth_payload.client_nonce,
                                    session_id, client, pipe_name_, &expected_hmac) ||
             !ConstantTimeEqual(expected_hmac, auth_payload.hmac)) {
    BumpFailedHandshake();
  } else if (!replay_.TryConsume(server_nonce, auth_payload.client_nonce, auth_now)) {
    BumpReplay();
  } else {
    auth_ok = true;
  }
  SecureClear(&expected_hmac);
  if (!auth_ok) {
    cleanup();
    return;
  }
  IpcMessage ready;
  ready.type = MessageType::kSessionReady;
  ready.message_id = NewMessageId();
  ready.session_id = session_id;
  if (!SendFrame(pipe, ready)) {
    BumpFailedHandshake();
    cleanup();
    return;
  }
  BumpAuthenticated();
  if (handler_) handler_->OnSessionOpened(session_id, client);

  // 4. Authenticated, validated message loop.
  const uint64_t session_deadline = auth_now + policy_.session_ttl_ms;
  uint64_t last_activity_ms = auth_now;
  while (running_.load()) {
    const uint64_t now = NowMs();
    if (now >= session_deadline) { BumpExpired(); break; }
    const uint64_t idle_left = (last_activity_ms + policy_.idle_timeout_ms > now)
                                   ? (last_activity_ms + policy_.idle_timeout_ms - now) : 0;
    if (idle_left == 0) { BumpExpired(); break; }
    IpcMessage msg;
    reason.clear();
    const uint32_t slice = static_cast<uint32_t>(std::min<uint64_t>(idle_left, 1000));
    bool timed_out = false;
    std::string frame;
    if (!PipeTransport::ReadFrame(pipe, &frame, slice, &timed_out, &reason)) {
      if (timed_out && running_.load()) continue; // poll slice; keep waiting until idle deadline
      { std::lock_guard<std::mutex> l(mu_); last_error_ = "loop recv failed: " + reason; }
      break;
    }
    if (!Deserialize(frame.data(), frame.size(), &msg, &reason)) {
      { std::lock_guard<std::mutex> l(mu_); last_error_ = "loop decode failed: " + reason; }
      BumpProtocol();
      break;
    }
    last_activity_ms = NowMs();
    if (msg.session_id != session_id || !IsClientToServerType(msg.type) ||
        !MarkMessageSeen(session_id, msg.message_id) ||
        replay_.IsSessionExpired(session_id, NowMs())) {
      { std::lock_guard<std::mutex> l(mu_); last_error_ = "loop reject type=" +
          std::to_string(static_cast<int>(msg.type)) + " sid=" + std::to_string(msg.session_id) +
          " expected=" + std::to_string(session_id); }
      BumpProtocol();
      break;
    }
    if (msg.type == MessageType::kSessionTerminate) break;
    if (msg.type == MessageType::kHeartbeat) {
      BumpHeartbeatReceived();
      IpcMessage ack;
      ack.type = MessageType::kHeartbeatAck;
      ack.message_id = msg.message_id;
      ack.session_id = session_id;
      if (!SendFrame(pipe, ack)) {
        { std::lock_guard<std::mutex> l(mu_); last_error_ = "heartbeat ack send failed gle=" + std::to_string(GetLastError()); }
        BumpProtocol();
        break;
      }
      BumpHeartbeatAckSent();
      continue;
    }
    BumpNavigation();
    if (handler_) {
      auto response = handler_->OnMessage(msg, client, session_id);
      if (response.has_value()) {
        // Correlate the reply with the originating request message ID.
        response->message_id = msg.message_id;
        if (!IsServerToClientType(response->type) ||
            response->session_id != session_id || !SendFrame(pipe, *response)) {
          { std::lock_guard<std::mutex> l(mu_); last_error_ = "loop send response failed gle=" +
              std::to_string(GetLastError()); }
          BumpProtocol();
          break;
        }
      }
    }
  }
  cleanup();
}

} // namespace phase75::ipc
