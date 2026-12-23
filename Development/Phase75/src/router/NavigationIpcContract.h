#pragma once
#include <cstdint>
#include <string>

namespace phase75 {

// Phase 7.5.2: integration contract only (NO authenticated IPC transport implemented here).
// Future BHO->host IPC must use restrictive named-pipe ACLs, client PID/SID identity verification,
// nonce/process binding validation, and message validation. Do not claim authenticated IPC until
// those checks are implemented and tested.
struct NavigationIpcMessage {
  uint64_t ticket_id = 0;
  uint32_t browser_instance_id = 0;
  std::string url;
  std::string status;   // e.g. routed/cancelled/failed/completed
  std::string error;
};

} // namespace phase75