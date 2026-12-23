#pragma once

#include <string>

namespace phase73e {

struct NavigationState {
  int instance_id = 0;
  std::string current_url;
  std::string title;
  bool is_loading = false;
  bool can_go_back = false;
  bool can_go_forward = false;
  std::string last_error;
};

}  // namespace phase73e
