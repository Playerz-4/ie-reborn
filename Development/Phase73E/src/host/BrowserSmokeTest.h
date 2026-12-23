#pragma once

#include <string>

namespace phase73e {

struct BrowserSmokeResult {
  bool ok = false;
  std::string message;
};

// Runs real CEF browser creation smoke test.
// Preconditions: CEF already initialized on this thread, message pumping handled by this function.
// Creates a real host HWND, creates browser instances, loads local test page, verifies callbacks, closes.
BrowserSmokeResult RunBrowserSmokeTest();

}  // namespace phase73e
