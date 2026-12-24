#pragma once
#include <cstdint>
#include <string>

namespace phase75 {

// Phase 7.5.3A: authenticated IPC message contract.
// Transport, OS-level client authentication, nonce handshake and strict validation
// are implemented in src/ipc/. No secrets are embedded in source.
struct NavigationIpcMessage {
  uint64_t ticket_id = 0;
  uint32_t browser_instance_id = 0;
  std::string url;
  std::string status;   // e.g. routed/accepted/completed/rejected/failed
  std::string error;
};

} // namespace phase75