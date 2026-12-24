#include "ipc/NamedPipe.h"
#include "ipc/IpcCrypto.h"
#include "ipc/IpcIdentity.h"
#include <algorithm>
#include <chrono>
#include <cstring>
#include <limits>
#include <thread>
#include <iostream>

namespace phase75::ipc {
namespace {

bool Utf8ToWide(const std::string& s, std::wstring* out) {
  if (!out) return false;
  int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
  if (n <= 0) return false;
  out->resize(static_cast<size_t>(n));
  return MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()),
                             out->data(), n) == n;
}

// Cancels an in-flight overlapped operation and waits for its completion so the
// OVERLAPPED and event handles cannot be reused or destroyed while pending.
void CancelAndDrain(HANDLE pipe, OVERLAPPED* ov) {
  (void)CancelIoEx(pipe, ov);
  DWORD bytes = 0;
  (void)GetOverlappedResult(pipe, ov, &bytes, TRUE);
}

bool WaitOverlapped(HANDLE pipe, OVERLAPPED* ov, DWORD op_result, uint32_t timeout_ms,
                    DWORD* bytes, bool* timed_out) {
  if (op_result == ERROR_SUCCESS) {
    if (ov->InternalHigh > std::numeric_limits<DWORD>::max()) return false;
    *bytes = static_cast<DWORD>(ov->InternalHigh);
    return true;
  }
  if (op_result != ERROR_IO_PENDING) return false;
  const DWORD wait = WaitForSingleObject(ov->hEvent, timeout_ms);
  std::cerr << "[ov] wait=" << wait << " err=" << GetLastError() << std::endl;
  if (wait == WAIT_TIMEOUT) {
    if (timed_out) *timed_out = true;
    CancelAndDrain(pipe, ov);
    return false;
  }
  if (wait != WAIT_OBJECT_0) {
    CancelAndDrain(pipe, ov);
    return false;
  }
  const BOOL gor = GetOverlappedResult(pipe, ov, bytes, FALSE);
  std::cerr << "[ov] gor=" << gor << " gle=" << GetLastError() << " bytes=" << *bytes << std::endl;
  return gor == TRUE;
}

} // namespace

bool PipeTransport::IsLocalPipeName(const std::string& name) {
  const std::string prefix = "\\\\.\\pipe\\";
  if (name.size() <= prefix.size() || name.compare(0, prefix.size(), prefix) != 0) return false;
  if (name.find('/') != std::string::npos) return false;
  return true;
}

bool PipeTransport::CreateServerPipe(const std::string& pipe_name, const std::string& sddl, HANDLE* out) {
  if (!out) return false;
  *out = INVALID_HANDLE_VALUE;
  if (!IsLocalPipeName(pipe_name)) return false;
  std::wstring wname;
  if (!Utf8ToWide(pipe_name, &wname)) return false;
  PSECURITY_DESCRIPTOR sd = nullptr;
  SECURITY_ATTRIBUTES sa{};
  if (!CreateCustomSecurityAttributes(sddl, &sa, &sd)) return false;
  HANDLE h = CreateNamedPipeW(
      wname.c_str(),
      PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED,
      PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
      PIPE_UNLIMITED_INSTANCES,
      kFrameBufferSize, kFrameBufferSize, 0, &sa);
  if (sd) LocalFree(sd);
  if (h == INVALID_HANDLE_VALUE) return false;
  *out = h;
  return true;
}

bool PipeTransport::OpenClientPipe(const std::string& pipe_name, uint32_t timeout_ms, HANDLE* out) {
  if (!out) return false;
  *out = INVALID_HANDLE_VALUE;
  if (!IsLocalPipeName(pipe_name)) return false;
  std::wstring wname;
  if (!Utf8ToWide(pipe_name, &wname)) return false;
  const uint64_t deadline = GetTickCount64() + timeout_ms;
  for (;;) {
    HANDLE h = CreateFileW(wname.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                           OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
    if (h != INVALID_HANDLE_VALUE) { *out = h; return true; }
    const DWORD err = GetLastError();
    if (err == ERROR_ACCESS_DENIED) return false; // do not retry unauthorized access
    // Server recreates pipe instances between accept cycles; retry transient
    // absence/busy states within the bounded connect timeout.
    if (err != ERROR_PIPE_BUSY && err != ERROR_FILE_NOT_FOUND &&
        err != ERROR_PATH_NOT_FOUND) return false;
    const uint64_t now = GetTickCount64();
    if (now >= deadline) return false;
    const DWORD remaining = static_cast<DWORD>(std::min<uint64_t>(deadline - now, 0x7fffffffULL));
    if (!WaitNamedPipeW(wname.c_str(), remaining)) {
      const DWORD wait_err = GetLastError();
      if (wait_err == ERROR_FILE_NOT_FOUND || wait_err == ERROR_PATH_NOT_FOUND ||
          wait_err == ERROR_SEM_TIMEOUT) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        continue; // server recreates its listen instance; bounded by deadline
      }
      return false;
    }
  }
}

