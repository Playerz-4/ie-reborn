// IE Reborn - the application layer.
//
// This is the part of IE Reborn that is *not* Chromium.
//
//   * the IE11-style interface (Development/Browser/ierb_frame.cpp) is a
//     native Win32 view;
//   * the content engine (Development/Browser/ierb_cefengine.cpp) renders the
//     pages with Blink and V8;
//   * this module owns everything in between: the tab model, the navigation
//     rules, the favourites, the downloads, the extensions, the themes and
//     the observable session state.
//
// The application layer talks to the engine only through
// ierb::engine::IContentEngine, so nothing in this file knows about CEF.
//
// The module is deliberately portable: no Windows headers and no Chromium
// headers.  That keeps the rules unit testable on every platform and makes
// the separation between "the browser" and "the engine" a compile time fact
// rather than a convention.

#pragma once

#include "ierb_engine.h"
#include "ierb_extensions.h"
#include "ierb_session.h"
#include "ierb_theme.h"
#include "ierb_urlpolicy.h"

#include <cstdint>
#include <string>
#include <vector>

namespace ierb::app {

// A favourite (bookmark).  Owned by the application layer - not by the
// engine and not by the Windows shell.
struct Favorite {
    std::wstring name;
    std::wstring url;
};

// A tab.  The application layer owns the tab, the engine owns the rendering
// surface behind `handle`, and the interface owns the native window in
// `view`.
struct Tab {
    // A stable identifier that survives reordering.
    int id = 0;
    // The engine tab, or nullptr when the engine could not create it.
    engine::TabHandle handle = 0;
    // The native child window that hosts the rendering surface.
    uintptr_t view = 0;
    // The URL the tab shows.
    std::wstring url;
    // The document title of the tab.
    std::wstring title = L"New Tab";
    // True while a navigation is in flight.
    bool loading = false;
    // History availability.
    bool can_go_back = false;
    bool can_go_forward = false;
    // True when the current document was delivered over TLS.
    bool secure = true;
    // True when the current document was delivered without encryption.
    bool insecure = false;
    // The load state of the tab.
    session::LoadState load_state = session::LoadState::Idle;
    // The error message of the last failed navigation.
    std::wstring error;
    // The duration of the last completed navigation.
    int64_t load_time_ms = 0;
    // When the current navigation started (milliseconds, monotonic clock).
    int64_t navigation_started_ms = 0;
    // The result of the last Blink/V8 probe of this tab.
    session::Probe probe;
};

// The application layer.
class Application {
public:
    Application();
    ~Application();

    // The single instance used by the browser.
    static Application& Instance();

    // ---------------------------------------------------------------------
    // Engine wiring
    // ---------------------------------------------------------------------

    // Installs the content engine.  The engine is not owned by the
    // application layer.
    void SetEngine(engine::IContentEngine* engine);
    engine::IContentEngine* Engine() const { return engine_; }

    // Installs the persisted HTTP Strict Transport Security policies that the
    // navigation policy consults.
    void SetHstsStore(const urlpolicy::HstsStore& store);

    // The native handle of the IE11-style frame window.  The interface
    // publishes it so that a test can find the window without guessing.
    void SetFrameHandle(uintptr_t handle) { frame_handle_ = handle; }
    uintptr_t FrameHandle() const { return frame_handle_; }

    // The proof of concept mode.  It turns the Blink/V8 probe on, opens the
    // automation channel and adapts the engine to a machine without a
    // desktop (a build agent).
    void SetProofOfConceptMode(bool enabled) { proof_of_concept_ = enabled; }
    bool ProofOfConceptMode() const { return proof_of_concept_; }

    // ---------------------------------------------------------------------
    // Session publication
    // ---------------------------------------------------------------------

    // The file the observable session state is written to.  When it is empty
    // the session state is not published.
    void SetSessionPath(const std::wstring& path);
    const std::wstring& SessionPath() const { return session_path_; }

    // Builds the observable state of the browser.
    session::State Snapshot() const;

    // Writes the observable state to the session file.  Returns false and
    // fills `error` when the file could not be written.
    bool PublishSession(std::wstring* error);

    // True when the browser has shut down.
    bool Closed() const { return closed_; }

    // Marks the browser as closed and publishes the state one last time.
    // A reader can then tell a browser that stopped from a browser that
    // never started.
    void Close();

    // ---------------------------------------------------------------------
    // Tabs
    // ---------------------------------------------------------------------

    // Creates a tab for `url` inside the native view `view` and returns its
    // identifier.  Returns -1 when the tab could not be created.  When
    // `select` is true the new tab becomes the active one.
    int AddTab(const std::wstring& url, uintptr_t view, bool select = true);

    // Closes the tab with the given identifier.
    bool CloseTab(int id);

    // Makes the tab with the given identifier the active one.
    bool SelectTab(int id);

    // Removes every tab that belongs to a closed engine tab.
    void RemoveByHandle(engine::TabHandle handle);

    const std::vector<Tab>& Tabs() const { return tabs_; }
    int ActiveIndex() const { return active_index_; }
    Tab* Active();
    const Tab* Active() const;
    Tab* Find(int id);
    Tab* FindByHandle(engine::TabHandle handle);
    // The identifier of the tab at the given index, or -1.
    int IdAt(size_t index) const;

