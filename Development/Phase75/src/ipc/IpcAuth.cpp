#include "ipc/IpcAuth.h"
#include <algorithm>

namespace phase75::ipc {

bool ComputeClientAuthHmac(const std::string& session_key,
                           const std::string& server_nonce,
                           const std::string& client_nonce,
                           uint64_t session_id,
                           const ProcessIdentity& client_identity,
                           const std::string& pipe_name,
                           std::string* hmac) {
  if (!hmac || session_key.size() != kSessionKeySize ||
      server_nonce.size() != kNonceSize || client_nonce.size() != kNonceSize ||
      client_identity.pid == 0 || client_identity.sid.empty()) return false;
  std::string transcript = BuildAuthTranscript(
      server_nonce, client_nonce, session_id, client_identity.pid,
      client_identity.session_id, client_identity.sid, pipe_name);
  const bool ok = HmacSha256(session_key, transcript, hmac);
  SecureClear(&transcript);
  return ok && hmac->size() == kNonceSize;
}

bool NonceReplayGuard::TryConsume(const std::string& server_nonce,
                                  const std::string& client_nonce, uint64_t now_ms) {
  std::lock_guard<std::mutex> lock(mu_);
  PurgeLocked(now_ms);
  const std::string key = server_nonce + client_nonce;
  if (consumed_.find(key) != consumed_.end()) return false;
  if (consumed_.size() >= 8192) {
    // Bound memory: evict the oldest entry deterministically.
    auto oldest = std::min_element(consumed_.begin(), consumed_.end(),
                                   [](const auto& a, const auto& b) { return a.second < b.second; });
    consumed_.erase(oldest);
  }
  consumed_[key] = now_ms;
  return true;
}

bool NonceReplayGuard::IsSessionExpired(uint64_t session_id, uint64_t now_ms) const {
  std::lock_guard<std::mutex> lock(mu_);
  auto it = expired_sessions_.find(session_id);
  if (it == expired_sessions_.end()) return false;
  return now_ms < it->second;
}

void NonceReplayGuard::MarkSessionExpired(uint64_t session_id, uint64_t now_ms) {
  std::lock_guard<std::mutex> lock(mu_);
  PurgeLocked(now_ms);
  if (expired_sessions_.size() >= 4096) expired_sessions_.clear();
  expired_sessions_[session_id] = now_ms + ttl_ms_;
}

size_t NonceReplayGuard::SizeForTest() const {
  std::lock_guard<std::mutex> lock(mu_);
  return consumed_.size() + expired_sessions_.size();
}

void NonceReplayGuard::PurgeLocked(uint64_t now_ms) {
  for (auto it = consumed_.begin(); it != consumed_.end();) {
    if (now_ms >= it->second + ttl_ms_) it = consumed_.erase(it);
    else ++it;
  }
  for (auto it = expired_sessions_.begin(); it != expired_sessions_.end();) {
    if (now_ms >= it->second) it = expired_sessions_.erase(it);
    else ++it;
  }
}

} // namespace phase75::ipc
