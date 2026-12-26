#include "../src/Common/NavigationEvent.h"
#include <cassert>
#include <iostream>

int main() {
  ie_reborn::i94::BrowserIdentity id;
  id.hwnd = 123;
  id.pid = 456;
  id.arch = L"x64";
  ie_reborn::i94::NavigationEvent ev;
  ev.event_type = L"BeforeNavigate2";
  ev.browser = id;
  ev.requested_url = L"https://example.com";
  ev.sequence = 1;
  assert(ev.browser.pid == 456);
  assert(ev.event_type == L"BeforeNavigate2");
  assert(ev.requested_url.find(L"example.com") != std::wstring::npos);
  std::cout << "Phase753I94ContractsTests: PASS\n";
  return 0;
}
