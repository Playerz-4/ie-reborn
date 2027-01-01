#pragma once
#include <cstdint>
#include <mutex>
#include <string>
#include <unordered_map>
#include "ipc/IpcCrypto.h"
#include "ipc/IpcIdentity.h"
#include "ipc/IpcProtocol.h"

namespace phase75::ipc {

struct IpcSecurityPolicy {
  uint32_t connect_timeout_ms = 3000;
  uint32_t auth_timeout_ms = 10000;
  uint32_t session_ttl_ms = 300000;
  uint32_t idle_timeout_ms = 60000;
  uint32_t io_timeout_ms = 5000;
  uint32_t nonce_replay_ttl_ms = 600000;
  uint32_t allowed_pid = 0; // 0 = no exact-PID pin
  std::vector<std::string> allowed_image_paths; // empty = any image of the authorized user
  // When true (default), reject a second authenticated session from the same OS
  // client PID. Tests that exercise multiple same-process clients may disable.
  bool reject_duplicate_pid = true;
};

struct IpcAuthCounters {
  uint32_t unauthorized_connections = 0;
  uint32_t failed_handshakes = 0;
  uint32_t replay_rejections = 0;
  uint32_t expired_rejections = 0;
  uint32_t duplicate_connections = 0;
  uint32_t authenticated_sessions = 0;
  uint32_t protocol_rejections = 0;
  uint32_t navigation_messages = 0;
  uint32_t heartbeats_received = 0;
  uint32_t heartbeat_acks_sent = 0;
};

bool ComputeClientAuthHmac(const std::string& session_key,
                           const std::string& server_nonce,
                           const std::string& client_nonce,
                           uint64_t session_id,
                           const ProcessIdentity& client_identity,
                           const std::string& pipe_name,
                           std::string* hmac);

// Bounded, expiring cache of consumed (server_nonce, client_nonce) pairs and
// expired session challenges to reject replayed challenges and old sessions.
class NonceReplayGuard {
 public:
  explicit NonceReplayGuard(uint32_t ttl_ms) : ttl_ms_(ttl_ms) {}
  bool TryConsume(const std::string& server_nonce, const std::string& client_nonce, uint64_t now_ms);
  bool IsSessionExpired(uint64_t session_id, uint64_t now_ms) const;
  void MarkSessionExpired(uint64_t session_id, uint64_t now_ms);
  size_t SizeForTest() const;
 private:
  void PurgeLocked(uint64_t now_ms);
  mutable std::mutex mu_;
  uint64_t ttl_ms_;
  std::unordered_map<std::string, uint64_t> consumed_;
  std::unordered_map<uint64_t, uint64_t> expired_sessions_;
};

} // namespace phase75::ipc
