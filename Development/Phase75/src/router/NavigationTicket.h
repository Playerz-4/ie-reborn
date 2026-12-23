#pragma once
#include <cstdint>
#include <string>

namespace phase75 {

enum class TicketState { kCreated, kRouted, kCancelled, kCompleted, kFailed, kExpired };

struct NavigationTicket {
  uint64_t id = 0;
  uint32_t browser_instance = 0;
  std::string url;
  TicketState state = TicketState::kCreated;
  std::string reason;
  bool is_top_level = true;
  std::wstring target_frame;
  uint64_t created_tick_ms = 0;
  uint64_t last_seen_tick_ms = 0;
};

} // namespace phase75