// Tests for the IE Reborn application layer (Development/App/ierb_app.*) and
// for the observable session state and the theme import.
//
// The application layer is the part of IE Reborn that is not Chromium.  These
// tests therefore run on every platform and on every commit, without the
// Chromium SDK.

#include "ierb_test.h"

#include <functional>

#include "ierb_app.h"
#include "ierb_engine.h"
#include "ierb_session.h"
#include "ierb_theme.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using ierb::app::Application;
using ierb::app::Tab;
using ierb::session::LoadState;
using ierb::session::Probe;
using ierb::session::State;

namespace {

// A content engine that records what the application layer asked for.
class FakeEngine : public ierb::engine::IContentEngine {
public:
    ierb::engine::TabHandle CreateTab(uintptr_t view, const std::wstring& url) override {
        created.push_back(url);
        views.push_back(view);
        const ierb::engine::TabHandle handle = static_cast<ierb::engine::TabHandle>(
            100 + created.size());
        handles.push_back(handle);
        // The engine may report the browser while it is still creating it.
        if (on_create) on_create(handle);
        return handle;
    }

    void DestroyTab(ierb::engine::TabHandle tab) override { destroyed.push_back(tab); }

    ierb::engine::NavigateResult Navigate(ierb::engine::TabHandle,
                                          const std::wstring& url) override {
        navigated.push_back(url);
        return ierb::engine::NavigateResult::Accepted;
    }

    ierb::engine::NavigateResult GoBack(ierb::engine::TabHandle) override {
        ++back_count;
        return ierb::engine::NavigateResult::Accepted;
    }

    ierb::engine::NavigateResult GoForward(ierb::engine::TabHandle) override {
        ++forward_count;
        return ierb::engine::NavigateResult::Accepted;
    }

    ierb::engine::NavigateResult Stop(ierb::engine::TabHandle) override {
        ++stop_count;
        return ierb::engine::NavigateResult::Accepted;
    }

    ierb::engine::NavigateResult Reload(ierb::engine::TabHandle) override {
        ++reload_count;
        return ierb::engine::NavigateResult::Accepted;
    }

    ierb::engine::NavigateResult SetZoom(ierb::engine::TabHandle, int level) override {
        zoom = level;
        return ierb::engine::NavigateResult::Accepted;
    }

    ierb::engine::NavigateResult ShowDevTools(ierb::engine::TabHandle, uintptr_t) override {
        ++devtools_count;
        return ierb::engine::NavigateResult::Accepted;
    }

    ierb::engine::NavigateResult Focus(ierb::engine::TabHandle) override {
        return ierb::engine::NavigateResult::Accepted;
    }

    ierb::engine::NavigateResult Resize(ierb::engine::TabHandle, int, int) override {
        return ierb::engine::NavigateResult::Accepted;
    }

    ierb::engine::NavigateResult Execute(ierb::engine::TabHandle,
                                         const std::wstring& command) override {
        commands.push_back(command);
        return ierb::engine::NavigateResult::Accepted;
    }

    std::wstring Version() const override { return L"Chromium 156.0.8078.149"; }
    std::wstring EngineName() const override { return L"Chromium (Blink/V8)"; }

    std::vector<std::wstring> created;
    std::vector<uintptr_t> views;
    std::vector<ierb::engine::TabHandle> handles;
    // Called with the new handle while the tab is being created.
    std::function<void(ierb::engine::TabHandle)> on_create;
    std::vector<ierb::engine::TabHandle> destroyed;
    std::vector<std::wstring> navigated;
    std::vector<std::wstring> commands;
    int back_count = 0;
    int forward_count = 0;
    int stop_count = 0;
    int reload_count = 0;
    int devtools_count = 0;
    int zoom = 100;
};

} // namespace

// ---------------------------------------------------------------------------
// Tab model
// ---------------------------------------------------------------------------

TEST(App, NewApplicationHasNoTabs) {
    Application app;
    EXPECT_EQ(app.Tabs().size(), static_cast<size_t>(0));
    EXPECT_TRUE(app.Active() == nullptr);
}

