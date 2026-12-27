#include "cef/CefRuntime.h"

#include <windows.h>

#include <cstdio>
#include <filesystem>
#include <iostream>
#include <sstream>

#include "include/cef_app.h"

namespace phase73e {

namespace {

std::string WideToUtf8(const std::wstring& w) {
  if (w.empty()) return {};
  int len = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
  if (len <= 0) return {};
  std::string out(static_cast<size_t>(len), '\0');
  WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), out.data(), len, nullptr, nullptr);
  return out;
}

bool FileExists(const std::wstring& path) {
  if (path.empty()) return false;
  std::error_code ec;
  return std::filesystem::exists(std::filesystem::path(path), ec) && !ec;
}

bool EnsureDir(const std::wstring& path) {
  if (path.empty()) return false;
  std::error_code ec;
  std::filesystem::create_directories(std::filesystem::path(path), ec);
  return !ec;
}

class Phase73EApp : public CefApp {
 public:
  Phase73EApp() = default;

 private:
  IMPLEMENT_REFCOUNTING(Phase73EApp);
  DISALLOW_COPY_AND_ASSIGN(Phase73EApp);
};

void SetCefStringWide(cef_string_t* target, const std::wstring& value) {
  if (!target) return;
  CefString temp(value);
  cef_string_copy(temp.GetStruct()->str, temp.GetStruct()->length, target);
}

}  // namespace

CefRuntime::CefRuntime() = default;

CefRuntime::~CefRuntime() {
  // Do not call CefShutdown here implicitly; lifecycle must be explicit.
}

bool CefRuntime::Configure(const LifecycleConfig& config, std::string* error) {
  if (initialized_) {
    const std::string msg = "duplicate initialization rejected: runtime already initialized";
    sm_.Fail(msg, error);
    return false;
  }
  if (configured_) {
    const std::string msg = "duplicate configuration rejected: runtime already configured";
    if (error) *error = msg;
    return false;
  }
  std::string sm_err;
  if (!sm_.BeginConfigure(&sm_err)) {
    if (error) *error = sm_err;
    return false;
  }

  const std::string validation = ValidateLifecycleConfig(config);
  if (!validation.empty()) {
    sm_.Fail("invalid configuration: " + validation, error);
    return false;
  }

  // Validate subprocess path when explicitly provided.
  if (!config.subprocess_path.empty() && !FileExists(config.subprocess_path)) {
    sm_.Fail("invalid configuration: subprocess executable missing: " + WideToUtf8(config.subprocess_path), error);
    return false;
  }

  config_ = config;
  configured_ = true;
  // Stay in CONFIGURING state? We need to move to "ready to init" - use INITIALIZING only when Initialize called.
  // Keep state as CONFIGURING (configured, awaiting init). That matches our state machine.
  if (error) error->clear();
  return true;
}

namespace {
struct EarlySubprocessState {
  bool checked = false;
  LifecycleResult result;
};
EarlySubprocessState& GetEarlySubprocessState() {
  static EarlySubprocessState s;
  return s;
}

void AppendAscii(char* buf, size_t cap, size_t* off, const wchar_t* src, size_t src_len) {
  for (size_t i = 0; i < src_len && *off + 1 < cap; ++i) {
    const wchar_t ch = src[i];
    buf[(*off)++] = (ch >= 0x20 && ch <= 0x7e) ? static_cast<char>(ch) : '?';
  }
  buf[*off] = '\0';
}

void AppendStr(char* buf, size_t cap, size_t* off, const char* s) {
  while (*s && *off + 1 < cap) buf[(*off)++] = *s++;
  buf[*off] = '\0';
}

const wchar_t* FindTypeArg(const wchar_t* cmd) {
  if (!cmd) return nullptr;
  for (const wchar_t* p = cmd; *p; ++p) {
    if (p[0] == L'-' && p[1] == L'-' && p[2] == L't' && p[3] == L'y' &&
        p[4] == L'p' && p[5] == L'e' && p[6] == L'=') return p;
  }
  return nullptr;
}
} // namespace

