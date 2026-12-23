#include <windows.h>

#include <iostream>

#include "host/BrowserHostLayout.h"

namespace {
int g_failures = 0;
#define EXPECT_TRUE(cond) do { if (!(cond)) { std::cerr << "FAIL: " << __LINE__ << " " << #cond << "\n"; ++g_failures; } } while(0)

void TestLayoutBasic() {
  auto r = phase73e::BrowserHostLayout::ComputeBrowserBounds(800, 600);
  EXPECT_TRUE(r.x == 0 && r.y == 0 && r.width == 800 && r.height == 600);
}

void TestLayoutClampZero() {
  auto r = phase73e::BrowserHostLayout::ComputeBrowserBounds(-1, -5);
  EXPECT_TRUE(r.width == 0 && r.height == 0);
}

void TestLayoutRect() {
  RECT rc{0,0,1024,768};
  auto r = phase73e::BrowserHostLayout::ComputeBrowserBounds(rc);
  EXPECT_TRUE(r.width == 1024 && r.height == 768);
}
}

int main() {
  TestLayoutBasic();
  TestLayoutClampZero();
  TestLayoutRect();
  if (g_failures) { std::cerr << "host_layout_tests: " << g_failures << " failure(s)\n"; return 1; }
  std::cout << "host_layout_tests: PASS\n";
  return 0;
}
