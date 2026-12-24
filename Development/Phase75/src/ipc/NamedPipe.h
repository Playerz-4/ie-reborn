#pragma once
#include <cstdint>
#include <string>
#include <windows.h>
#include "ipc/IpcProtocol.h"

namespace phase75::ipc {

// Local, message-mode, overlapped named-pipe transport.
// Server pipes are created with a caller-supplied restrictive SDDL and
// PIPE_REJECT_REMOTE_CLIENTS; no remote network endpoints are used.
class PipeTransport {
 public:
  static constexpr DWORD kFrameBufferSize = kHeaderSize + kMaxPayload + 1;

  static bool IsLocalPipeName(const std::string& name);
  static bool CreateServerPipe(const std::string& pipe_name, const std::string& sddl, HANDLE* out);
  static bool OpenClientPipe(const std::string& pipe_name, uint32_t timeout_ms, HANDLE* out);
  static bool WaitForConnect(HANDLE pipe, uint32_t timeout_ms, bool* timed_out);
  static bool WriteFrame(HANDLE pipe, const std::string& data, uint32_t timeout_ms);
  static bool ReadFrame(HANDLE pipe, std::string* out, uint32_t timeout_ms,
                        bool* timed_out, std::string* reason);
  static void ClosePipe(HANDLE* pipe);
};

} // namespace phase75::ipc
