#pragma once
#include <windows.h>
#include <string>

namespace ierb::frame {

// Creates the standalone IE11-style window and its first tab.
// Returns NULL on failure. The caller is responsible for running the CEF message loop.
HWND CreateFrame(int nCmdShow, const std::wstring& initialUrl);

// Notifications sent by the CEF host back to the frame (opaque CefBrowser*).
void OnBrowserCreated(void* browser, const std::wstring& title);
void OnTitleChanged(void* browser, const std::wstring& title);
void OnLoadStateChanged(void* browser, bool isLoading, bool canGoBack, bool canGoForward);
void OnBrowserClosed(void* browser);
void OnFrameClosed();

} // namespace ierb::frame