TEST(App, AddTabCreatesAnEngineTab) {
    FakeEngine engine;
    Application app;
    app.SetEngine(&engine);

    const int id = app.AddTab(L"https://example.com", 4242);
    EXPECT_TRUE(id >= 0);
    EXPECT_EQ(app.Tabs().size(), static_cast<size_t>(1));
    EXPECT_EQ(engine.created.size(), static_cast<size_t>(1));
    EXPECT_EQ(engine.created[0], std::wstring(L"https://example.com"));
    EXPECT_EQ(engine.views[0], static_cast<uintptr_t>(4242));

    const Tab* tab = app.Active();
    EXPECT_TRUE(tab != nullptr);
    EXPECT_EQ(tab->url, std::wstring(L"https://example.com"));
    EXPECT_EQ(tab->view, static_cast<uintptr_t>(4242));
}

TEST(App, AddTabAppliesTheHttpsFirstPolicy) {
    FakeEngine engine;
    Application app;
    app.SetEngine(&engine);

    app.AddTab(L"example.com", 1);
    EXPECT_EQ(app.Active()->url, std::wstring(L"https://example.com"));

    app.AddTab(L"http://localhost:8080/", 2);
    EXPECT_EQ(app.Tabs()[1].url, std::wstring(L"http://localhost:8080/"));
    EXPECT_TRUE(app.Tabs()[1].insecure);
}

TEST(App, SelectTabChangesTheActiveTab) {
    FakeEngine engine;
    Application app;
    app.SetEngine(&engine);

    const int first = app.AddTab(L"https://a.example", 1);
    const int second = app.AddTab(L"https://b.example", 2);
    EXPECT_EQ(app.ActiveIndex(), 1);

    EXPECT_TRUE(app.SelectTab(first));
    EXPECT_EQ(app.ActiveIndex(), 0);
    EXPECT_EQ(app.Active()->url, std::wstring(L"https://a.example"));
    EXPECT_TRUE(app.SelectTab(second));
    EXPECT_EQ(app.ActiveIndex(), 1);
}

TEST(App, CloseTabAsksTheEngineToClose) {
    FakeEngine engine;
    Application app;
    app.SetEngine(&engine);

    const int id = app.AddTab(L"https://a.example", 1);
    app.AddTab(L"https://b.example", 2);

    EXPECT_TRUE(app.CloseTab(id));
    // The engine confirms the close; only then the tab disappears.
    EXPECT_EQ(app.Tabs().size(), static_cast<size_t>(2));
    EXPECT_EQ(engine.destroyed.size(), static_cast<size_t>(1));

    app.RemoveByHandle(engine.handles[0]);
    EXPECT_EQ(app.Tabs().size(), static_cast<size_t>(1));
}

TEST(App, RemoveByHandleKeepsTheActiveIndexValid) {
    FakeEngine engine;
    Application app;
    app.SetEngine(&engine);

    app.AddTab(L"https://a.example", 1);
    app.AddTab(L"https://b.example", 2);
    app.AddTab(L"https://c.example", 3);
    EXPECT_EQ(app.ActiveIndex(), 2);

    app.RemoveByHandle(engine.handles[2]);
    EXPECT_EQ(app.Tabs().size(), static_cast<size_t>(2));
    EXPECT_TRUE(app.ActiveIndex() < static_cast<int>(app.Tabs().size()));
}

// ---------------------------------------------------------------------------
// Navigation
// ---------------------------------------------------------------------------

TEST(App, NavigateAppliesThePolicyAndReachesTheEngine) {
    FakeEngine engine;
    Application app;
    app.SetEngine(&engine);
    const int id = app.AddTab(L"https://a.example", 1);

    app.Navigate(id, L"example.org");
    EXPECT_EQ(app.Active()->url, std::wstring(L"https://example.org"));
    EXPECT_EQ(engine.navigated.size(), static_cast<size_t>(1));
    EXPECT_EQ(engine.navigated[0], std::wstring(L"https://example.org"));
    EXPECT_TRUE(app.Active()->loading);
    EXPECT_TRUE(app.Active()->load_state == LoadState::Loading);
}

