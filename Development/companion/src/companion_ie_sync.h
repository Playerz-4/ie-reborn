#ifndef IERB_COMPANION_IE_SYNC_H_
#define IERB_COMPANION_IE_SYNC_H_

#include "companion_window.h"
#include "companion_handler.h"
#include <windows.h>
#include <string>
#include <map>

namespace companion {

// Synchronizes a borderless companion window with a genuine IE frame window.
// Uses Win32 polling (timer) only; no hooks, no registry, no injection.
class IESyncController {
 public:
  IESyncController() = default;
  ~IESyncController();

  // Launch IE via COM automation (InternetExplorer.Application). Returns the
  // top-level IEFrame HWND on success, or nullptr on failure.
  static HWND LaunchIE(const std::wstring& url, std::wstring* error_out);

  // Find a visible IEFrame window owned by iexplore.exe. If preferred_pid!=0,
  // prefer windows from that process.
  static HWND FindVisibleIEFrame(DWORD preferred_pid = 0);

  // Attach to an existing IE frame HWND. Returns false if hwnd is invalid.
  bool Attach(HWND ie_frame, CompanionWindow* window);

  // Start/stop periodic sync. Safe to call multiple times.
  void Start(UINT interval_ms = 200);
  void Stop();

  // Force one sync pass (also called by timer).
  void Tick();

  HWND ie_frame() const { return ie_frame_; }
  HWND content_hwnd() const { return content_hwnd_; }
  HWND active_tab_hwnd() const { return active_tab_hwnd_; }
  bool attached() const { return ie_frame_ != nullptr; }

  static std::map<HWND, HWND> EnumerateTabs(HWND ie_frame);
  static HWND FindActiveTab(HWND ie_frame);

 private:
  static void CALLBACK TimerProc(HWND hwnd, UINT msg, UINT_PTR id, DWORD time);
  static HWND FindContentWindow(HWND ie_frame);
  static bool IsOwnProcessWindow(HWND hwnd);
  bool UpdateContentRect();
  void ApplyVisibilityAndPosition();
  void LogState(const char* reason);

  HWND ie_frame_ = nullptr;
  HWND content_hwnd_ = nullptr;
  HWND active_tab_hwnd_ = nullptr;
  CompanionWindow* window_ = nullptr;
  UINT_PTR timer_id_ = 0;
  RECT last_rect_ = {0, 0, 0, 0};
  bool last_visible_ = false;
  bool last_foreground_related_ = false;
  DWORD last_ie_pid_ = 0;
};

}  // namespace companion

#endif  // IERB_COMPANION_IE_SYNC_H_
