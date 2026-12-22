#pragma once
#include <windows.h>
#include <string>
#include <cstdint>

namespace ierb::frame {

// Creates the standalone IE11-style window and its first tab.
// Returns NULL on failure. The caller is responsible for running the CEF message loop.
//
// `autoCloseSeconds` closes the window automatically after the given number
// of seconds.  Zero keeps the window open until the user closes it.  The
// proof of concept uses this so that an automated run terminates on its own.
HWND CreateFrame(int nCmdShow, const std::wstring& initialUrl, int autoCloseSeconds = 0);

// Sets the file the automation commands are read from.  The frame polls the
// file, so a test can drive the browser without sending a window message.
void SetCommandFile(const std::wstring& path);

// Enables the automation channel.
//
// When it is enabled the frame accepts WM_COPYDATA messages that open a new
// tab, navigate the active tab or run a navigation command ("back",
// "forward", "stop", "reload", "select:<index>", "devtools").  The channel
// is used by the proof of concept test to verify the browser from outside
// the process and is off by default.
void EnableAutomation(bool enabled);

// Notifications sent by the CEF host back to the frame (opaque CefBrowser*).
void OnBrowserCreated(uintptr_t browser, const std::wstring& title);
void OnTitleChanged(uintptr_t browser, const std::wstring& title);
void OnLoadStateChanged(uintptr_t browser, bool isLoading, bool canGoBack, bool canGoForward);
void OnLoadEnd(uintptr_t browser, const std::wstring& url);
void OnBrowserClosed(uintptr_t browser);
void OnFrameClosed();

} // namespace ierb::frame