TEST(App, HistoryCommandsReachTheEngine) {
    FakeEngine engine;
    Application app;
    app.SetEngine(&engine);
    const int id = app.AddTab(L"https://a.example", 1);

    app.GoBack(id);
    app.GoForward(id);
    app.Stop(id);
    app.Reload(id);
    app.SetZoom(id, 150);
    app.ShowDevTools(id, 99);
    app.Execute(id, L"selectall");

    EXPECT_EQ(engine.back_count, 1);
    EXPECT_EQ(engine.forward_count, 1);
    EXPECT_EQ(engine.stop_count, 1);
    EXPECT_EQ(engine.reload_count, 1);
    EXPECT_EQ(engine.zoom, 150);
    EXPECT_EQ(engine.devtools_count, 1);
    EXPECT_EQ(engine.commands.size(), static_cast<size_t>(1));
    EXPECT_EQ(engine.commands[0], std::wstring(L"selectall"));
}

// ---------------------------------------------------------------------------
// Engine notifications
// ---------------------------------------------------------------------------

TEST(App, TitleChangesAreOwnedByTheApplicationLayer) {
    FakeEngine engine;
    Application app;
    app.SetEngine(&engine);
    app.AddTab(L"https://a.example", 1);
    const ierb::engine::TabHandle handle = engine.handles[0];

    app.OnTitleChanged(handle, L"Example Domain");
    EXPECT_EQ(app.Active()->title, std::wstring(L"Example Domain"));
}

TEST(App, LoadStateIsTracked) {
    FakeEngine engine;
    Application app;
    app.SetEngine(&engine);
    app.AddTab(L"https://a.example", 1);
    const ierb::engine::TabHandle handle = engine.handles[0];

    app.OnLoadStateChanged(handle, true, false, false);
    EXPECT_TRUE(app.Active()->load_state == LoadState::Loading);

    app.OnLoadStateChanged(handle, false, true, false);
    EXPECT_TRUE(app.Active()->load_state == LoadState::Complete);
    EXPECT_TRUE(app.Active()->can_go_back);
}

TEST(App, LoadErrorsAreReported) {
    FakeEngine engine;
    Application app;
    app.SetEngine(&engine);
    app.AddTab(L"https://a.example", 1);

    app.OnLoadError(engine.handles[0], L"Error loading https://a.example: failed");
    EXPECT_TRUE(app.Active()->load_state == LoadState::Error);
    EXPECT_TRUE(app.Active()->error.find(L"failed") != std::wstring::npos);
}

// ---------------------------------------------------------------------------
// The Blink/V8 probe
// ---------------------------------------------------------------------------

TEST(App, ProbeTitlesAreParsed) {
    Probe probe;
    const std::wstring title =
        L"__IERB_PROBE__|Mozilla/5.0 (Windows NT 10.0) Chrome/156.0.0.0 Safari/537.36"
        L"|complete|1|1|1|142|https:";
    EXPECT_TRUE(Application::ParseProbe(title, &probe));
    EXPECT_TRUE(probe.ok);
    EXPECT_TRUE(probe.blink);
    EXPECT_TRUE(probe.not_trident);
    EXPECT_TRUE(probe.modern_css);
    EXPECT_TRUE(probe.modern_js);
    EXPECT_TRUE(probe.webassembly);
    EXPECT_EQ(probe.node_count, 142);
    EXPECT_EQ(probe.protocol, std::wstring(L"https:"));
    EXPECT_TRUE(probe.user_agent.find(L"Chrome/156") != std::wstring::npos);
}

TEST(App, ProbeDetectsTheLegacyEngine) {
    Probe probe;
    const std::wstring title =
        L"__IERB_PROBE__|Mozilla/5.0 (Windows NT 10.0; Trident/7.0; rv:11.0) like Gecko"
        L"|complete|0|0|0|3|http:";
    EXPECT_TRUE(Application::ParseProbe(title, &probe));
    EXPECT_FALSE(probe.blink);
    EXPECT_FALSE(probe.not_trident);
    EXPECT_FALSE(probe.modern_css);
}

TEST(App, OrdinaryTitlesAreNotProbes) {
    Probe probe;
    EXPECT_FALSE(Application::ParseProbe(L"Example Domain", &probe));
    EXPECT_FALSE(Application::ParseProbe(L"", &probe));
    // A truncated probe is rejected as well.
    EXPECT_FALSE(Application::ParseProbe(L"__IERB_PROBE__|only|two", &probe));
}

