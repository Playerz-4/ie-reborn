#pragma once
#include <string>
#include <cstdint>

namespace phase75 {

enum class TicketState { kCreated, kRouted, kCancelled, kCompleted, kFailed };

struct NavigationTicket {
  uint64_t id = 0;
  uint32_t browser_instance = 0;
  std::string url;
  TicketState state = TicketState::kCreated;
  std::string reason;
};

} // namespace phase75
