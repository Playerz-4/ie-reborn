#include "ipc/IpcBootstrap.h"
#include <windows.h>
#include <filesystem>
#include <vector>
#include "ipc/IpcCrypto.h"

namespace phase75::ipc {
namespace {

bool WriteFileAtomic(const std::wstring& path, const std::string& bytes, std::string* error) {
  std::filesystem::path p(path);
  std::error_code ec;
  std::filesystem::create_directories(p.parent_path(), ec);
  if (ec) { if (error) *error = "create_directories failed"; return false; }
  std::wstring tmp = path + L".tmp";
  HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (h == INVALID_HANDLE_VALUE) { if (error) *error = "CreateFile failed"; return false; }
  DWORD written = 0;
  const BOOL ok = WriteFile(h, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr);
  CloseHandle(h);
  if (!ok || written != bytes.size()) { DeleteFileW(tmp.c_str()); if (error) *error = "WriteFile failed"; return false; }
  if (!MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
    DeleteFileW(tmp.c_str()); if (error) *error = "MoveFileEx failed"; return false; }
  return true;
}

} // namespace

std::wstring DefaultBootstrapPath() {
  wchar_t buf[MAX_PATH] = {};
  DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", buf, MAX_PATH);
  if (n == 0 || n >= MAX_PATH) return {};
  std::filesystem::path p(buf);
  p /= L"IE-Reborn";
  p /= L"ipc_bootstrap_v1.bin";
  return p.wstring();
}

bool WriteBootstrapFile(const std::wstring& path, const IpcBootstrapData& data, std::string* error) {
  if (path.empty() || data.pipe_name.empty() || data.protected_key.empty()) {
    if (error) *error = "invalid bootstrap data"; return false;
  }
  std::string payload;
  payload += "IRB1\n";
  payload += data.pipe_name;
  payload += "\n";
  payload += data.protected_key;
  std::string blob;
  if (!ProtectUserBlob(payload, &blob)) { if (error) *error = "ProtectUserBlob failed"; return false; }
  const bool ok = WriteFileAtomic(path, blob, error);
  SecureClear(&payload);
  return ok;
}

bool ReadBootstrapFile(const std::wstring& path, IpcBootstrapData* data, std::string* error) {
  if (!data) { if (error) *error = "null data"; return false; }
  data->pipe_name.clear();
  data->protected_key.clear();
  if (path.empty()) { if (error) *error = "empty path"; return false; }
  HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (h == INVALID_HANDLE_VALUE) { if (error) *error = "open failed"; return false; }
  DWORD size = GetFileSize(h, nullptr);
  if (size == INVALID_FILE_SIZE || size == 0 || size > 64 * 1024) { CloseHandle(h); if (error) *error = "bad size"; return false; }
  std::string blob(size, '\0');
  DWORD read = 0;
  const BOOL ok = ReadFile(h, blob.data(), size, &read, nullptr);
  CloseHandle(h);
  if (!ok || read != size) { if (error) *error = "read failed"; return false; }
  std::string payload;
  if (!UnprotectUserBlob(blob, &payload)) { if (error) *error = "UnprotectUserBlob failed"; return false; }
  if (payload.rfind("IRB1\n", 0) != 0) { SecureClear(&payload); if (error) *error = "bad magic"; return false; }
  const size_t p1 = payload.find('\n');
  const size_t p2 = (p1 == std::string::npos) ? std::string::npos : payload.find('\n', p1 + 1);
  if (p1 == std::string::npos || p2 == std::string::npos || p2 <= p1 + 1) { SecureClear(&payload); if (error) *error = "bad format"; return false; }
  data->pipe_name = payload.substr(p1 + 1, p2 - (p1 + 1));
  data->protected_key = payload.substr(p2 + 1);
  SecureClear(&payload);
  if (data->pipe_name.empty() || data->protected_key.empty()) { if (error) *error = "empty fields"; return false; }
  return true;
}

bool DeleteBootstrapFile(const std::wstring& path) {
  if (path.empty()) return false;
  return DeleteFileW(path.c_str()) != 0 || GetLastError() == ERROR_FILE_NOT_FOUND;
}

} // namespace phase75::ipc