TEST(App, ProbeTitlesAreNotShownToTheUser) {
    FakeEngine engine;
    Application app;
    app.SetEngine(&engine);
    app.AddTab(L"https://a.example", 1);

    app.OnTitleChanged(engine.handles[0], L"__IERB_PROBE__|Chrome/156|complete|1|1|1|9|https:");
    // The borrowed title never replaces the title of the tab.
    EXPECT_EQ(app.Active()->title, std::wstring(L"New Tab"));
    EXPECT_TRUE(app.Active()->probe.ok);
    EXPECT_TRUE(app.Active()->probe.blink);
}

TEST(App, ProbeScriptIsSelfContained) {
    const std::wstring script = Application::ProbeScript();
    EXPECT_TRUE(script.find(L"navigator.userAgent") != std::wstring::npos);
    EXPECT_TRUE(script.find(L"document.readyState") != std::wstring::npos);
    EXPECT_TRUE(script.find(L"__IERB_PROBE__") != std::wstring::npos);
}

// ---------------------------------------------------------------------------
// The observable session state
// ---------------------------------------------------------------------------

TEST(Session, StateRoundTrips) {
    State state;
    state.url = L"https://example.com/";
    state.title = L"Example Domain";
    state.load_state = LoadState::Complete;
    state.secure = true;
    state.can_go_back = true;
    state.tab_count = 3;
    state.active_tab = 1;
    state.load_time_ms = 421;
    state.engine = L"Chromium (Blink/V8)";
    state.engine_version = L"Chromium 156.0.8078.149";
    state.probe.ok = true;
    state.probe.blink = true;
    state.probe.not_trident = true;
    state.probe.modern_css = true;
    state.probe.node_count = 88;

    const std::wstring line = ierb::session::Serialize(state);
    State parsed;
    EXPECT_TRUE(ierb::session::Deserialize(line, &parsed));
    EXPECT_EQ(parsed.url, state.url);
    EXPECT_EQ(parsed.title, state.title);
    EXPECT_TRUE(parsed.load_state == LoadState::Complete);
    EXPECT_TRUE(parsed.secure);
    EXPECT_TRUE(parsed.can_go_back);
    EXPECT_EQ(parsed.tab_count, 3);
    EXPECT_EQ(parsed.active_tab, 1);
    EXPECT_EQ(parsed.load_time_ms, static_cast<int64_t>(421));
    EXPECT_EQ(parsed.engine, state.engine);
    EXPECT_TRUE(parsed.probe.ok);
    EXPECT_TRUE(parsed.probe.blink);
    EXPECT_TRUE(parsed.probe.not_trident);
    EXPECT_TRUE(parsed.probe.modern_css);
    EXPECT_EQ(parsed.probe.node_count, 88);
    EXPECT_FALSE(parsed.closed);
}

TEST(Session, TheClosedStateSurvivesTheRoundTrip) {
    State state;
    state.url = L"https://example.com/";
    state.closed = true;

    State parsed;
    EXPECT_TRUE(ierb::session::Deserialize(ierb::session::Serialize(state), &parsed));
    EXPECT_TRUE(parsed.closed);
}

TEST(Session, TheApplicationPublishesTheClosedState) {
    const std::wstring path = ierb::test::TempPath(L"ierb_session_closed");
    Application& application = Application::Instance();
    application.SetSessionPath(path);
    EXPECT_FALSE(application.Closed());

    application.Close();
    EXPECT_TRUE(application.Closed());

    // The file says that the browser stopped, so that a reader can tell a
    // browser that shut down from a browser that never started.
    State parsed;
    EXPECT_TRUE(ierb::session::Read(path, &parsed, nullptr));
    EXPECT_TRUE(parsed.closed);

    application.SetSessionPath(L"");
}

TEST(Session, MalformedStateIsRejected) {
    State parsed;
    EXPECT_FALSE(ierb::session::Deserialize(L"", &parsed));
    EXPECT_FALSE(ierb::session::Deserialize(L"not json", &parsed));
    EXPECT_FALSE(ierb::session::Deserialize(L"{\"title\":\"no url\"}", &parsed));
}

TEST(Session, StateNamesRoundTrip) {
    LoadState state = LoadState::Idle;
    EXPECT_TRUE(ierb::session::ParseState(L"loading", &state));
    EXPECT_TRUE(state == LoadState::Loading);
    EXPECT_TRUE(ierb::session::ParseState(L"COMPLETE", &state));
    EXPECT_TRUE(state == LoadState::Complete);
    EXPECT_FALSE(ierb::session::ParseState(L"unknown", &state));
}

