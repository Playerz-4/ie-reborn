#include "ierb_app.h"

#include "ierb_text.h"

#include <chrono>
#include <cstddef>
#include <cwchar>

namespace ierb::app {
namespace {

int64_t NowMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

// The prefix the probe uses to mark the document title it borrows.  It is
// deliberately unlikely to occur in a real page title.
const wchar_t kProbePrefix[] = L"__IERB_PROBE__";

// The field separator of the probe payload.  The probe replaces every '|' in
// a value with '/', so the payload can be split unambiguously.
const wchar_t kProbeSeparator = L'|';

} // namespace

Application::Application() = default;
Application::~Application() = default;

Application& Application::Instance() {
    static Application instance;
    return instance;
}

void Application::SetEngine(engine::IContentEngine* engine) {
    engine_ = engine;
}

void Application::SetHstsStore(const urlpolicy::HstsStore& store) {
    hsts_ = store;
}

void Application::SetSessionPath(const std::wstring& path) {
    session_path_ = path;
}

urlpolicy::Options Application::PolicyOptions() const {
    urlpolicy::Options options;
    options.hsts = hsts_;
    options.enforce_hsts = true;
    options.upgrade_http = true;
    return options;
}

// ---------------------------------------------------------------------------
// Tabs
// ---------------------------------------------------------------------------

int Application::AddTab(const std::wstring& url, uintptr_t view, bool select) {
    if (tabs_.size() >= 32) return -1;

    const urlpolicy::Decision decision = urlpolicy::Evaluate(url, PolicyOptions());

    Tab tab;
    tab.id = next_id_++;
    tab.view = view;
    tab.url = decision.url;
    tab.insecure = decision.insecure;
    tab.secure = !decision.insecure;
    tab.load_state = session::LoadState::Idle;
    tab.navigation_started_ms = NowMs();

    tabs_.push_back(tab);
    const int index = static_cast<int>(tabs_.size()) - 1;

    if (engine_) {
        // The engine may report the browser before CreateTab returns, so the
        // tab is announced as the one that waits for the handle.
        pending_tab_ = index;
        engine::TabHandle handle = engine_->CreateTab(view, decision.url);
        pending_tab_ = -1;
        if (handle) tabs_[static_cast<size_t>(index)].handle = handle;
    }

    if (select) active_index_ = index;

    return tabs_[static_cast<size_t>(index)].id;
}

bool Application::CloseTab(int id) {
    for (size_t i = 0; i < tabs_.size(); ++i) {
        if (tabs_[i].id != id) continue;
        if (engine_ && tabs_[i].handle) {
            // The engine confirms the close; the tab itself is removed by
            // RemoveByHandle() when that confirmation arrives.  Removing it
            // here would lose the native view that belongs to the tab.
            engine_->DestroyTab(tabs_[i].handle);
            return true;
        }
        RemoveAt(i);
        return true;
    }
    return false;
}

void Application::RemoveAt(size_t index) {
    if (index >= tabs_.size()) return;
    tabs_.erase(tabs_.begin() + static_cast<ptrdiff_t>(index));
    if (tabs_.empty()) {
        active_index_ = 0;
        return;
    }
    if (active_index_ >= static_cast<int>(tabs_.size())) {
        active_index_ = static_cast<int>(tabs_.size()) - 1;
    }
}

bool Application::SelectTab(int id) {
    for (size_t i = 0; i < tabs_.size(); ++i) {
        if (tabs_[i].id != id) continue;
        active_index_ = static_cast<int>(i);
        return true;
    }
    return false;
}

void Application::RemoveByHandle(engine::TabHandle handle) {
    if (!handle) return;
    for (size_t i = 0; i < tabs_.size(); ++i) {
        if (tabs_[i].handle != handle) continue;
        RemoveAt(i);
        return;
    }
}

Tab* Application::Active() {
    if (tabs_.empty()) return nullptr;
    if (active_index_ < 0 || active_index_ >= static_cast<int>(tabs_.size())) {
        active_index_ = 0;
    }
    return &tabs_[static_cast<size_t>(active_index_)];
}

const Tab* Application::Active() const {
    if (tabs_.empty()) return nullptr;
    if (active_index_ < 0 || active_index_ >= static_cast<int>(tabs_.size())) return nullptr;
    return &tabs_[static_cast<size_t>(active_index_)];
}

Tab* Application::Find(int id) {
    for (Tab& tab : tabs_) {
        if (tab.id == id) return &tab;
    }
    return nullptr;
}

Tab* Application::FindByHandle(engine::TabHandle handle) {
    if (!handle) return nullptr;
    for (Tab& tab : tabs_) {
        if (tab.handle == handle) return &tab;
    }
    // The engine reports the creation of a browser, and the start of the
    // load, while it is still creating the browser.  The tab that waits for
    // the handle adopts it, so that no event is lost.
    if (pending_tab_ >= 0 && pending_tab_ < static_cast<int>(tabs_.size())) {
        Tab& tab = tabs_[static_cast<size_t>(pending_tab_)];
        if (!tab.handle) {
            tab.handle = handle;
            return &tab;
        }
    }
    return nullptr;
}

int Application::IdAt(size_t index) const {
    if (index >= tabs_.size()) return -1;
    return tabs_[index].id;
}

// ---------------------------------------------------------------------------
// Navigation
// ---------------------------------------------------------------------------

void Application::NavigateActive(const std::wstring& raw) {
    Tab* tab = Active();
    if (!tab) return;
    Navigate(tab->id, raw);
}

bool Application::Navigate(int id, const std::wstring& raw) {
    Tab* tab = Find(id);
    if (!tab) return false;

    const urlpolicy::Decision decision = urlpolicy::Evaluate(raw, PolicyOptions());
    tab->url = decision.url;
    tab->insecure = decision.insecure;
    tab->secure = !decision.insecure;
    tab->loading = true;
    tab->load_state = session::LoadState::Loading;
    tab->error.clear();
    tab->probe = session::Probe();
    tab->navigation_started_ms = NowMs();

    if (engine_ && tab->handle) {
        engine_->Navigate(tab->handle, decision.url);
    }
    return true;
}

void Application::GoBack(int id) {
    Tab* tab = Find(id);
    if (!tab || !engine_ || !tab->handle) return;
    engine_->GoBack(tab->handle);
}

void Application::GoForward(int id) {
    Tab* tab = Find(id);
    if (!tab || !engine_ || !tab->handle) return;
    engine_->GoForward(tab->handle);
}

void Application::Stop(int id) {
    Tab* tab = Find(id);
    if (!tab || !engine_ || !tab->handle) return;
    engine_->Stop(tab->handle);
}

void Application::Reload(int id) {
    Tab* tab = Find(id);
    if (!tab || !engine_ || !tab->handle) return;
    engine_->Reload(tab->handle);
}

void Application::SetZoom(int id, int level) {
    Tab* tab = Find(id);
    if (!tab || !engine_ || !tab->handle) return;
    engine_->SetZoom(tab->handle, level);
}

void Application::ShowDevTools(int id, uintptr_t parent) {
    Tab* tab = Find(id);
    if (!tab || !engine_ || !tab->handle) return;
    engine_->ShowDevTools(tab->handle, parent);
}

void Application::Execute(int id, const std::wstring& command) {
    Tab* tab = Find(id);
    if (!tab || !engine_ || !tab->handle) return;
    engine_->Execute(tab->handle, command);
}

// ---------------------------------------------------------------------------
// Engine notifications
// ---------------------------------------------------------------------------

void Application::OnBrowserCreated(engine::TabHandle handle, const std::wstring& title) {
    Tab* tab = FindByHandle(handle);
    if (!tab) return;
    tab->title = title;
}

void Application::OnTitleChanged(engine::TabHandle handle, const std::wstring& title) {
    Tab* tab = FindByHandle(handle);
    if (!tab) return;

    // The probe borrows the document title to report back to the browser
    // process.  A borrowed title is never shown to the user.
    if (text::StartsWith(title, kProbePrefix)) {
        session::Probe probe;
        if (ParseProbe(title, &probe)) {
            tab->probe = probe;
        }
        return;
    }

    tab->title = title.empty() ? L"New Tab" : title;
}

void Application::OnLoadStateChanged(engine::TabHandle handle, bool loading,
                                    bool can_go_back, bool can_go_forward) {
    Tab* tab = FindByHandle(handle);
    if (!tab) return;
    tab->loading = loading;
    tab->can_go_back = can_go_back;
    tab->can_go_forward = can_go_forward;
    if (loading) {
        tab->load_state = session::LoadState::Loading;
    } else if (tab->load_state != session::LoadState::Error) {
        // The engine reported that the load has finished.
        tab->load_state = session::LoadState::Complete;
    }
}

void Application::OnLoadError(engine::TabHandle handle, const std::wstring& error) {
    Tab* tab = FindByHandle(handle);
    if (!tab) return;
    tab->loading = false;
    tab->error = error;
    tab->load_state = session::LoadState::Error;
}

void Application::OnLoadEnd(engine::TabHandle handle, const std::wstring& url) {
    Tab* tab = FindByHandle(handle);
    if (!tab) return;
    if (!url.empty()) tab->url = url;
    tab->loading = false;
    if (tab->load_state != session::LoadState::Error) {
        tab->load_state = session::LoadState::Complete;
    }
    if (tab->navigation_started_ms > 0) {
        tab->load_time_ms = NowMs() - tab->navigation_started_ms;
        tab->navigation_started_ms = 0;
    }
}

void Application::OnAddressChanged(engine::TabHandle handle, const std::wstring& url) {
    Tab* tab = FindByHandle(handle);
    if (!tab) return;
    if (!url.empty()) tab->url = url;
}

void Application::OnProbeResult(engine::TabHandle handle, const session::Probe& probe) {
    Tab* tab = FindByHandle(handle);
    if (!tab) return;
    tab->probe = probe;
}

// ---------------------------------------------------------------------------
// Favourites
// ---------------------------------------------------------------------------

void Application::AddFavorite(const std::wstring& name, const std::wstring& url) {
    if (url.empty()) return;
    Favorite favorite;
    favorite.name = name.empty() ? url : name;
    favorite.url = url;
    favorites_.push_back(favorite);
}

void Application::ClearFavorites() {
    favorites_.clear();
}

// ---------------------------------------------------------------------------
// Session publication
// ---------------------------------------------------------------------------

session::State Application::Snapshot() const {
    session::State state;
    state.tab_count = static_cast<int>(tabs_.size());
    state.active_tab = tabs_.empty() ? 0 : active_index_;
    state.frame_handle = static_cast<uint64_t>(frame_handle_);
    state.closed = closed_;

    const Tab* tab = Active();
    if (tab) {
        state.url = tab->url;
        state.title = tab->title;
        state.load_state = tab->load_state;
        state.error = tab->error;
        state.secure = tab->secure && !tab->insecure;
        state.can_go_back = tab->can_go_back;
        state.can_go_forward = tab->can_go_forward;
        state.load_time_ms = tab->load_time_ms;
        state.probe = tab->probe;
    }

    if (engine_) {
        state.engine = engine_->EngineName();
        state.engine_version = engine_->Version();
    }
    return state;
}

bool Application::PublishSession(std::wstring* error) {
    if (session_path_.empty()) return true;  // nothing was requested
    return session::Write(session_path_, Snapshot(), error);
}

void Application::Close() {
    closed_ = true;
    PublishSession(nullptr);
}

// ---------------------------------------------------------------------------
// Extensions
// ---------------------------------------------------------------------------

void Application::SetExtensionPaths(const std::vector<std::wstring>& paths) {
    extensions_ = extensions::Registry::FromPaths(paths);
}

void Application::LoadExtensionRecords(const std::vector<std::wstring>& records) {
    extensions_ = extensions::Registry::Deserialize(records);
}

std::vector<std::wstring> Application::ExtensionRecords() const {
    return extensions_.Serialize();
}

bool Application::AddExtension(const std::wstring& path) {
    if (path.empty()) return false;
    for (const auto& entry : extensions_.All()) {
        if (text::AsciiLower(entry.path) == text::AsciiLower(path)) return false;
    }
    extensions::Registry updated = extensions::Registry::FromPaths({path});
    for (const auto& entry : updated.All()) extensions_.Add(entry);
    return true;
}

bool Application::AddCrxExtension(const std::wstring& package, const std::wstring& destination_root,
                                  std::wstring* error) {
    // The package is unpacked first.  A package that is refused leaves
    // nothing behind, so the registry does not change.
    const extensions::UnpackResult unpacked = extensions::UnpackCrx(package, destination_root);
    if (!unpacked.ok) {
        if (error) *error = unpacked.error;
        return false;
    }

    extensions::Entry entry;
    entry.path = unpacked.directory;
    entry.name = unpacked.name;
    entry.version = unpacked.version;
    entry.kind = extensions::Kind::Unpacked;
    entry.enabled = true;
    extensions_.Add(entry);
    if (error) error->clear();
    return true;
}

bool Application::RemoveExtension(const std::wstring& path) {
    return extensions_.Remove(path);
}

bool Application::SetExtensionEnabled(const std::wstring& path, bool enabled) {
    return extensions_.SetEnabled(path, enabled);
}

// ---------------------------------------------------------------------------
// Themes
// ---------------------------------------------------------------------------

bool Application::ImportTheme(const std::wstring& path, std::wstring* error) {
    theme::Theme imported;
    if (!theme::Import(path, &imported, error)) return false;
    theme_ = imported;
    return true;
}

bool Application::ExportTheme(const std::wstring& path, std::wstring* error) {
    return theme::Export(path, theme_, error);
}

// ---------------------------------------------------------------------------
// The Blink/V8 probe
// ---------------------------------------------------------------------------

const wchar_t* Application::ProbePrefix() {
    return kProbePrefix;
}

bool Application::ParseProbe(const std::wstring& title, session::Probe* out) {
    if (!out) return false;
    if (!text::StartsWith(title, kProbePrefix)) return false;

    std::wstring payload = title.substr(std::wstring(kProbePrefix).size());
    // The payload may start with the separator; drop it so that the first
    // field is the user agent.
    if (!payload.empty() && payload.front() == kProbeSeparator) payload.erase(0, 1);
    const std::vector<std::wstring> fields = text::Split(payload, kProbeSeparator);
    if (fields.size() < 7) return false;

    session::Probe probe;
    probe.user_agent = fields[0];
    probe.ready_state = fields[1];
    probe.modern_css = fields[2] == L"1";
    probe.modern_js = fields[3] == L"1";
    probe.webassembly = fields[4] == L"1";
    probe.node_count = 0;
    if (!fields[5].empty()) {
        wchar_t* end = nullptr;
        const long value = std::wcstol(fields[5].c_str(), &end, 10);
        if (end != fields[5].c_str() && value >= 0) probe.node_count = static_cast<int>(value);
    }
    probe.protocol = fields[6];

    const std::wstring agent = text::AsciiLower(probe.user_agent);
    const bool trident = agent.find(L"trident") != std::wstring::npos ||
                         agent.find(L"msie") != std::wstring::npos;
    const bool chromium = agent.find(L"chrome/") != std::wstring::npos ||
                          agent.find(L"chromium/") != std::wstring::npos;
    probe.blink = chromium && !trident;
    probe.not_trident = !trident;
    probe.ok = true;

    *out = probe;
    return true;
}

std::wstring Application::ProbeScript() {
    // The probe runs inside the rendered document.  It only reads state and
    // reports it back through the document title, which the browser process
    // observes through the engine's title change notification.  The original
    // title is preserved and restored by RestoreTitleScript().
    return
        L"(function(){"
        L"var f=function(v){return String(v===undefined?'':v)"
        L".replace(/[\\u0000-\\u001f]/g,' ').replace(/\\|/g,'/');};"
        L"var payload=[];"
        L"try{payload.push(f(navigator.userAgent));}catch(e){payload.push('');}"
        L"try{payload.push(f(document.readyState));}catch(e){payload.push('');}"
        L"var css=false;try{css=!!(window.CSS&&CSS.supports&&CSS.supports('display','grid'));}"
        L"catch(e){}payload.push(css?'1':'0');"
        L"var js=false;try{js=(typeof Promise!=='undefined')&&(typeof Symbol!=='undefined')"
        L"&&(typeof Map!=='undefined');}catch(e){}payload.push(js?'1':'0');"
        L"var wa=false;try{wa=(typeof WebAssembly!=='undefined');}catch(e){}"
        L"payload.push(wa?'1':'0');"
        L"var nodes=0;try{nodes=document.getElementsByTagName('*').length;}catch(e){}"
        L"payload.push(String(nodes));"
        L"var proto='';try{proto=location.protocol;}catch(e){}payload.push(f(proto));"
        L"try{window.__ierbOriginalTitle=document.title;}catch(e){}"
        L"try{document.title='__IERB_PROBE__'+payload.join('|');}catch(e){}"
        L"})();";
}

} // namespace ierb::app
