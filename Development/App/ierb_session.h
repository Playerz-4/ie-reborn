// IE Reborn - observable session state.
//
// The browser owns its own chrome and its own application layer (navigation,
// tabs, favourites, downloads, extensions, themes).  Chromium is only the
// content engine underneath.  To be able to prove that the browser really
// navigated, really rendered and really executed JavaScript, the application
// layer publishes its state to a small file that a test - or a person - can
// read from outside the process.
//
// The format is one JSON object per file, written atomically enough for a
// reader to see either the previous or the new state, never a half written
// one.
//
// This module is portable (no Windows and no Chromium headers) so that the
// rules can be unit tested.

#pragma once

#include <cstdint>
#include <string>

namespace ierb::session {

// The load state of the active page.
enum class LoadState {
    Idle,      // nothing has been requested yet
    Loading,   // a navigation is in flight
    Complete,  // the document finished loading
    Error      // the navigation failed
};

// Stable, machine readable name of a load state.
const wchar_t* StateName(LoadState state);

// Parses a load state name.  Returns false for an unknown name.
bool ParseState(const std::wstring& name, LoadState* out);

// The result of the Blink/V8 probe that the content engine runs inside the
// rendered page.  The probe is the proof that the content area is a real
// Blink document with a working V8 runtime, and not a placeholder.
struct Probe {
    // True when the probe completed and the values below are trustworthy.
    bool ok = false;
    // The navigator.userAgent reported by the page.
    std::wstring user_agent;
    // The document.readyState reported by the page.
    std::wstring ready_state;
    // The URL scheme of the rendered document ("https", "http", ...).
    std::wstring protocol;
    // True when the user agent identifies a Chromium/Blink build.
    bool blink = false;
    // True when the engine is not Trident (IE) - the project must never fall
    // back to the legacy engine.
    bool not_trident = false;
    // True when CSS Grid is supported - a modern rendering feature that the
    // legacy engine did not have.
    bool modern_css = false;
    // True when ES2015 features (Promise, Symbol) are available.
    bool modern_js = false;
    // True when WebAssembly is available.
    bool webassembly = false;
    // The number of elements in the rendered document.
    int node_count = 0;
};

// The state of the browser as the application layer sees it.
struct State {
    // The URL of the active tab.
    std::wstring url;
    // The document title of the active tab.
    std::wstring title;
    // The load state of the active tab.
    LoadState load_state = LoadState::Idle;
    // The error text when the load state is Error.
    std::wstring error;
    // True when the active page was loaded over an encrypted connection.
    bool secure = false;
    // True when the active tab can go back.
    bool can_go_back = false;
    // True when the active tab can go forward.
    bool can_go_forward = false;
    // The number of open tabs and the index of the active one.
    int tab_count = 0;
    int active_tab = 0;
    // The native handle of the IE11-style frame window.  It lets a test
    // find the window without guessing its class or title.
    uint64_t frame_handle = 0;
    // The number of milliseconds the last navigation took.
    int64_t load_time_ms = 0;
    // The engine that renders the content.
    std::wstring engine;
    // The version of the engine.
    std::wstring engine_version;
    // The Blink/V8 probe result of the active page.
    Probe probe;
    // True when the browser has shut down.  The state of a closed browser
    // is published once, so that a reader can tell a browser that stopped
    // from a browser that never started.
    bool closed = false;
};

// Serialises the state to a single line JSON object.
std::wstring Serialize(const State& state);

// Parses a state produced by Serialize().  Returns false for a malformed
// line or for a line without an "url" field.
bool Deserialize(const std::wstring& line, State* out);

// Writes the state to `path`.  The parent directory is created when it does
// not exist.  Returns false and fills `error` on failure.
bool Write(const std::wstring& path, const State& state, std::wstring* error);

// Reads a state written by Write().  Returns false when the file is missing
// or malformed.
bool Read(const std::wstring& path, State* out, std::wstring* error);

// The default location of the session file.
std::wstring DefaultPath();

} // namespace ierb::session