TEST(Session, StateIsWrittenAndRead) {
    const std::wstring path = ierb::test::TempPath(L"ierb_session");
    State state;
    state.url = L"https://example.com/";
    state.title = L"Example";
    state.load_state = LoadState::Complete;

    std::wstring error;
    EXPECT_TRUE(ierb::session::Write(path, state, &error));

    State read;
    EXPECT_TRUE(ierb::session::Read(path, &read, &error));
    EXPECT_EQ(read.url, state.url);
    EXPECT_EQ(read.title, state.title);
}

TEST(App, SessionSnapshotDescribesTheBrowser) {
    FakeEngine engine;
    Application app;
    app.SetEngine(&engine);
    app.AddTab(L"https://example.com", 1);
    app.OnTitleChanged(engine.handles[0], L"Example Domain");
    app.OnLoadStateChanged(engine.handles[0], false, false, false);

    const State state = app.Snapshot();
    EXPECT_EQ(state.url, std::wstring(L"https://example.com"));
    EXPECT_EQ(state.title, std::wstring(L"Example Domain"));
    EXPECT_EQ(state.tab_count, 1);
    EXPECT_EQ(state.engine, std::wstring(L"Chromium (Blink/V8)"));
    EXPECT_EQ(state.engine_version, std::wstring(L"Chromium 156.0.8078.149"));
    EXPECT_TRUE(state.secure);
}

TEST(App, SessionIsPublishedToTheConfiguredFile) {
    FakeEngine engine;
    Application app;
    app.SetEngine(&engine);
    const std::wstring path = ierb::test::TempPath(L"ierb_published");
    app.SetSessionPath(path);
    app.AddTab(L"https://example.com", 1);

    std::wstring error;
    EXPECT_TRUE(app.PublishSession(&error));

    State read;
    EXPECT_TRUE(ierb::session::Read(path, &read, &error));
    EXPECT_EQ(read.url, std::wstring(L"https://example.com"));
}

// ---------------------------------------------------------------------------
// Favourites
// ---------------------------------------------------------------------------

TEST(App, FavouritesAreOwnedByTheApplicationLayer) {
    Application app;
    app.AddFavorite(L"Example", L"https://example.com");
    app.AddFavorite(L"Local", L"http://localhost:8080");
    EXPECT_EQ(app.Favorites().size(), static_cast<size_t>(2));
    EXPECT_EQ(app.Favorites()[0].name, std::wstring(L"Example"));
    EXPECT_EQ(app.Favorites()[1].url, std::wstring(L"http://localhost:8080"));

    app.ClearFavorites();
    EXPECT_EQ(app.Favorites().size(), static_cast<size_t>(0));
}

// ---------------------------------------------------------------------------
// Themes
// ---------------------------------------------------------------------------

TEST(Theme, ColoursAreParsed) {
    uint32_t color = 0;
    EXPECT_TRUE(ierb::theme::ParseColor(L"#0078D7", &color));
    EXPECT_EQ(color, static_cast<uint32_t>(0x0078D7));
    EXPECT_TRUE(ierb::theme::ParseColor(L"0078d7", &color));
    EXPECT_EQ(color, static_cast<uint32_t>(0x0078D7));
    EXPECT_FALSE(ierb::theme::ParseColor(L"#12345", &color));
    EXPECT_FALSE(ierb::theme::ParseColor(L"not a colour", &color));
}

TEST(Theme, ThemesAreImported) {
    const std::wstring json =
        L"{\"name\":\"IE Reborn Dark\","
        L"\"chrome_background\":\"#1E2A38\","
        L"\"tab_background\":\"#26374B\","
        L"\"tab_active_background\":\"#2E4258\","
        L"\"accent\":\"#4CA6E8\","
        L"\"text\":\"#E6EDF5\","
        L"\"font_family\":\"Segoe UI\","
        L"\"font_size\":10}";

    ierb::theme::Theme theme;
    std::wstring error;
    EXPECT_TRUE(ierb::theme::Parse(json, &theme, &error));
    EXPECT_EQ(theme.name, std::wstring(L"IE Reborn Dark"));
    EXPECT_EQ(theme.chrome_background, static_cast<uint32_t>(0x1E2A38));
    EXPECT_EQ(theme.tab_background, static_cast<uint32_t>(0x26374B));
    EXPECT_EQ(theme.tab_active_background, static_cast<uint32_t>(0x2E4258));
    EXPECT_EQ(theme.accent, static_cast<uint32_t>(0x4CA6E8));
    EXPECT_EQ(theme.text, static_cast<uint32_t>(0xE6EDF5));
    EXPECT_EQ(theme.font_size, 10);
    EXPECT_TRUE(theme.dark);
}