    // ---------------------------------------------------------------------
    // Navigation
    // ---------------------------------------------------------------------

    // Applies the navigation policy to `raw` and navigates the active tab.
    void NavigateActive(const std::wstring& raw);
    // Applies the navigation policy to `raw` and navigates the given tab.
    bool Navigate(int id, const std::wstring& raw);

    void GoBack(int id);
    void GoForward(int id);
    void Stop(int id);
    void Reload(int id);
    void SetZoom(int id, int level);
    void ShowDevTools(int id, uintptr_t parent);
    void Execute(int id, const std::wstring& command);

    // The navigation policy options that the application layer uses.  The
    // browser refreshes the persisted HSTS store through this hook.
    urlpolicy::Options PolicyOptions() const;

    // ---------------------------------------------------------------------
    // Engine notifications
    // ---------------------------------------------------------------------

    void OnBrowserCreated(engine::TabHandle handle, const std::wstring& title);
    void OnTitleChanged(engine::TabHandle handle, const std::wstring& title);
    void OnLoadStateChanged(engine::TabHandle handle, bool loading,
                            bool can_go_back, bool can_go_forward);
    void OnLoadError(engine::TabHandle handle, const std::wstring& error);
    void OnLoadEnd(engine::TabHandle handle, const std::wstring& url);
    void OnAddressChanged(engine::TabHandle handle, const std::wstring& url);
    void OnProbeResult(engine::TabHandle handle, const session::Probe& probe);

    // ---------------------------------------------------------------------
    // Favourites
    // ---------------------------------------------------------------------

    void AddFavorite(const std::wstring& name, const std::wstring& url);
    void ClearFavorites();
    const std::vector<Favorite>& Favorites() const { return favorites_; }

    // ---------------------------------------------------------------------
    // Extensions
    // ---------------------------------------------------------------------

    // The registry of installed extensions.  The application layer owns it;
    // the content engine only receives the directories it has to load.
    extensions::Registry& Extensions() { return extensions_; }
    const extensions::Registry& Extensions() const { return extensions_; }

    // Builds the registry from a list of installed paths.
    void SetExtensionPaths(const std::vector<std::wstring>& paths);

    // Loads the registry from the persisted records.  A record is one line
    // of the extension file: "enabled|kind|path".  A line that only holds
    // a path is an extension that an older version wrote; it is enabled.
    void LoadExtensionRecords(const std::vector<std::wstring>& records);

    // The records that describe the installed extensions.  They are written
    // to the extension file, so that the installation survives a restart.
    std::vector<std::wstring> ExtensionRecords() const;

    // Adds an unpacked directory or a CRX package.  The function returns
    // false when the extension is already installed.
    bool AddExtension(const std::wstring& path);

    // Adds an extension from a CRX package.  The package is unpacked below
    // the given directory, so that the engine can load it, and the unpacked
    // extension is registered.  The function returns false when the package
    // is refused; the reason is then written to the error.
    bool AddCrxExtension(const std::wstring& package, const std::wstring& destination_root,
                         std::wstring* error);

    // Removes an installed extension.  The function returns false when the
    // extension is not installed.
    bool RemoveExtension(const std::wstring& path);

    // Enables or disables an installed extension.  The function returns
    // false when the extension is not installed.
    bool SetExtensionEnabled(const std::wstring& path, bool enabled);

    // ---------------------------------------------------------------------
    // Themes
    // ---------------------------------------------------------------------

    // The theme that paints the chrome.
    const theme::Theme& Theme() const { return theme_; }
    void SetTheme(const theme::Theme& theme) { theme_ = theme; }

    // Imports a theme from a JSON file.  The theme is only applied when the
    // file could be parsed.
    bool ImportTheme(const std::wstring& path, std::wstring* error);

    // Writes the current theme to a JSON file.
    bool ExportTheme(const std::wstring& path, std::wstring* error);

    // ---------------------------------------------------------------------
    // The Blink/V8 probe protocol
    // ---------------------------------------------------------------------

    // The prefix the probe uses to mark the document title it borrows.
    static const wchar_t* ProbePrefix();

    // Parses a borrowed document title into a probe result.  Returns false
    // when the title does not carry a probe.
    static bool ParseProbe(const std::wstring& title, session::Probe* out);

    // Builds the script that the engine injects into a loaded document.
    static std::wstring ProbeScript();

private:
    // Removes the tab at the given index.
    void RemoveAt(size_t index);

    int next_id_ = 1;
    std::vector<Tab> tabs_;
    int active_index_ = 0;
    std::vector<Favorite> favorites_;
    engine::IContentEngine* engine_ = nullptr;
    std::wstring session_path_;
    urlpolicy::HstsStore hsts_;
    int64_t navigation_started_ms_ = 0;
    theme::Theme theme_;
    extensions::Registry extensions_;
    uintptr_t frame_handle_ = 0;
    // The tab that is waiting for its engine handle.  The engine reports the
    // creation of a browser and the start of the load while it is still
    // creating the browser, so the tab does not know its handle yet.
    int pending_tab_ = -1;
    bool proof_of_concept_ = false;
    bool closed_ = false;
};

} // namespace ierb::app
