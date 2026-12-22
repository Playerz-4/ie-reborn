// IE Reborn - the content engine seam.
//
// The IE Reborn application layer must be able to drive a rendering engine
// without knowing anything about that engine.  This interface is that seam.
//
//   * the IE11-style interface and the application layer (tabs, navigation,
//     favourites, downloads, extensions, themes) live in Development/App and
//     in Development/Browser/ierb_frame.cpp;
//   * the Chromium/Blink content engine lives in
//     Development/Browser/ierb_cefengine.cpp and in the CEF host.
//
// The application layer only ever sees opaque tab handles.  Swapping the
// content engine (CEF today) therefore does not touch the interface, the tab
// model or the navigation policy.

#pragma once

#include <cstdint>
#include <string>

namespace ierb::engine {

// An opaque handle to a tab that lives inside the content engine.
//
// The handle is a number and not a pointer on purpose.  A rendering engine
// may hand out several different objects for the same tab - the engine and
// its callbacks do not have to agree on one address - so the handle has to
// be something both sides can derive on their own.  The Chromium adapter
// uses the browser identifier that the engine publishes for every browser.
using TabHandle = uintptr_t;

// The result of a navigation request that the application layer forwards to
// the engine.
enum class NavigateResult {
    Accepted,     // the engine accepted the request
    Rejected,     // the engine refused the request
    NotAvailable  // there is no engine tab for the handle
};

// The interface the application layer uses to talk to a content engine.
class IContentEngine {
public:
    virtual ~IContentEngine() = default;

    // Creates a content tab inside the native view identified by `view` and
    // returns its handle.  `view` is an opaque native window handle that the
    // engine uses as the parent of its rendering surface.  Returns zero when
    // the engine could not create the tab.
    virtual TabHandle CreateTab(uintptr_t view, const std::wstring& url) = 0;

    // Destroys the content tab.  The engine releases its resources; the
    // native view is *not* destroyed by the engine.
    virtual void DestroyTab(TabHandle tab) = 0;

    // Navigates the tab to an absolute URL.
    virtual NavigateResult Navigate(TabHandle tab, const std::wstring& url) = 0;

    // History and load control.
    virtual NavigateResult GoBack(TabHandle tab) = 0;
    virtual NavigateResult GoForward(TabHandle tab) = 0;
    virtual NavigateResult Stop(TabHandle tab) = 0;
    virtual NavigateResult Reload(TabHandle tab) = 0;

    // Sets the zoom level of the tab.  `level` is a percentage (100 == 100%).
    virtual NavigateResult SetZoom(TabHandle tab, int level) = 0;

    // Opens the engine's developer tools for the tab.
    virtual NavigateResult ShowDevTools(TabHandle tab, uintptr_t parent) = 0;

    // Gives the rendering surface the keyboard focus.
    virtual NavigateResult Focus(TabHandle tab) = 0;

    // Resizes the rendering surface of the tab.
    virtual NavigateResult Resize(TabHandle tab, int width, int height) = 0;

    // Runs an engine command ("selectall", "copy", "print", "saveas").
    virtual NavigateResult Execute(TabHandle tab, const std::wstring& command) = 0;

    // Returns the engine version as a human readable string, for example
    // "Chromium 156.0.8078.149".
    virtual std::wstring Version() const = 0;

    // Returns the name of the rendering engine, for example "Chromium (Blink)".
    virtual std::wstring EngineName() const = 0;
};

} // namespace ierb::engine