TEST(Theme, InvalidThemesAreRejected) {
    ierb::theme::Theme theme;
    std::wstring error;
    EXPECT_FALSE(ierb::theme::Parse(L"", &theme, &error));
    EXPECT_FALSE(ierb::theme::Parse(L"not json", &theme, &error));
    EXPECT_FALSE(ierb::theme::Parse(L"{\"accent\":\"not a colour\"}", &theme, &error));
}

TEST(Theme, ThemesRoundTripThroughAFile) {
    const std::wstring path = ierb::test::TempPath(L"ierb_theme");
    ierb::theme::Theme theme = ierb::theme::Default();
    theme.name = L"Custom";
    theme.accent = 0x123456;

    std::wstring error;
    EXPECT_TRUE(ierb::theme::Export(path, theme, &error));

    ierb::theme::Theme loaded;
    EXPECT_TRUE(ierb::theme::Import(path, &loaded, &error));
    EXPECT_EQ(loaded.name, std::wstring(L"Custom"));
    EXPECT_EQ(loaded.accent, static_cast<uint32_t>(0x123456));
}

TEST(App, ThemesAreOwnedByTheApplicationLayer) {
    Application app;
    EXPECT_EQ(app.Theme().name, std::wstring(L"Internet Explorer 11"));

    ierb::theme::Theme theme = ierb::theme::Default();
    theme.name = L"Imported";
    app.SetTheme(theme);
    EXPECT_EQ(app.Theme().name, std::wstring(L"Imported"));
}

// ---------------------------------------------------------------------------
// Extensions
// ---------------------------------------------------------------------------

TEST(Extensions, EmptyRegistryHasNoEntries) {
    ierb::extensions::Registry registry;
    EXPECT_EQ(registry.size(), static_cast<size_t>(0));
    EXPECT_TRUE(registry.empty());
    EXPECT_EQ(registry.EnabledPaths().size(), static_cast<size_t>(0));
}

TEST(Extensions, PathsAreRecognised) {
    const std::vector<std::wstring> paths = {
        L"C:\\Users\\test\\AppData\\Local\\IE-Reborn\\Extensions\\demo-1.0",
        L"C:\\Users\\test\\AppData\\Local\\IE-Reborn\\Extensions\\other-2.0"
    };
    const ierb::extensions::Registry registry = ierb::extensions::Registry::FromPaths(paths);
    EXPECT_EQ(registry.size(), static_cast<size_t>(2));
    EXPECT_EQ(registry.EnabledPaths().size(), static_cast<size_t>(2));
    EXPECT_TRUE(registry.All()[0].kind == ierb::extensions::Kind::Unpacked);
    EXPECT_EQ(registry.All()[0].name, std::wstring(L"demo-1.0"));
}

TEST(Extensions, RegistryRoundTrips) {
    ierb::extensions::Registry registry;
    ierb::extensions::Entry entry;
    entry.path = L"C:\\ext\\demo";
    entry.name = L"Demo";
    entry.enabled = false;
    registry.Add(entry);

    const std::vector<std::wstring> lines = registry.Serialize();
    EXPECT_EQ(lines.size(), static_cast<size_t>(1));

    const ierb::extensions::Registry restored = ierb::extensions::Registry::Deserialize(lines);
    EXPECT_EQ(restored.size(), static_cast<size_t>(1));
    EXPECT_FALSE(restored.All()[0].enabled);
    EXPECT_EQ(restored.All()[0].path, std::wstring(L"C:\\ext\\demo"));
    EXPECT_EQ(restored.EnabledPaths().size(), static_cast<size_t>(0));
}