void CefRuntime::EmitEarlySubprocessDiag(const char* tag, int exit_code) {
  // Raw Win32 + stack buffers only: no config, crypto, IPC or heap work.
  // Inherits IERBORN_PHASE75C_DIAG_PATH from the browser process so that
  // sandboxed CEF child processes can append verifiable dispatch evidence.
  char buf[4096] = {};
  size_t off = 0;
  const wchar_t* cmd = GetCommandLineW();
  const wchar_t* type_pos = FindTypeArg(cmd);
  const wchar_t* type_end = type_pos;
  if (type_end) {
    while (*type_end && *type_end != L' ' && *type_end != L'"') ++type_end;
  }
  const bool has_type = type_pos != nullptr;
  char prefix[256] = {};
  std::snprintf(prefix, sizeof(prefix),
                "[PHASE75C_DIAG] %s pid=%lu arch=%s has_type_arg=%d type=",
                tag ? tag : "EARLY_DIAG", static_cast<unsigned long>(GetCurrentProcessId()),
                sizeof(void*) == 8 ? "x64" : "x86", has_type ? 1 : 0);
  AppendStr(buf, sizeof(buf), &off, prefix);
  if (has_type) AppendAscii(buf, sizeof(buf), &off, type_pos, static_cast<size_t>(type_end - type_pos));
  else AppendStr(buf, sizeof(buf), &off, "(none)");
  char middle[128] = {};
  std::snprintf(middle, sizeof(middle), " exit_code=%d exe=", exit_code);
  AppendStr(buf, sizeof(buf), &off, middle);
  wchar_t exe[MAX_PATH] = {};
  const DWORD exe_len = GetModuleFileNameW(nullptr, exe, MAX_PATH);
  AppendAscii(buf, sizeof(buf), &off, exe, exe_len < MAX_PATH ? exe_len : 0);
  AppendStr(buf, sizeof(buf), &off, " cmdline=");
  if (cmd) {
    size_t len = 0;
    while (cmd[len] && len < 2048) ++len;
    AppendAscii(buf, sizeof(buf), &off, cmd, len);
  }
  AppendStr(buf, sizeof(buf), &off, "\n");

  const DWORD bytes = static_cast<DWORD>(off);
  HANDLE err = GetStdHandle(STD_ERROR_HANDLE);
  if (err && err != INVALID_HANDLE_VALUE) {
    DWORD written = 0;
    (void)WriteFile(err, buf, bytes, &written, nullptr);
  }
  wchar_t path[MAX_PATH] = {};
  const DWORD path_len = GetEnvironmentVariableW(L"IERBORN_PHASE75C_DIAG_PATH", path, MAX_PATH);
  if (path_len > 0 && path_len < MAX_PATH) {
    HANDLE file = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
      (void)SetFilePointer(file, 0, nullptr, FILE_END);
      DWORD written = 0;
      (void)WriteFile(file, buf, bytes, &written, nullptr);
      (void)CloseHandle(file);
    }
  }
}

