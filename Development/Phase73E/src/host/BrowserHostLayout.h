#pragma once

#include <windows.h>

namespace phase73e {

struct HostLayoutRect {
  int x = 0;
  int y = 0;
  int width = 0;
  int height = 0;
};

class BrowserHostLayout {
 public:
  // Returns the browser bounds for a host client area. Clamps to >=0.
  static HostLayoutRect ComputeBrowserBounds(int client_width, int client_height);
  static HostLayoutRect ComputeBrowserBounds(const RECT& client_rect);
};

}  // namespace phase73e
