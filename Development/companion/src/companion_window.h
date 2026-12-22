#ifndef IERB_COMPANION_WINDOW_H_
#define IERB_COMPANION_WINDOW_H_

#include "include/cef_browser.h"

#include <string>
#include <windows.h>

namespace companion {

// Native Win32 frame hosting a CEF browser as a child window.
// Simple rectangular layout: navigation toolbar, web viewport, status/title bar.
class CompanionWindow {
 public:
  static bool Register();

  bool Create(int nCmdShow, const std::wstring& initial_url);
  // Borderless overlay window (no toolbar/status) used for IE content-area sync.
  bool CreateOverlay(const std::wstring& initial_url);
  void AttachBrowser(CefRefPtr<CefBrowser> browser);
  void SetActiveBrowser(CefRefPtr<CefBrowser> browser);
  void OnBrowserClosed();
  void Close();

  void Navigate(const std::wstring& url);
  void GoBack();
  void GoForward();
  void Reload();
  void StopLoad();

  void SetAddressText(const std::wstring& url);
  void SetTitleText(const std::wstring& title);
  void SetStatusText(const std::wstring& status);
  void SetNavigationState(bool can_go_back, bool can_go_forward);
  void SetOverlayBounds(int width, int height);

  HWND hwnd() const { return hwnd_; }
  CefRefPtr<CefBrowser> active_browser() const { return browser_; }
  bool overlay_mode() const { return overlay_mode_; }
  std::wstring address_text() const;
  std::wstring title_text() const;
  bool can_go_back() const { return can_go_back_; }
  bool can_go_forward() const { return can_go_forward_; }

 private:
  static LRESULT CALLBACK WndProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
  static LRESULT CALLBACK AddressProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);

  LRESULT HandleMessage(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
  void Layout();
  RECT WebBounds() const;
  void UpdateButtonStates();

  HWND hwnd_ = nullptr;
  HWND back_button_ = nullptr;
  HWND forward_button_ = nullptr;
  HWND refresh_button_ = nullptr;
  HWND stop_button_ = nullptr;
  HWND address_edit_ = nullptr;
  HWND go_button_ = nullptr;
  HWND title_static_ = nullptr;
  HWND status_static_ = nullptr;
  HWND address_original_proc_ = nullptr;

  CefRefPtr<CefBrowser> browser_;
  bool can_go_back_ = false;
  bool can_go_forward_ = false;
  bool closing_ = false;
  bool overlay_mode_ = false;
};

}  // namespace companion

#endif  // IERB_COMPANION_WINDOW_H_