LifecycleResult CefRuntime::EarlyExecuteSubprocessIfNeeded(void* sandbox_info) {
  auto& st = GetEarlySubprocessState();
  if (st.checked) {
    // Already checked in this process. Never call CefExecuteProcess twice.
    return st.result;
  }
  LifecycleResult r;
  if (!sandbox_info) {
    EmitEarlySubprocessDiag("EARLY_SUBPROCESS_FAIL_SANDBOX_NULL", -1);
    r.ok = false;
    r.message = "sandbox_info is null (sandbox must remain enabled)";
    st.checked = true;
    st.result = r;
    return r;
  }

  // CEF bootstrap contract: call CefExecuteProcess as early as possible.
  // Do not perform application config/crypto/runtime setup before this point.
  EmitEarlySubprocessDiag("EARLY_SUBPROCESS_ENTRY", -1);
  CefMainArgs main_args(GetModuleHandleW(nullptr));
  CefRefPtr<CefApp> app(new Phase73EApp());
  const int exit_code = CefExecuteProcess(main_args, app, sandbox_info);
  EmitEarlySubprocessDiag("EARLY_SUBPROCESS_RETURN", exit_code);

  // Diagnostics AFTER subprocess dispatch (subprocesses will have exited above
  // when exit_code >= 0, except we still return the code; keep this minimal).
  const wchar_t* cmdline = GetCommandLineW();
  const std::wstring cmd = cmdline ? cmdline : L"";
  const bool has_type_arg = (cmd.find(L"--type=") != std::wstring::npos);
  std::wstring type_value = L"(none)";
  if (has_type_arg) {
    const size_t pos = cmd.find(L"--type=");
    size_t end = cmd.find(L' ', pos);
    if (end == std::wstring::npos) end = cmd.size();
    type_value = cmd.substr(pos, end - pos);
  }
  std::wcerr << L"[PHASE75C_DIAG] CefExecuteProcess_DONE exit_code=" << exit_code
             << L" has_type_arg=" << (has_type_arg ? 1 : 0)
             << L" type=" << type_value << std::endl;
  if (exit_code >= 0) {
    r.ok = true;
    r.cef_exit_code = exit_code;
    r.message = "subprocess exited";
    st.checked = true;
    st.result = r;
    return r;
  }

  // exit_code < 0 means browser process.
  if (has_type_arg) {
    r.ok = false;
    r.cef_exit_code = -1;
    r.message = "CefExecuteProcess returned browser-process for subprocess command line (--type present); refusing to continue to prevent subprocess fork storm";
    st.checked = true;
    st.result = r;
    return r;
  }
  r.ok = true;
  r.cef_exit_code = -1;
  r.message = "browser process (not a subprocess)";
  st.checked = true;
  st.result = r;
  return r;
}

LifecycleResult CefRuntime::ExecuteSubprocessIfNeeded(void* sandbox_info) {
  LifecycleResult r;
  if (subprocess_checked_) {
    r.ok = false;
    r.message = "ExecuteSubprocessIfNeeded called more than once";
    return r;
  }
  // Use cached early result when available (entrypoint should have called
  // EarlyExecuteSubprocessIfNeeded() before app initialization).
  LifecycleResult early = EarlyExecuteSubprocessIfNeeded(sandbox_info);
  subprocess_checked_ = true;
  if (!early.ok) {
    sm_.Fail(early.message, nullptr);
    return early;
  }
  if (early.cef_exit_code >= 0) {
    is_subprocess_ = true;
    return early;
  }
  r.ok = true;
  r.cef_exit_code = -1;
  r.message = early.message;
  return r;
}

