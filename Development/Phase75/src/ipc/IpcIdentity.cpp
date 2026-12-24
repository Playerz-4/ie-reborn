#include "ipc/IpcIdentity.h"
#include "ipc/IpcCrypto.h"
#include <sddl.h>
#include <aclapi.h>
#include <algorithm>
#include <cctype>
#include <cstring>
#include <vector>

namespace phase75::ipc {
namespace {

bool SidToString(PSID sid, std::string* out) {
  if (!out || !sid || !IsValidSid(sid)) return false;
  LPWSTR w = nullptr;
  if (!ConvertSidToStringSidW(sid, &w)) return false;
  int len = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
  if (len <= 1) { LocalFree(w); return false; }
  out->resize(static_cast<size_t>(len - 1));
  WideCharToMultiByte(CP_UTF8, 0, w, -1, out->data(), len, nullptr, nullptr);
  LocalFree(w);
  return true;
}

bool IdentityFromProcessHandle(HANDLE proc, uint32_t pid, ProcessIdentity* out) {
  if (!out || !proc) return false;
  ProcessIdentity id;
  id.pid = pid;
  DWORD session = 0;
  if (ProcessIdToSessionId(pid, &session)) id.session_id = session;

  HANDLE token = nullptr;
  if (OpenProcessToken(proc, TOKEN_QUERY, &token)) {
    DWORD needed = 0;
    if (!GetTokenInformation(token, TokenUser, nullptr, 0, &needed) &&
        GetLastError() == ERROR_INSUFFICIENT_BUFFER) {
      std::vector<BYTE> buf(needed);
      if (GetTokenInformation(token, TokenUser, buf.data(), needed, &needed)) {
        auto* tu = reinterpret_cast<TOKEN_USER*>(buf.data());
        (void)SidToString(tu->User.Sid, &id.sid);
      }
    }
    CloseHandle(token);
  }

  DWORD sz = MAX_PATH;
  std::wstring image(MAX_PATH, L'\0');
  if (QueryFullProcessImageNameW(proc, 0, image.data(), &sz)) {
    image.resize(sz);
    int len = WideCharToMultiByte(CP_UTF8, 0, image.c_str(), static_cast<int>(image.size()),
                                  nullptr, 0, nullptr, nullptr);
    if (len > 0) {
      id.image_path.resize(static_cast<size_t>(len));
      WideCharToMultiByte(CP_UTF8, 0, image.c_str(), static_cast<int>(image.size()),
                          id.image_path.data(), len, nullptr, nullptr);
    }
  }
  *out = std::move(id);
  return !out->sid.empty();
}

std::string ToLowerAscii(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

void AppendU32(std::string* out, uint32_t v) {
  for (int i = 0; i < 4; ++i) out->push_back(static_cast<char>((v >> (8 * i)) & 0xff));
}
void AppendU64(std::string* out, uint64_t v) {
  for (int i = 0; i < 8; ++i) out->push_back(static_cast<char>((v >> (8 * i)) & 0xff));
}
bool ReadU32(const char* d, size_t len, size_t* pos, uint32_t* v) {
  if (*pos > len || len - *pos < 4) return false;
  uint32_t r = 0;
  for (int i = 0; i < 4; ++i) r |= static_cast<uint32_t>(static_cast<unsigned char>(d[*pos + i])) << (8 * i);
  *pos += 4; *v = r; return true;
}
bool ReadU64(const char* d, size_t len, size_t* pos, uint64_t* v) {
  if (*pos > len || len - *pos < 8) return false;
  uint64_t r = 0;
  for (int i = 0; i < 8; ++i) r |= static_cast<uint64_t>(static_cast<unsigned char>(d[*pos + i])) << (8 * i);
  *pos += 8; *v = r; return true;
}

} // namespace

bool GetCurrentProcessIdentity(ProcessIdentity* out) {
  return IdentityFromProcessHandle(GetCurrentProcess(), GetCurrentProcessId(), out);
}

bool GetNamedPipeClientIdentity(HANDLE pipe, ProcessIdentity* out) {
  if (!pipe || !out || pipe == INVALID_HANDLE_VALUE) return false;
  DWORD pid = 0, session = 0;
  if (!GetNamedPipeClientProcessId(pipe, &pid) || pid == 0) return false;
  (void)GetNamedPipeClientSessionId(pipe, &session);
  HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
  if (!proc) return false;
  const bool ok = IdentityFromProcessHandle(proc, pid, out);
  CloseHandle(proc);
  // Prefer the pipe-reported session ID (authoritative for the connection).
  if (ok && session != 0) out->session_id = session;
  return ok;
}

bool VerifyClientIdentity(const ProcessIdentity& client,
                          const ProcessIdentity& server,
                          const std::vector<std::string>& allowed_image_paths,
                          uint32_t allowed_pid,
                          std::string* reason) {
  auto fail = [&](const char* r) { if (reason) *reason = r; return false; };
  if (client.pid == 0 || client.sid.empty()) return fail("missing OS client identity");
  if (client.sid != server.sid) return fail("client SID differs from server user");
  if (server.session_id != 0 && client.session_id != server.session_id) {
    return fail("client session differs from server session");
  }
  if (allowed_pid != 0 && client.pid != allowed_pid) return fail("client PID not authorized");
  if (!allowed_image_paths.empty()) {
    const std::string image = ToLowerAscii(client.image_path);
    if (image.empty()) return fail("client executable identity unavailable");
    bool matched = false;
    for (const auto& allowed : allowed_image_paths) {
      if (!image.empty() && image == ToLowerAscii(allowed)) { matched = true; break; }
    }
    if (!matched) return fail("client executable not authorized");
  }
  return true;
}

bool CreateCustomSecurityAttributes(const std::string& sddl, SECURITY_ATTRIBUTES* sa,
                                    PSECURITY_DESCRIPTOR* sd) {
  if (!sa || !sd) return false;
  sa->nLength = sizeof(SECURITY_ATTRIBUTES);
  sa->lpSecurityDescriptor = nullptr;
  sa->bInheritHandle = FALSE;
  *sd = nullptr;
  int wide_len = MultiByteToWideChar(CP_UTF8, 0, sddl.c_str(), static_cast<int>(sddl.size()),
                                     nullptr, 0);
  if (wide_len <= 0) return false;
  std::wstring wsddl(static_cast<size_t>(wide_len), L'\0');
  if (MultiByteToWideChar(CP_UTF8, 0, sddl.c_str(), static_cast<int>(sddl.size()),
                          wsddl.data(), wide_len) != wide_len) return false;
  PSECURITY_DESCRIPTOR local = nullptr;
  ULONG len = 0;
  if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(wsddl.c_str(), SDDL_REVISION_1,
                                                            &local, &len)) {
    return false;
  }
  sa->lpSecurityDescriptor = local;
  *sd = local;
  return true;
}

bool BuildUserOnlySddl(std::string* sddl) {
  if (!sddl) return false;
  ProcessIdentity me;
  if (!GetCurrentProcessIdentity(&me) || me.sid.empty()) return false;
  *sddl = "O:" + me.sid + "G:" + me.sid + "D:P(A;;GA;;;" + me.sid + ")";
  return true;
}

bool BuildDenyCurrentUserSddl(std::string* sddl) {
  if (!sddl) return false;
  ProcessIdentity me;
  if (!GetCurrentProcessIdentity(&me) || me.sid.empty()) return false;
  *sddl = "O:" + me.sid + "G:" + me.sid + "D:P(D;;GA;;;" + me.sid + ")";
  return true;
}

bool CreateUserOnlySecurityAttributes(SECURITY_ATTRIBUTES* sa, PSECURITY_DESCRIPTOR* sd) {
  std::string sddl;
  if (!BuildUserOnlySddl(&sddl)) return false;
  return CreateCustomSecurityAttributes(sddl, sa, sd);
}

bool MakePipeName(std::string* pipe_name, std::string* random_token_hex) {
  if (!pipe_name) return false;
  ProcessIdentity me;
  if (!GetCurrentProcessIdentity(&me) || me.sid.empty()) return false;
  std::string rid;
  const size_t dash = me.sid.rfind('-');
  if (dash != std::string::npos) {
    for (char c : me.sid.substr(dash + 1)) { if (std::isdigit(static_cast<unsigned char>(c))) rid.push_back(c); }
  }
  if (rid.empty()) rid = "0";
  std::string token = GenerateRandomString(16);
  if (token.size() != 16) return false;
  static constexpr char kHex[] = "0123456789abcdef";
  std::string hex;
  hex.reserve(32);
  for (unsigned char c : token) { hex.push_back(kHex[c >> 4]); hex.push_back(kHex[c & 0x0f]); }
  SecureClear(&token);
  *pipe_name = "\\\\.\\pipe\\ie-reborn-p75-u" + rid + "-s" +
               std::to_string(me.session_id) + "-" + hex;
  if (random_token_hex) *random_token_hex = hex;
  return true;
}

bool DefaultBootstrapPath(std::wstring* path) {
  if (!path) return false;
  wchar_t base[MAX_PATH] = {};
  DWORD len = GetEnvironmentVariableW(L"LOCALAPPDATA", base, MAX_PATH);
  if (len == 0 || len >= MAX_PATH) return false;
  *path = std::wstring(base) + L"\\IE-Reborn\\ipc\\session.dat";
  return true;
}

bool WriteBootstrapFile(const std::wstring& path, const BootstrapData& data) {
  if (path.empty() || data.pipe_name.empty() || data.protected_key.empty()) return false;
  std::wstring dir = path.substr(0, path.rfind(L'\\'));
  CreateDirectoryW(dir.c_str(), nullptr);

  std::string body;
  body.append("IRP1", 4);
  AppendU32(&body, static_cast<uint32_t>(data.pipe_name.size()));
  body.append(data.pipe_name);
  AppendU32(&body, static_cast<uint32_t>(data.protected_key.size()));
  body.append(data.protected_key);
  AppendU64(&body, data.epoch);

  std::string sddl;
  if (!BuildUserOnlySddl(&sddl)) return false;
  PSECURITY_DESCRIPTOR sd = nullptr;
  SECURITY_ATTRIBUTES sa{};
  if (!CreateCustomSecurityAttributes(sddl, &sa, &sd)) return false;
  HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, &sa, CREATE_ALWAYS,
                         FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, nullptr);
  bool ok = false;
  if (h != INVALID_HANDLE_VALUE) {
    // Enforce the restrictive DACL even if the file already existed.
    BOOL dacl_present = FALSE;
    PACL dacl = nullptr;
    if (GetSecurityDescriptorDacl(sa.lpSecurityDescriptor, &dacl_present, &dacl, nullptr) &&
        dacl_present && dacl) {
      (void)SetNamedSecurityInfoW(const_cast<LPWSTR>(path.c_str()), SE_FILE_OBJECT,
                                  DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION,
                                  nullptr, nullptr, dacl, nullptr);
    }
    DWORD off = 0;
    ok = TRUE == WriteFile(h, body.data(), static_cast<DWORD>(body.size()), &off, nullptr) &&
         off == body.size();
    CloseHandle(h);
  }
  if (sd) LocalFree(sd);
  SecureClear(&body);
  return ok;
}

