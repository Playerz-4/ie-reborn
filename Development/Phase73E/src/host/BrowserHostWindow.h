#pragma once

#include <windows.h>

#include <functional>
#include <string>

namespace phase73e {

class BrowserHostWindow {
 public:
  using ResizeCallback = std::function<void(int width, int height)>;
  using FocusCallback = std::function<void()>;

  BrowserHostWindow() = default;
  ~BrowserHostWindow();

  BrowserHostWindow(const BrowserHostWindow&) = delete;
  BrowserHostWindow& operator=(const BrowserHostWindow&) = delete;

  bool Create(const std::wstring& title, int width, int height, bool show);
  void Destroy();
  void Show();
  void Hide();
  void SetBounds(int x, int y, int width, int height);
  void Focus();
  bool IsVisible() const;

  HWND hwnd() const { return hwnd_; }
  RECT ClientRect() const;

  void SetResizeCallback(ResizeCallback cb);
  void SetFocusCallback(FocusCallback cb);

 private:
  static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
  void HandleResize();
  void HandleFocus();

  HWND hwnd_ = nullptr;
  ResizeCallback resize_cb_;
  FocusCallback focus_cb_;
};

}  // namespace phase73e
