#include "host/BrowserHostLayout.h"

#include <algorithm>

namespace phase73e {

HostLayoutRect BrowserHostLayout::ComputeBrowserBounds(int client_width, int client_height) {
  HostLayoutRect r;
  r.x = 0;
  r.y = 0;
  r.width = std::max(0, client_width);
  r.height = std::max(0, client_height);
  return r;
}

HostLayoutRect BrowserHostLayout::ComputeBrowserBounds(const RECT& client_rect) {
  const int w = static_cast<int>(client_rect.right - client_rect.left);
  const int h = static_cast<int>(client_rect.bottom - client_rect.top);
  return ComputeBrowserBounds(w, h);
}

}  // namespace phase73e