TEST(Extensions, EntriesCanBeRemovedAndToggled) {
    ierb::extensions::Registry registry;
    ierb::extensions::Entry entry;
    entry.path = L"C:\\ext\\demo";
    registry.Add(entry);

    EXPECT_TRUE(registry.SetEnabled(L"C:\\ext\\demo", false));
    EXPECT_EQ(registry.EnabledPaths().size(), static_cast<size_t>(0));
    EXPECT_TRUE(registry.SetEnabled(L"C:\\ext\\demo", true));
    EXPECT_EQ(registry.EnabledPaths().size(), static_cast<size_t>(1));
    EXPECT_TRUE(registry.Remove(L"C:\\ext\\demo"));
    EXPECT_EQ(registry.size(), static_cast<size_t>(0));
}

TEST(Extensions, LegacyRecordsAreReadAsEnabledExtensions) {
    // A file that was written before the extension manager existed only
    // holds the path of every extension.
    const std::vector<std::wstring> lines = {
        L"# One extension per line",
        L"C:\\ext\\demo",
        L"  C:\\ext\\other  "
    };
    const ierb::extensions::Registry registry = ierb::extensions::Registry::Deserialize(lines);
    EXPECT_EQ(registry.size(), static_cast<size_t>(2));
    EXPECT_EQ(registry.EnabledPaths().size(), static_cast<size_t>(2));
    EXPECT_EQ(registry.All()[0].path, std::wstring(L"C:\\ext\\demo"));
    EXPECT_TRUE(registry.All()[0].enabled);
    EXPECT_EQ(registry.All()[1].path, std::wstring(L"C:\\ext\\other"));
}

TEST(Extensions, OnlyUnpackedExtensionsAreHandedToTheEngine) {
    ierb::extensions::Registry registry;
    ierb::extensions::Entry unpacked;
    unpacked.path = L"C:\\ext\\demo";
    unpacked.kind = ierb::extensions::Kind::Unpacked;
    registry.Add(unpacked);

    ierb::extensions::Entry package;
    package.path = L"C:\\ext\\package.crx";
    package.kind = ierb::extensions::Kind::Crx;
    registry.Add(package);

    // The engine loads unpacked directories; a package has to be unpacked
    // first.
    const std::vector<std::wstring> paths = registry.EnabledPaths();
    EXPECT_EQ(paths.size(), static_cast<size_t>(1));
    EXPECT_EQ(paths[0], std::wstring(L"C:\\ext\\demo"));
    EXPECT_EQ(registry.Enabled().size(), static_cast<size_t>(2));
}

TEST(Extensions, TheApplicationKeepsTheInstalledExtensions) {
    ierb::app::Application& application = ierb::app::Application::Instance();

    application.LoadExtensionRecords({
        L"1|dir|C:\\ext\\demo",
        L"0|crx|C:\\ext\\package.crx"
    });
    EXPECT_EQ(application.Extensions().size(), static_cast<size_t>(2));
    EXPECT_EQ(application.Extensions().EnabledPaths().size(), static_cast<size_t>(1));

    // The records are the durable state: they carry the enabled state of
    // every extension.
    const std::vector<std::wstring> records = application.ExtensionRecords();
    EXPECT_EQ(records.size(), static_cast<size_t>(2));
    EXPECT_EQ(records[0], std::wstring(L"1|dir|C:\\ext\\demo"));
    EXPECT_EQ(records[1], std::wstring(L"0|crx|C:\\ext\\package.crx"));

    // The installation survives a restart.
    application.LoadExtensionRecords(records);
    EXPECT_EQ(application.Extensions().size(), static_cast<size_t>(2));
    EXPECT_EQ(application.Extensions().EnabledPaths().size(), static_cast<size_t>(1));

    EXPECT_TRUE(application.SetExtensionEnabled(L"C:\\ext\\package.crx", true));
    // The package is enabled, but the engine only loads unpacked
    // directories.
    EXPECT_EQ(application.Extensions().Enabled().size(), static_cast<size_t>(2));
    EXPECT_EQ(application.Extensions().EnabledPaths().size(), static_cast<size_t>(1));
    EXPECT_TRUE(application.SetExtensionEnabled(L"C:\\ext\\missing", true) == false);

    EXPECT_TRUE(application.RemoveExtension(L"C:\\ext\\demo"));
    EXPECT_EQ(application.Extensions().size(), static_cast<size_t>(1));
    EXPECT_TRUE(application.RemoveExtension(L"C:\\ext\\demo") == false);

    application.LoadExtensionRecords({});
}

