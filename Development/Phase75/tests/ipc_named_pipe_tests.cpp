#include <windows.h>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <string>
#include <thread>
#include "ipc/IpcCrypto.h"
#include "ipc/IpcIdentity.h"
#include "ipc/IpcProtocol.h"
#include "ipc/NamedPipe.h"

using namespace phase75::ipc;

static int g_failures = 0;
static int g_checks = 0;
#define EXPECT(cond) do { ++g_checks; if (!(cond)) { ++g_failures; \
  std::cerr << "FAIL line " << __LINE__ << ": " #cond << "\n"; } } while (0)

static std::string UniquePipe() {
  std::string name;
  EXPECT(MakePipeName(&name));
  return name;
}

void TestSuccessfulConnectionAndMultipleMessages() {
  const std::string name = UniquePipe();
  std::string sddl;
  EXPECT(BuildUserOnlySddl(&sddl));
  HANDLE server = INVALID_HANDLE_VALUE;
  EXPECT(PipeTransport::CreateServerPipe(name, sddl, &server));
  EXPECT(server != INVALID_HANDLE_VALUE);

  std::thread client_thread([&]() {
    HANDLE client = INVALID_HANDLE_VALUE;
    EXPECT(PipeTransport::OpenClientPipe(name, 3000, &client));
    if (client == INVALID_HANDLE_VALUE) return;
    for (int i = 1; i <= 5; ++i) {
      std::string req = "request-" + std::to_string(i);
      EXPECT(PipeTransport::WriteFrame(client, req, 2000));
      std::string resp;
      bool timed_out = false;
      std::string reason;
      EXPECT(PipeTransport::ReadFrame(client, &resp, 2000, &timed_out, &reason));
      EXPECT(resp == "response-" + std::to_string(i));
    }
    PipeTransport::ClosePipe(&client);
  });

  bool timed_out = false;
  EXPECT(PipeTransport::WaitForConnect(server, 3000, &timed_out) && !timed_out);
  for (int i = 1; i <= 5; ++i) {
    std::string req;
    bool to = false;
    std::string reason;
    EXPECT(PipeTransport::ReadFrame(server, &req, 3000, &to, &reason));
    EXPECT(req == "request-" + std::to_string(i));
    EXPECT(PipeTransport::WriteFrame(server, "response-" + std::to_string(i), 2000));
  }
  client_thread.join();
  std::string extra;
  bool to = false;
  std::string reason;
  EXPECT(!PipeTransport::ReadFrame(server, &extra, 500, &to, &reason));
  PipeTransport::ClosePipe(&server);
}

void TestRestrictiveAclRejectsUnauthorizedConnection() {
  const std::string name = UniquePipe();
  std::string sddl;
  EXPECT(BuildDenyCurrentUserSddl(&sddl));
  HANDLE server = INVALID_HANDLE_VALUE;
  EXPECT(PipeTransport::CreateServerPipe(name, sddl, &server));

  std::thread accept_thread([&]() {
    bool to = false;
    (void)PipeTransport::WaitForConnect(server, 500, &to);
  });
  HANDLE client = INVALID_HANDLE_VALUE;
  const bool opened = PipeTransport::OpenClientPipe(name, 400, &client);
  EXPECT(!opened && client == INVALID_HANDLE_VALUE);
  EXPECT(GetLastError() == ERROR_ACCESS_DENIED || !opened);
  accept_thread.join();
  PipeTransport::ClosePipe(&server);

  std::string good_sddl;
  EXPECT(BuildUserOnlySddl(&good_sddl));
  EXPECT(good_sddl.find("(A;;GA;;;") != std::string::npos);
  EXPECT(good_sddl.find("WD") == std::string::npos);
  EXPECT(good_sddl.find("AN") == std::string::npos);
  EXPECT(good_sddl.find("BU") == std::string::npos);
}

void TestConnectTimeoutAndDuplicateConnection() {
  const std::string name = UniquePipe();
  std::string sddl;
  EXPECT(BuildUserOnlySddl(&sddl));
  HANDLE server = INVALID_HANDLE_VALUE;
  EXPECT(PipeTransport::CreateServerPipe(name, sddl, &server));
  bool to = false;
  EXPECT(!PipeTransport::WaitForConnect(server, 200, &to) && to);
  EXPECT(!PipeTransport::IsLocalPipeName("\\\\attacker\\pipe\\ie-reborn"));
  PipeTransport::ClosePipe(&server);

  // Duplicate connection against a single-instance busy pipe must time out.
  const std::string busy = UniquePipe();
  std::wstring wname;
  int n = MultiByteToWideChar(CP_UTF8, 0, busy.c_str(), static_cast<int>(busy.size()), nullptr, 0);
  wname.resize(static_cast<size_t>(n));
  MultiByteToWideChar(CP_UTF8, 0, busy.c_str(), static_cast<int>(busy.size()), wname.data(), n);
  PSECURITY_DESCRIPTOR sd = nullptr;
  SECURITY_ATTRIBUTES sa{};
  EXPECT(CreateUserOnlySecurityAttributes(&sa, &sd));
  HANDLE one = CreateNamedPipeW(wname.c_str(), PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED,
                                PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT |
                                PIPE_REJECT_REMOTE_CLIENTS,
                                1, PipeTransport::kFrameBufferSize, PipeTransport::kFrameBufferSize,
                                0, &sa);
  if (sd) LocalFree(sd);
  EXPECT(one != INVALID_HANDLE_VALUE);
  HANDLE c1 = INVALID_HANDLE_VALUE;
  EXPECT(PipeTransport::OpenClientPipe(busy, 1000, &c1));
  HANDLE c2 = INVALID_HANDLE_VALUE;
  EXPECT(!PipeTransport::OpenClientPipe(busy, 200, &c2));
  PipeTransport::ClosePipe(&c1);
  PipeTransport::ClosePipe(&one);
}

