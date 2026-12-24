#pragma once
#include <windows.h>
#include <string>
#include "browser/CefBrowserManager.h"

namespace phase75c {

class StandaloneBrowserWindow {
 public:
  StandaloneBrowserWindow() = default;
  ~StandaloneBrowserWindow();

  bool Create(HINSTANCE instance, int nCmdShow, const std::wstring& title);
  void Show(int nCmdShow);
  void Destroy();
  void RequestClose();
  bool IsOpen() const { return hwnd_ != nullptr && open_; }
  HWND Hwnd() const { return hwnd_; }
  RECT ContentRect() const;
  void SetBrowserManager(phase73e::CefBrowserManager* manager, int browser_id);

 private:
  static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
  LRESULT HandleMessage(UINT msg, WPARAM wp, LPARAM lp);
  void Layout();
  void OnCommand(WPARAM wp);
  void NavigateAddressBar();

  HINSTANCE instance_ = nullptr;
  HWND hwnd_ = nullptr;
  HWND toolbar_ = nullptr;
  HWND address_label_ = nullptr;
  HWND address_edit_ = nullptr;
  HWND search_label_ = nullptr;
  HWND search_edit_ = nullptr;
  HWND tab_strip_ = nullptr;
  HWND content_host_ = nullptr;
  HWND btn_back_ = nullptr;
  HWND btn_forward_ = nullptr;
  HWND btn_refresh_ = nullptr;
  HWND btn_stop_ = nullptr;
  HWND btn_home_ = nullptr;
  HWND btn_favorites_ = nullptr;
  HWND btn_newtab_ = nullptr;
  bool open_ = false;
  phase73e::CefBrowserManager* manager_ = nullptr;
  int browser_id_ = 0;
};

} // namespace phase75c
