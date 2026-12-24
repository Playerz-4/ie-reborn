#pragma once
#include <string>

namespace phase75::ipc {

// Per-user bootstrap blob (DPAPI-protected) for BHO -> host discovery.
// Stored under %LOCALAPPDATA%\IE-Reborn\ by default. No registry writes.
struct IpcBootstrapData {
  std::string pipe_name;
  std::string protected_key; // DPAPI blob (as produced by server)
};

std::wstring DefaultBootstrapPath();
bool WriteBootstrapFile(const std::wstring& path, const IpcBootstrapData& data, std::string* error = nullptr);
bool ReadBootstrapFile(const std::wstring& path, IpcBootstrapData* data, std::string* error = nullptr);
bool DeleteBootstrapFile(const std::wstring& path);

} // namespace phase75::ipc
