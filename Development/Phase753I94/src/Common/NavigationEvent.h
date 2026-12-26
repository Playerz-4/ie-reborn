#pragma once
#include <cstdint>
#include <string>

namespace ie_reborn::i94 {

struct BrowserIdentity {
  unsigned long hwnd = 0;
  unsigned long pid = 0;
  unsigned long parent_pid = 0;
  std::wstring exe_path;
  std::wstring arch; // x86/x64/unknown
  std::wstring object_key; // canonical identity string
};

struct NavigationEvent {
  std::wstring event_type;
  BrowserIdentity browser;
  std::wstring requested_url;
  std::wstring completed_url;
  std::wstring target_frame;
  long navigation_flags = 0;
  std::wstring timestamp_utc;
  unsigned long long sequence = 0;
  std::wstring source; // DWebBrowserEvents2
  long hresult = 0;
};

} // namespace ie_reborn::i94