TEST(Extensions, InvalidCrxPackagesAreRejected) {
    const std::wstring path = ierb::test::TempPath(L"ierb_broken.crx");
    {
        std::ofstream out(std::filesystem::path(path), std::ios::binary);
        const char bytes[16] = { 'N', 'O', 'P', 'E', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
        out.write(bytes, sizeof(bytes));
    }
    const ierb::extensions::CrxInfo info = ierb::extensions::InspectCrx(path);
    EXPECT_FALSE(info.valid);
    EXPECT_TRUE(info.error.find(L"Cr24") != std::wstring::npos);
}

TEST(Extensions, Crx2PackagesAreInspected) {
    const std::wstring path = ierb::test::TempPath(L"ierb_crx2.crx");
    {
        std::ofstream out(std::filesystem::path(path), std::ios::binary);
        const unsigned char header[16] = {
            'C', 'r', '2', '4',
            2, 0, 0, 0,        // version 2
            4, 0, 0, 0,        // public key length
            4, 0, 0, 0         // signature length
        };
        out.write(reinterpret_cast<const char*>(header), sizeof(header));
        // The public key and the signature follow the header.
        const char filler[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
        out.write(filler, sizeof(filler));
        const char payload[4] = { 'P', 'K', 3, 4 };
        out.write(payload, sizeof(payload));
    }
    const ierb::extensions::CrxInfo info = ierb::extensions::InspectCrx(path);
    EXPECT_TRUE(info.valid);
    EXPECT_EQ(info.version, 2);
    EXPECT_EQ(info.payload_offset, static_cast<uint64_t>(24));
}

TEST(Extensions, Crx3PackagesAreInspected) {
    const std::wstring path = ierb::test::TempPath(L"ierb_crx3.crx");
    {
        std::ofstream out(std::filesystem::path(path), std::ios::binary);
        const unsigned char header[12] = {
            'C', 'r', '2', '4',
            3, 0, 0, 0,        // version 3
            8, 0, 0, 0         // header length
        };
        out.write(reinterpret_cast<const char*>(header), sizeof(header));
        // The signed header follows the fixed part.
        const char filler[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
        out.write(filler, sizeof(filler));
        const char payload[4] = { 'P', 'K', 3, 4 };
        out.write(payload, sizeof(payload));
    }
    const ierb::extensions::CrxInfo info = ierb::extensions::InspectCrx(path);
    EXPECT_TRUE(info.valid);
    EXPECT_EQ(info.version, 3);
    EXPECT_EQ(info.payload_offset, static_cast<uint64_t>(20));
}

TEST(App, TheFrameWindowHandleIsPublished) {
    FakeEngine engine;
    Application app;
    app.SetEngine(&engine);
    app.AddTab(L"https://example.com", 1);

    EXPECT_EQ(app.FrameHandle(), static_cast<uintptr_t>(0));
    app.SetFrameHandle(0x1234ABCD);
    EXPECT_EQ(app.FrameHandle(), static_cast<uintptr_t>(0x1234ABCD));
    EXPECT_EQ(app.Snapshot().frame_handle, static_cast<uint64_t>(0x1234ABCD));

    std::wstring error;
    const std::wstring path = ierb::test::TempPath(L"ierb_frame");
    app.SetSessionPath(path);
    EXPECT_TRUE(app.PublishSession(&error));

    ierb::session::State read;
    EXPECT_TRUE(ierb::session::Read(path, &read, &error));
    EXPECT_EQ(read.frame_handle, static_cast<uint64_t>(0x1234ABCD));
}

TEST(App, ATabAdoptsTheBrowserThatTheEngineReportsWhileItCreatesIt) {
    // The engine reports the browser and the start of the load while it is
    // still creating the browser.  The tab has to adopt the handle, or the
    // application layer loses every event of that load.
    FakeEngine engine;
    Application app;
    app.SetEngine(&engine);
    engine.on_create = [&app](ierb::engine::TabHandle handle) {
        app.OnBrowserCreated(handle, L"New Tab");
        app.OnLoadStateChanged(handle, true, false, false);
    };

    app.AddTab(L"https://example.com", 1);
    const Tab* tab = app.Active();
    EXPECT_TRUE(tab != nullptr);
    EXPECT_EQ(tab->handle, static_cast<ierb::engine::TabHandle>(101));
    EXPECT_EQ(tab->load_state, LoadState::Loading);
    EXPECT_TRUE(tab->loading);
}