LifecycleResult CefRuntime::Initialize(void* sandbox_info) {
  LifecycleResult r;
  if (initialized_) {
    r.ok = false;
    r.message = "duplicate initialization rejected: already initialized";
    sm_.Fail(r.message, nullptr);
    return r;
  }
  if (!configured_ || sm_.state() != LifecycleState::kConfiguring) {
    r.ok = false;
    r.message = "Initialize called in invalid state: " + std::string(LifecycleStateName(sm_.state()));
    if (sm_.state() == LifecycleState::kUninitialized) {
      r.message = "invalid transition: UNINITIALIZED -> INITIALIZING (configure first)";
    } else if (sm_.state() == LifecycleState::kShutdown) {
      r.message = "reinitialization after shutdown not supported";
    } else if (sm_.state() == LifecycleState::kInitialized) {
      r.message = "duplicate initialization rejected: already INITIALIZED";
    } else if (sm_.state() == LifecycleState::kInitializing) {
      r.message = "duplicate initialization rejected: already INITIALIZING";
    }
    return r;
  }
  if (!subprocess_checked_ || is_subprocess_) {
    r.ok = false;
    r.message = is_subprocess_ ? "Initialize called in subprocess" : "ExecuteSubprocessIfNeeded must be called before Initialize";
    return r;
  }
  if (!sandbox_info) {
    r.ok = false;
    r.message = "sandbox_info is null (sandbox must remain enabled)";
    sm_.Fail(r.message, nullptr);
    return r;
  }

  std::string sm_err;
  if (!sm_.BeginInitialize(&sm_err)) {
    r.ok = false;
    r.message = sm_err;
    return r;
  }

  // Ensure per-user directories exist.
  if (!EnsureDir(config_.root_cache_path) || !EnsureDir(config_.cache_path)) {
    sm_.Fail("failed to create per-user CEF data directories", &r.message);
    r.ok = false;
    return r;
  }
  if (!config_.log_file.empty()) {
    const std::filesystem::path log_path(config_.log_file);
    std::error_code ec;
    std::filesystem::create_directories(log_path.parent_path(), ec);
    // Non-fatal; CEF will report if it cannot open log.
  }

  // Validate required resources exist relative to module/resources dir.
  if (!config_.resources_dir_path.empty()) {
    const std::wstring icudtl = config_.resources_dir_path + L"\\icudtl.dat";
    if (!FileExists(icudtl)) {
      sm_.Fail("missing CEF resource: " + WideToUtf8(icudtl), &r.message);
      r.ok = false;
      return r;
    }
  }

  CefSettings settings;
  settings.no_sandbox = config_.sandbox_enabled ? 0 : 1;
  if (settings.no_sandbox != 0) {
    sm_.Fail("refusing to initialize with sandbox disabled", &r.message);
    r.ok = false;
    return r;
  }
  SetCefStringWide(&settings.cache_path, config_.cache_path);
  SetCefStringWide(&settings.root_cache_path, config_.root_cache_path);
  if (!config_.log_file.empty()) {
    SetCefStringWide(&settings.log_file, config_.log_file);
  }
  if (!config_.locales_dir_path.empty()) {
    SetCefStringWide(&settings.locales_dir_path, config_.locales_dir_path);
  }
  if (!config_.resources_dir_path.empty()) {
    SetCefStringWide(&settings.resources_dir_path, config_.resources_dir_path);
  }
  if (!config_.subprocess_path.empty()) {
    SetCefStringWide(&settings.browser_subprocess_path, config_.subprocess_path);
  }
  settings.multi_threaded_message_loop = 0;
  settings.log_severity = config_.enable_logging ? LOGSEVERITY_INFO : LOGSEVERITY_DISABLE;

  CefMainArgs main_args(GetModuleHandleW(nullptr));
  CefRefPtr<CefApp> app(new Phase73EApp());

  std::cerr << "[PHASE75C_DIAG] CefInitialize_BEGIN" << std::endl;
  const bool ok = CefInitialize(main_args, settings, app, sandbox_info);
  std::cerr << "[PHASE75C_DIAG] CefInitialize_DONE ok=" << (ok ? "1" : "0") << std::endl;
  if (!ok) {
    const int code = CefGetExitCode();
    std::ostringstream oss;
    oss << "CefInitialize failed (exit_code=" << code << ")";
    sm_.Fail(oss.str(), &r.message);
    r.ok = false;
    r.cef_exit_code = code;
    return r;
  }

  if (!sm_.MarkInitialized(&sm_err)) {
    // CEF is initialized but state machine rejected; shut down to be safe.
    CefShutdown();
    r.ok = false;
    r.message = "internal state error after CefInitialize: " + sm_err;
    return r;
  }

  initialized_ = true;
  r.ok = true;
  r.message = "CEF initialized";
  return r;
}

LifecycleResult CefRuntime::Shutdown() {
  LifecycleResult r;
  std::string sm_err;
  if (!sm_.BeginShutdown(&sm_err)) {
    r.ok = false;
    r.message = sm_err;
    return r;
  }

  // CefShutdown() has no return value. Call it and mark shutdown.
  CefShutdown();
  initialized_ = false;

  if (!sm_.MarkShutdown(&sm_err)) {
    r.ok = false;
    r.message = "internal state error after CefShutdown: " + sm_err;
    return r;
  }

  r.ok = true;
  r.message = "CEF shutdown complete";
  return r;
}

}  // namespace phase73e

