#include "ipc/IpcProtocol.h"
#include <windows.h>
#include <bcrypt.h>
#include <algorithm>
#include <cctype>
#include <cstring>

namespace phase75::ipc {
namespace {

void AppendU16(std::string* out, uint16_t v) {
  out->push_back(static_cast<char>(v & 0xff));
  out->push_back(static_cast<char>((v >> 8) & 0xff));
}
void AppendU32(std::string* out, uint32_t v) {
  for (int i = 0; i < 4; ++i) out->push_back(static_cast<char>((v >> (8 * i)) & 0xff));
}
void AppendU64(std::string* out, uint64_t v) {
  for (int i = 0; i < 8; ++i) out->push_back(static_cast<char>((v >> (8 * i)) & 0xff));
}
bool ReadU16(const char* d, size_t len, size_t* pos, uint16_t* v) {
  if (*pos > len || len - *pos < 2) return false;
  *v = static_cast<uint16_t>(static_cast<unsigned char>(d[*pos]) |
                             (static_cast<unsigned char>(d[*pos + 1]) << 8));
  *pos += 2;
  return true;
}
bool ReadU32(const char* d, size_t len, size_t* pos, uint32_t* v) {
  if (*pos > len || len - *pos < 4) return false;
  uint32_t r = 0;
  for (int i = 0; i < 4; ++i) {
    r |= static_cast<uint32_t>(static_cast<unsigned char>(d[*pos + i])) << (8 * i);
  }
  *pos += 4;
  *v = r;
  return true;
}
bool ReadU64(const char* d, size_t len, size_t* pos, uint64_t* v) {
  if (*pos > len || len - *pos < 8) return false;
  uint64_t r = 0;
  for (int i = 0; i < 8; ++i) {
    r |= static_cast<uint64_t>(static_cast<unsigned char>(d[*pos + i])) << (8 * i);
  }
  *pos += 8;
  *v = r;
  return true;
}
bool IsKnownType(uint16_t t) { return t >= 1 && t <= 12; }
std::string ToLower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}
bool StartsWith(const std::string& s, const std::string& p) {
  return s.size() >= p.size() && s.compare(0, p.size(), p) == 0;
}
uint64_t RandomUint64() {
  uint64_t v = 0;
  if (FAILED(BCryptGenRandom(nullptr, reinterpret_cast<PUCHAR>(&v), sizeof(v),
                             BCRYPT_USE_SYSTEM_PREFERRED_RNG))) {
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    v = static_cast<uint64_t>(c.QuadPart) ^ static_cast<uint64_t>(GetCurrentProcessId()) ^
        static_cast<uint64_t>(GetTickCount64());
  }
  return v == 0 ? 1 : v;
}

} // namespace

bool IsClientToServerType(MessageType t) {
  switch (t) {
    case MessageType::kSessionAuth:
    case MessageType::kSessionTerminate:
    case MessageType::kNavigationRequest:
    case MessageType::kNavigationCompleted:
    case MessageType::kNavigationFailed:
    case MessageType::kBrowserInstance:
    case MessageType::kHeartbeat:
      return true;
    default:
      return false;
  }
}

bool IsServerToClientType(MessageType t) {
  switch (t) {
    case MessageType::kSessionInit:
    case MessageType::kSessionAuth:
    case MessageType::kSessionReady:
    case MessageType::kSessionTerminate:
    case MessageType::kNavigationAccepted:
    case MessageType::kNavigationRejected:
    case MessageType::kNavigationCompleted:
    case MessageType::kNavigationFailed:
    case MessageType::kBrowserInstance:
    case MessageType::kHeartbeatAck:
      return true;
    default:
      return false;
  }
}

bool IsValidUtf8(const std::string& s) {
  const unsigned char* p = reinterpret_cast<const unsigned char*>(s.data());
  const size_t n = s.size();
  size_t i = 0;
  while (i < n) {
    const unsigned char c = p[i];
    if (c <= 0x7f) { i++; continue; }
    size_t extra = 0;
    uint32_t cp = 0;
    if (c >= 0xc2 && c <= 0xdf) { extra = 1; cp = c & 0x1f; }
    else if (c >= 0xe0 && c <= 0xef) { extra = 2; cp = c & 0x0f; }
    else if (c >= 0xf0 && c <= 0xf4) { extra = 3; cp = c & 0x07; }
    else return false;
    if (i + extra >= n) return false;
    for (size_t k = 1; k <= extra; ++k) {
      const unsigned char cc = p[i + k];
      if ((cc & 0xc0) != 0x80) return false;
      cp = (cp << 6) | (cc & 0x3f);
    }
    if (extra == 1 && cp < 0x80) return false;
    if (extra == 2 && (cp < 0x800 || (cp >= 0xd800 && cp <= 0xdfff))) return false;
    if (extra == 3 && (cp < 0x10000 || cp > 0x10ffff)) return false;
    i += extra + 1;
  }
  return true;
}