bool ReadBootstrapFile(const std::wstring& path, BootstrapData* data) {
  if (!data || path.empty()) return false;
  HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                         FILE_ATTRIBUTE_NORMAL, nullptr);
  if (h == INVALID_HANDLE_VALUE) return false;
  LARGE_INTEGER size{};
  const bool got_size = GetFileSizeEx(h, &size) && size.QuadPart > 0 && size.QuadPart <= 65536;
  std::string body;
  bool ok = false;
  if (got_size) {
    body.resize(static_cast<size_t>(size.QuadPart));
    DWORD read = 0;
    ok = TRUE == ReadFile(h, body.data(), static_cast<DWORD>(body.size()), &read, nullptr) &&
         read == body.size();
  }
  CloseHandle(h);
  if (!ok || body.size() < 21 || body.compare(0, 4, "IRP1") != 0) return false;
  size_t pos = 4;
  uint32_t pipe_len = 0, blob_len = 0;
  uint64_t epoch = 0;
  if (!ReadU32(body.data(), body.size(), &pos, &pipe_len) || pipe_len == 0 ||
      body.size() - pos < pipe_len) return false;
  BootstrapData d;
  d.pipe_name = body.substr(pos, pipe_len);
  pos += pipe_len;
  if (!ReadU32(body.data(), body.size(), &pos, &blob_len) || blob_len == 0 ||
      body.size() - pos < blob_len + 8) return false;
  d.protected_key = body.substr(pos, blob_len);
  pos += blob_len;
  if (!ReadU64(body.data(), body.size(), &pos, &epoch)) return false;
  SecureClear(&body);
  d.epoch = epoch;
  *data = std::move(d);
  return true;
}

} // namespace phase75::ipc