bool PipeTransport::WaitForConnect(HANDLE pipe, uint32_t timeout_ms, bool* timed_out) {
  if (!pipe || pipe == INVALID_HANDLE_VALUE) return false;
  if (timed_out) *timed_out = false;
  HANDLE ev = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  if (!ev) return false;
  OVERLAPPED ov{};
  ov.hEvent = ev;
  BOOL ok = ConnectNamedPipe(pipe, &ov);
  DWORD err = ok ? ERROR_SUCCESS : GetLastError();
  DWORD bytes = 0;
  const bool connected = WaitOverlapped(pipe, &ov, err, timeout_ms, &bytes, timed_out);
  CloseHandle(ev);
  if (err == ERROR_PIPE_CONNECTED) return true; // client connected before overlapped call
  return connected;
}

bool PipeTransport::WriteFrame(HANDLE pipe, const std::string& data, uint32_t timeout_ms) {
  if (!pipe || pipe == INVALID_HANDLE_VALUE || data.empty() ||
      data.size() > kFrameBufferSize) return false;
  HANDLE ev = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  if (!ev) return false;
  OVERLAPPED ov{};
  ov.hEvent = ev;
  DWORD sync_bytes = 0;
  BOOL ok = WriteFile(pipe, data.data(), static_cast<DWORD>(data.size()), &sync_bytes, &ov);
  DWORD err = ok ? ERROR_SUCCESS : GetLastError();
  if (ok) {
    CloseHandle(ev);
    return sync_bytes == data.size();
  }
  DWORD bytes = 0;
  const bool written = WaitOverlapped(pipe, &ov, err, timeout_ms, &bytes, nullptr);
  CloseHandle(ev);
  return written && bytes == data.size();
}

bool PipeTransport::ReadFrame(HANDLE pipe, std::string* out, uint32_t timeout_ms,
                              bool* timed_out, std::string* reason) {
  if (!pipe || pipe == INVALID_HANDLE_VALUE || !out) return false;
  if (timed_out) *timed_out = false;
  out->clear();
  HANDLE ev = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  if (!ev) return false;
  std::string buf(kFrameBufferSize, '\0');
  OVERLAPPED ov{};
  ov.hEvent = ev;
  DWORD sync_bytes = 0;
  BOOL ok = ReadFile(pipe, buf.data(), static_cast<DWORD>(buf.size()), &sync_bytes, &ov);
  DWORD err = ok ? ERROR_SUCCESS : GetLastError();
  std::cerr << "[read] ok=" << ok << " err=" << err << " timeout=" << timeout_ms << std::endl;
  bool read = false;
  DWORD bytes = 0;
  if (ok) {
    bytes = sync_bytes;
    read = true;
  } else {
    read = WaitOverlapped(pipe, &ov, err, timeout_ms, &bytes, timed_out);
  }
  const DWORD gle = GetLastError();
  CloseHandle(ev);
  if (!read) {
    if (!*timed_out && reason) {
      *reason = err == ERROR_MORE_DATA ? "oversized frame"
                                       : "read failed gle=" + std::to_string(gle);
    }
    return false;
  }
  if (bytes == 0) { if (reason) *reason = "empty frame"; return false; }
  out->assign(buf.data(), bytes);
  SecureClear(&buf);
  return true;
}

void PipeTransport::ClosePipe(HANDLE* pipe) {
  if (!pipe || *pipe == INVALID_HANDLE_VALUE) return;
  (void)DisconnectNamedPipe(*pipe); // server handles only; harmless failure on client handles
  CloseHandle(*pipe);
  *pipe = INVALID_HANDLE_VALUE;
}

} // namespace phase75::ipc
