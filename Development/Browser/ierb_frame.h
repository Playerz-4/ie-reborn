#pragma once
#include <windows.h>
#include <string>

namespace ierb::frame {

// Creates the standalone IE11-style window and its first tab.
// Returns NULL on failure. The caller is responsible for running the CEF message loop.
//
// `autoCloseSeconds` closes the window automatically after the given number
// of seconds.  Zero keeps the window open until the user closes it.  The
// proof of concept uses this so that an automated run terminates on its own.
HWND CreateFrame(int nCmdShow, const std::wstring& initialUrl, int autoCloseSeconds = 0);

// Enables the automation channel.
//
// When it is enabled the frame accepts WM_COPYDATA messages that open a new
// tab, navigate the active tab or run a navigation command ("back",
// "forward", "stop", "reload", "select:<index>", "devtools").  The channel
// is used by the proof of concept test to verify the browser from outside
// the process and is off by default.
void EnableAutomation(bool enabled);

// Notifications sent by the CEF host back to the frame (opaque CefBrowser*).
void OnBrowserCreated(void* browser, const std::wstring& title);
void OnTitleChanged(void* browser, const std::wstring& title);
void OnLoadStateChanged(void* browser, bool isLoading, bool canGoBack, bool canGoForward);
void OnLoadEnd(void* browser, const std::wstring& url);
void OnBrowserClosed(void* browser);
void OnFrameClosed();

} // namespace ierb::frame