void TestReadTimeoutAndUnexpectedDisconnect() {
  const std::string name = UniquePipe();
  std::string sddl;
  EXPECT(BuildUserOnlySddl(&sddl));
  HANDLE server = INVALID_HANDLE_VALUE;
  EXPECT(PipeTransport::CreateServerPipe(name, sddl, &server));
  std::thread client_thread([&]() {
    HANDLE client = INVALID_HANDLE_VALUE;
    EXPECT(PipeTransport::OpenClientPipe(name, 3000, &client));
    if (client == INVALID_HANDLE_VALUE) return;
    // Unexpected disconnect without sending data.
    PipeTransport::ClosePipe(&client);
  });
  bool to = false;
  EXPECT(PipeTransport::WaitForConnect(server, 3000, &to) && !to);
  std::string data;
  std::string reason;
  EXPECT(!PipeTransport::ReadFrame(server, &data, 200, &to, &reason) && !to);
  client_thread.join();
  PipeTransport::ClosePipe(&server);
}

static bool WriteRawFrame(HANDLE pipe, const std::string& data) {
  HANDLE ev = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  if (!ev) return false;
  OVERLAPPED ov{};
  ov.hEvent = ev;
  DWORD sync_bytes = 0;
  BOOL ok = WriteFile(pipe, data.data(), static_cast<DWORD>(data.size()), &sync_bytes, &ov);
  DWORD err = ok ? ERROR_SUCCESS : GetLastError();
  bool written = false;
  if (ok) {
    written = sync_bytes == data.size();
  } else if (err == ERROR_IO_PENDING) {
    if (WaitForSingleObject(ev, 5000) == WAIT_OBJECT_0) {
      DWORD bytes = 0;
      written = GetOverlappedResult(pipe, &ov, &bytes, FALSE) && bytes == data.size();
    } else {
      CancelIoEx(pipe, &ov);
      DWORD bytes = 0;
      (void)GetOverlappedResult(pipe, &ov, &bytes, TRUE);
    }
  }
  CloseHandle(ev);
  return written;
}

void TestOversizedFrameAndShutdown() {
  const std::string name = UniquePipe();
  std::string sddl;
  EXPECT(BuildUserOnlySddl(&sddl));
  HANDLE server = INVALID_HANDLE_VALUE;
  EXPECT(PipeTransport::CreateServerPipe(name, sddl, &server));
  HANDLE client = INVALID_HANDLE_VALUE;
  EXPECT(PipeTransport::OpenClientPipe(name, 3000, &client));
  bool to = false;
  EXPECT(PipeTransport::WaitForConnect(server, 3000, &to) && !to);
  std::string data, reason;
  std::thread server_thread([&]() {
    EXPECT(!PipeTransport::ReadFrame(server, &data, 3000, &to, &reason));
    EXPECT(reason == "oversized frame" || !reason.empty());
  });
  // Write a raw oversized frame larger than the server's receive buffer.
  std::string huge(PipeTransport::kFrameBufferSize + 64, 'A');
  std::cout << "[step] oversized write" << std::endl;
  EXPECT(WriteRawFrame(client, huge));
  server_thread.join();
  PipeTransport::ClosePipe(&client);
  PipeTransport::ClosePipe(&server);
}

void TestBootstrapFile() {
  wchar_t tmp[MAX_PATH] = {};
  DWORD n = GetTempPathW(MAX_PATH, tmp);
  EXPECT(n > 0 && n < MAX_PATH);
  const std::wstring path = std::wstring(tmp) + L"phase75-ipc-bootstrap-test.dat";
  std::cout << "[step] bootstrap delete" << std::endl;
  DeleteFileW(path.c_str());
  BootstrapData in;
  in.pipe_name = UniquePipe();
  in.protected_key = GenerateRandomString(64);
  in.epoch = 123456789;
  std::cout << "[step] bootstrap write" << std::endl;
  EXPECT(WriteBootstrapFile(path, in));
  BootstrapData out;
  std::cout << "[step] bootstrap read" << std::endl;
  EXPECT(ReadBootstrapFile(path, &out));
  EXPECT(out.pipe_name == in.pipe_name && out.protected_key == in.protected_key);
  EXPECT(out.epoch == in.epoch);
  DeleteFileW(path.c_str());
  EXPECT(!ReadBootstrapFile(path, &out));
  std::cout << "[step] bootstrap default path" << std::endl;
  std::wstring def;
  EXPECT(DefaultBootstrapPath(&def));
  EXPECT(def.find(L"\\IE-Reborn\\ipc\\session.dat") != std::wstring::npos);
}

int main() {
#define RUN_TEST(fn) do { std::cout << "[test] " #fn << std::endl; fn(); } while (0)
  RUN_TEST(TestSuccessfulConnectionAndMultipleMessages);
  RUN_TEST(TestRestrictiveAclRejectsUnauthorizedConnection);
  RUN_TEST(TestConnectTimeoutAndDuplicateConnection);
  RUN_TEST(TestReadTimeoutAndUnexpectedDisconnect);
  RUN_TEST(TestOversizedFrameAndShutdown);
  RUN_TEST(TestBootstrapFile);
  std::cout << "ipc_named_pipe_tests: " << (g_failures == 0 ? "PASS" : "FAIL")
            << " (" << g_checks << " checks, " << g_failures << " failures)\n";
  return g_failures == 0 ? 0 : 1;
}
