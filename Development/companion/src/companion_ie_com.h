#ifndef IERB_COMPANION_IE_COM_H_
#define IERB_COMPANION_IE_COM_H_

#include <windows.h>
#include <ole2.h>
#include <ocidl.h>
#include <exdisp.h>
#include <string>
#include <functional>
#include <vector>
#include <map>

namespace companion {

class IEComSink;

// Attaches to a running IE frame via IWebBrowser2 (ShellWindows) and
// intercepts BeforeNavigate2 so navigation can be routed to Chromium.
class IEComController {
 public:
  using NavigateCallback = std::function<void(const std::wstring& url)>;
  enum class Command { Back, Forward, Refresh, Stop };
  using CommandCallback = std::function<void(Command cmd)>;

  IEComController() = default;
  ~IEComController();

  bool AttachToFrame(HWND ie_frame);
  void Refresh();
  // Poll IE browser objects for LocationURL changes (fallback when BeforeNavigate2 misses).
  void PollLocationChanges();
  void Detach();
  void SetNavigateCallback(NavigateCallback cb) { on_navigate_ = std::move(cb); }
  void SetCommandCallback(CommandCallback cb) { on_command_ = std::move(cb); }
  bool SetAddressBarText(const std::wstring& url);
  bool SetFrameTitle(const std::wstring& title);

  IWebBrowser2* browser() const { return browser_; }
  HWND ie_frame() const { return ie_frame_; }
  int advised_count() const { return static_cast<int>(cookies_.size()); }

  void HandleCommand(Command cmd);

 private:
  friend class IEComSink;
  void HandleBeforeNavigate2(const std::wstring& url, bool* cancel);

  HWND ie_frame_ = nullptr;
  IWebBrowser2* browser_ = nullptr; // primary (first) browser
  std::vector<IConnectionPoint*> cps_;
  std::vector<DWORD> cookies_;
  std::vector<IEComSink*> sinks_;
  std::vector<IWebBrowser2*> browsers_;
  std::map<IWebBrowser2*, std::wstring> last_seen_url_;
  std::wstring last_routed_url_;
  NavigateCallback on_navigate_;
  CommandCallback on_command_;
  HWINEVENTHOOK win_event_hook_ = nullptr;
};

}  // namespace companion

#endif  // IERB_COMPANION_IE_COM_H_
