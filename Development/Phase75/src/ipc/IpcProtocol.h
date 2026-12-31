#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include "router/NavigationIpcContract.h"

namespace phase75::ipc {

constexpr uint16_t kProtocolVersion = 1;
constexpr uint32_t kMagic = 0x52304252u; // 'RBOR'
constexpr uint32_t kHeaderSize = 40;
constexpr uint32_t kMaxPayload = 65536;
constexpr size_t kNonceSize = 32;
constexpr size_t kSessionKeySize = 32;
constexpr uint32_t kMaxUrlLength = 8192;
constexpr uint32_t kMaxErrorLength = 4096;
constexpr uint32_t kMaxSeenMessageIds = 4096;

enum class MessageType : uint16_t {
  kSessionInit = 1,
  kSessionAuth = 2,
  kSessionTerminate = 3,
  kNavigationRequest = 4,
  kNavigationAccepted = 5,
  kNavigationRejected = 6,
  kNavigationCompleted = 7,
  kNavigationFailed = 8,
  kBrowserInstance = 9,
  kSessionReady = 10,
  kHeartbeat = 11,
  kHeartbeatAck = 12,
};

// Wire header (little-endian):
// magic(4) version(2) type(2) message_id(8) session_id(8)
// ticket_id(8) browser_instance_id(4) payload_length(4)
struct IpcMessage {
  uint16_t version = kProtocolVersion;
  MessageType type = MessageType::kSessionInit;
  uint64_t message_id = 0;
  uint64_t session_id = 0;
  uint64_t ticket_id = 0;
  uint32_t browser_instance_id = 0;
  std::string payload;
};

struct SessionInitPayload {
  std::string server_nonce;   // kNonceSize bytes
  std::string protected_key;  // DPAPI blob (user-scoped)
};

struct SessionAuthPayload {
  std::string client_nonce;   // kNonceSize bytes
  std::string hmac;           // 32 bytes HMAC-SHA256
};

bool IsClientToServerType(MessageType t);
bool IsServerToClientType(MessageType t);

// Strict UTF-8 validation (rejects overlong encodings, surrogates, >U+10FFFF, truncated sequences).
bool IsValidUtf8(const std::string& s);

// Mirrors NavigationRouter::IsAllowedUrl without duplicating routing decisions.
bool IsValidNavigationUrl(const std::string& url);

// Returns false for unknown/invalid message types, versions, lengths, UTF-8, URLs, IDs.
bool ValidateMessage(const IpcMessage& m, std::string* reason = nullptr);
bool Serialize(const IpcMessage& m, std::string* out);
bool Deserialize(const char* data, size_t len, IpcMessage* out, std::string* reason = nullptr);

bool PackSessionInit(const SessionInitPayload& p, std::string* out);
bool UnpackSessionInit(const std::string& payload, SessionInitPayload* out);
bool PackSessionAuth(const SessionAuthPayload& p, std::string* out);
bool UnpackSessionAuth(const std::string& payload, SessionAuthPayload* out);

// NavigationIpcContract payload codec: length-prefixed UTF-8 fields (url, status, error).
bool EncodeNavigationPayload(const NavigationIpcMessage& m, std::string* out);
bool DecodeNavigationPayload(const std::string& payload, NavigationIpcMessage* out);
bool ToNavigationContract(const IpcMessage& m, NavigationIpcMessage* out);

uint64_t NewMessageId();
uint64_t NewSessionId();

} // namespace phase75::ipc