bool IsValidNavigationUrl(const std::string& url) {
  if (url.empty() || url.size() > kMaxUrlLength || !IsValidUtf8(url)) return false;
  for (unsigned char c : url) { if (c <= 0x20 || c == 0x7f) return false; }
  const std::string l = ToLower(url);
  if (StartsWith(l, "javascript:") || StartsWith(l, "vbscript:") || StartsWith(l, "data:text/html")) return false;
  return StartsWith(l, "http://") || StartsWith(l, "https://") || StartsWith(l, "file://") ||
         StartsWith(l, "about:blank");
}

bool ValidateMessage(const IpcMessage& m, std::string* reason) {
  auto fail = [&](const char* r) { if (reason) *reason = r; return false; };
  if (m.version != kProtocolVersion) return fail("unsupported protocol version");
  if (!IsKnownType(static_cast<uint16_t>(m.type))) return fail("unknown message type");
  if (m.payload.size() > kMaxPayload) return fail("oversized payload");
  if (m.message_id == 0) return fail("invalid message id");
  if (m.session_id == 0) return fail("invalid session id");

  const bool nav = m.type == MessageType::kNavigationRequest ||
                   m.type == MessageType::kNavigationAccepted ||
                   m.type == MessageType::kNavigationRejected ||
                   m.type == MessageType::kNavigationCompleted ||
                   m.type == MessageType::kNavigationFailed;
  if (nav) {
    if (m.ticket_id == 0) return fail("invalid ticket id");
    if (m.browser_instance_id == 0) return fail("invalid browser instance id");
  }
  if (m.type == MessageType::kSessionInit || m.type == MessageType::kSessionReady ||
      m.type == MessageType::kSessionAuth || m.type == MessageType::kSessionTerminate) {
    if (m.ticket_id != 0 || m.browser_instance_id != 0) return fail("unexpected navigation fields");
  }
  if (m.type == MessageType::kSessionReady) {
    if (!m.payload.empty()) return fail("unexpected session ready payload");
    return true;
  }
  if (m.type == MessageType::kSessionInit) {
    // Binary payload: 32-byte nonce + 4-byte length + user-scoped DPAPI blob.
    if (m.payload.size() < kNonceSize + 5 || m.payload.size() > kMaxPayload) {
      return fail("invalid session init payload length");
    }
    return true;
  }
  if (m.type == MessageType::kSessionAuth) {
    // Binary payload: 32-byte client nonce + 32-byte HMAC-SHA256.
    if (m.payload.size() != kNonceSize * 2) return fail("invalid session auth payload length");
    return true;
  }
  if (m.type == MessageType::kBrowserInstance) {
    if (m.ticket_id != 0 || m.payload.size() > 256) return fail("invalid browser instance message");
  }
  if (m.type == MessageType::kHeartbeat || m.type == MessageType::kHeartbeatAck) {
    if (m.ticket_id != 0 || m.browser_instance_id != 0 || !m.payload.empty()) return fail("invalid heartbeat message");
    return true;
  }
  if (m.type == MessageType::kNavigationRequest) {
    if (!IsValidNavigationUrl(m.payload)) return fail("invalid navigation url");
    return true;
  }
  if (m.type == MessageType::kNavigationRejected || m.type == MessageType::kNavigationFailed ||
      m.type == MessageType::kSessionTerminate) {
    if (m.payload.size() > kMaxErrorLength) return fail("error text too long");
  }
  if (!IsValidUtf8(m.payload)) return fail("invalid utf-8");
  return true;
}

bool Serialize(const IpcMessage& m, std::string* out) {
  if (!out) return false;
  std::string reason;
  if (!ValidateMessage(m, &reason)) return false;
  out->clear();
  out->reserve(kHeaderSize + m.payload.size());
  AppendU32(out, kMagic);
  AppendU16(out, m.version);
  AppendU16(out, static_cast<uint16_t>(m.type));
  AppendU64(out, m.message_id);
  AppendU64(out, m.session_id);
  AppendU64(out, m.ticket_id);
  AppendU32(out, m.browser_instance_id);
  AppendU32(out, static_cast<uint32_t>(m.payload.size()));
  out->append(m.payload);
  return true;
}

