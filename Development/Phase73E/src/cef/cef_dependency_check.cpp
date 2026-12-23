// Phase 7.3E.1: CEF dependency integration compile check only.
// Does NOT initialize CEF, does NOT create a browser, does NOT launch renderer.

#include <windows.h>

#include <iostream>

#include "include/cef_version.h"
#include "include/cef_app.h"
#include "include/cef_client.h"
#include "include/cef_sandbox_win.h"

#include "common/phase73e_version.h"

namespace {

void print_versions() {
  std::cout << "IERBORN_CEF_EXPECTED=" << IERBORN_CEF_VERSION_STRING << "\n";
  std::cout << "CEF_VERSION=" << CEF_VERSION << "\n";
  std::cout << "CEF_VERSION_MAJOR=" << CEF_VERSION_MAJOR << "\n";
  std::cout << "CEF_VERSION_MINOR=" << CEF_VERSION_MINOR << "\n";
  std::cout << "CEF_VERSION_PATCH=" << CEF_VERSION_PATCH << "\n";
  std::cout << "CHROME_VERSION_MAJOR=" << CHROME_VERSION_MAJOR << "\n";
  std::cout << "CHROME_VERSION_MINOR=" << CHROME_VERSION_MINOR << "\n";
  std::cout << "CHROME_VERSION_BUILD=" << CHROME_VERSION_BUILD << "\n";
  std::cout << "CHROME_VERSION_PATCH=" << CHROME_VERSION_PATCH << "\n";
}

}  // namespace

int main() {
  print_versions();
  // Compile-time presence check only. No CEF runtime calls.
  std::cout << "phase73e_cef_dependency_check=ok\n";
  return 0;
}
