#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <windows.h>

namespace phase75::ipc {

struct ProcessIdentity {
  uint32_t pid = 0;
  uint32_t session_id = 0;
  std::string sid;        // string SID from OS token
  std::string image_path; // full executable path (best effort for limited-information handles)
};

bool GetCurrentProcessIdentity(ProcessIdentity* out);
bool GetNamedPipeClientIdentity(HANDLE pipe, ProcessIdentity* out);

// Verifies OS-derived client identity against the server's user/session and optional
// executable/PID allow-list. allowed_pid == 0 disables the exact-PID check.
bool VerifyClientIdentity(const ProcessIdentity& client,
                          const ProcessIdentity& server,
                          const std::vector<std::string>& allowed_image_paths,
                          uint32_t allowed_pid,
                          std::string* reason);

// User-only DACL SDDL for named pipes and bootstrap files (no Everyone/Anonymous/Users).
bool BuildUserOnlySddl(std::string* sddl);
// Deny-current-user DACL used by negative ACL tests.
bool BuildDenyCurrentUserSddl(std::string* sddl);
bool CreateUserOnlySecurityAttributes(SECURITY_ATTRIBUTES* sa, PSECURITY_DESCRIPTOR* sd);
bool CreateCustomSecurityAttributes(const std::string& sddl, SECURITY_ATTRIBUTES* sa, PSECURITY_DESCRIPTOR* sd);

// Predictable per-user/per-session prefix plus collision-resistant random token.
bool MakePipeName(std::string* pipe_name, std::string* random_token_hex = nullptr);

// Optional per-user bootstrap handoff (pipe name + user-scoped DPAPI key blob).
struct BootstrapData {
  std::string pipe_name;
  std::string protected_key;
  uint64_t epoch = 0;
};
bool WriteBootstrapFile(const std::wstring& path, const BootstrapData& data);
bool ReadBootstrapFile(const std::wstring& path, BootstrapData* data);
bool DefaultBootstrapPath(std::wstring* path);

} // namespace phase75::ipc