bool Deserialize(const char* data, size_t len, IpcMessage* out, std::string* reason) {
  if (!out || !data) { if (reason) *reason = "null argument"; return false; }
  if (len < kHeaderSize) { if (reason) *reason = "truncated header"; return false; }
  size_t pos = 0;
  uint32_t magic = 0, payload_len = 0;
  uint16_t type = 0;
  IpcMessage m;
  if (!ReadU32(data, len, &pos, &magic) || magic != kMagic) {
    if (reason) *reason = "bad magic";
    return false;
  }
  if (!ReadU16(data, len, &pos, &m.version)) { if (reason) *reason = "truncated version"; return false; }
  if (!ReadU16(data, len, &pos, &type)) { if (reason) *reason = "truncated type"; return false; }
  m.type = static_cast<MessageType>(type);
  if (!ReadU64(data, len, &pos, &m.message_id) ||
      !ReadU64(data, len, &pos, &m.session_id) ||
      !ReadU64(data, len, &pos, &m.ticket_id) ||
      !ReadU32(data, len, &pos, &m.browser_instance_id) ||
      !ReadU32(data, len, &pos, &payload_len)) {
    if (reason) *reason = "truncated header fields";
    return false;
  }
  if (payload_len > kMaxPayload) { if (reason) *reason = "oversized payload"; return false; }
  if (len != kHeaderSize + payload_len) { if (reason) *reason = "invalid frame length"; return false; }
  m.payload.assign(data + pos, payload_len);
  if (!ValidateMessage(m, reason)) return false;
  *out = std::move(m);
  return true;
}

bool PackSessionInit(const SessionInitPayload& p, std::string* out) {
  if (!out || p.server_nonce.size() != kNonceSize || p.protected_key.empty() ||
      p.protected_key.size() > kMaxPayload - kNonceSize - 4) return false;
  out->clear();
  out->reserve(kNonceSize + 4 + p.protected_key.size());
  out->append(p.server_nonce);
  AppendU32(out, static_cast<uint32_t>(p.protected_key.size()));
  out->append(p.protected_key);
  return true;
}

bool UnpackSessionInit(const std::string& payload, SessionInitPayload* out) {
  if (!out || payload.size() < kNonceSize + 4 || payload.size() > kMaxPayload) return false;
  size_t pos = kNonceSize;
  uint32_t blob_len = 0;
  if (!ReadU32(payload.data(), payload.size(), &pos, &blob_len)) return false;
  if (blob_len == 0 || payload.size() != kNonceSize + 4 + blob_len) return false;
  out->server_nonce = payload.substr(0, kNonceSize);
  out->protected_key = payload.substr(kNonceSize + 4, blob_len);
  return true;
}

bool PackSessionAuth(const SessionAuthPayload& p, std::string* out) {
  if (!out || p.client_nonce.size() != kNonceSize || p.hmac.size() != kNonceSize) return false;
  out->clear();
  out->append(p.client_nonce);
  out->append(p.hmac);
  return true;
}

bool UnpackSessionAuth(const std::string& payload, SessionAuthPayload* out) {
  if (!out || payload.size() != kNonceSize * 2) return false;
  out->client_nonce = payload.substr(0, kNonceSize);
  out->hmac = payload.substr(kNonceSize, kNonceSize);
  return true;
}

bool EncodeNavigationPayload(const NavigationIpcMessage& m, std::string* out) {
  if (!out) return false;
  if (m.url.size() > kMaxUrlLength || m.status.size() > 256 || m.error.size() > kMaxErrorLength) return false;
  if (!IsValidUtf8(m.url) || !IsValidUtf8(m.status) || !IsValidUtf8(m.error)) return false;
  out->clear();
  AppendU32(out, static_cast<uint32_t>(m.url.size()));
  out->append(m.url);
  AppendU32(out, static_cast<uint32_t>(m.status.size()));
  out->append(m.status);
  AppendU32(out, static_cast<uint32_t>(m.error.size()));
  out->append(m.error);
  return out->size() <= kMaxPayload;
}

bool DecodeNavigationPayload(const std::string& payload, NavigationIpcMessage* out) {
  if (!out || payload.size() < 12) return false;
  size_t pos = 0;
  uint32_t url_len = 0, status_len = 0, error_len = 0;
  if (!ReadU32(payload.data(), payload.size(), &pos, &url_len) ||
      url_len > kMaxUrlLength || payload.size() - pos < url_len) return false;
  NavigationIpcMessage m;
  m.url = payload.substr(pos, url_len);
  pos += url_len;
  if (!ReadU32(payload.data(), payload.size(), &pos, &status_len) ||
      status_len > 256 || payload.size() - pos < status_len) return false;
  m.status = payload.substr(pos, status_len);
  pos += status_len;
  if (!ReadU32(payload.data(), payload.size(), &pos, &error_len) ||
      error_len > kMaxErrorLength || payload.size() - pos != error_len) return false;
  m.error = payload.substr(pos, error_len);
  if (!IsValidUtf8(m.url) || !IsValidUtf8(m.status) || !IsValidUtf8(m.error)) return false;
  *out = std::move(m);
  return true;
}

bool ToNavigationContract(const IpcMessage& m, NavigationIpcMessage* out) {
  if (!out) return false;
  if (!DecodeNavigationPayload(m.payload, out)) return false;
  out->ticket_id = m.ticket_id;
  out->browser_instance_id = m.browser_instance_id;
  return true;
}

uint64_t NewMessageId() { return RandomUint64(); }
uint64_t NewSessionId() { return RandomUint64(); }

} // namespace phase75::ipc
