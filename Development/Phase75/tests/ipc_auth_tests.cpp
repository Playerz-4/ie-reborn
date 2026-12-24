#include <windows.h>
#include <dbghelp.h>
#include <chrono>
#pragma comment(lib, "dbghelp.lib")
#include <cstdint>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>
#include "ipc/IpcAuth.h"
#include "ipc/IpcClient.h"
#include "ipc/IpcCrypto.h"
#include "ipc/IpcIdentity.h"
#include "ipc/IpcProtocol.h"
#include "ipc/IpcServer.h"
#include "ipc/NamedPipe.h"

using namespace phase75;
using namespace phase75::ipc;

static int g_failures = 0;
static int g_checks = 0;
#define EXPECT(cond) do { ++g_checks; if (!(cond)) { ++g_failures; \
  std::cerr << "FAIL line " << __LINE__ << ": " #cond << "\n"; } } while (0)

static void SleepMs(uint32_t ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

struct CountingHandler : public IpcServer::Handler {
  std::optional<IpcMessage> OnMessage(const IpcMessage& msg, const ProcessIdentity&, uint64_t) override {
    std::lock_guard<std::mutex> l(mu);
    messages.push_back(msg);
    if (msg.type == MessageType::kNavigationRequest) {
      IpcMessage r;
      r.type = MessageType::kNavigationAccepted;
      r.message_id = NewMessageId();
      r.session_id = msg.session_id;
      r.ticket_id = msg.ticket_id;
      r.browser_instance_id = msg.browser_instance_id;
      NavigationIpcMessage c{msg.ticket_id, msg.browser_instance_id, msg.payload, "accepted", ""};
      std::string payload;
      if (EncodeNavigationPayload(c, &payload)) r.payload = payload;
      return r;
    }
    return std::nullopt;
  }
  size_t Count() const { std::lock_guard<std::mutex> l(mu); return messages.size(); }
  mutable std::mutex mu;
  std::vector<IpcMessage> messages;
};

struct RawPeer {
  HANDLE pipe = INVALID_HANDLE_VALUE;
  ~RawPeer() { PipeTransport::ClosePipe(&pipe); }
  bool Open(const std::string& name) { return PipeTransport::OpenClientPipe(name, 2000, &pipe); }
  bool Read(IpcMessage* out) {
    std::string frame;
    bool to = false;
    std::string reason;
    return PipeTransport::ReadFrame(pipe, &frame, 3000, &to, &reason) &&
           Deserialize(frame.data(), frame.size(), out, &reason);
  }
  bool Send(const IpcMessage& msg) {
    std::string frame;
    return Serialize(msg, &frame) && PipeTransport::WriteFrame(pipe, frame, 3000);
  }
  bool SendRaw(const std::string& raw) { return PipeTransport::WriteFrame(pipe, raw, 3000); }
  IpcMessage BuildAuth(const IpcMessage& init, const std::string& key, uint64_t forced_session = 0) {
    SessionInitPayload ip;
    IpcMessage auth;
    if (!UnpackSessionInit(init.payload, &ip)) return auth;
    ProcessIdentity self;
    if (!GetCurrentProcessIdentity(&self)) return auth;
    const std::string cn = GenerateRandomString(kNonceSize);
    std::string hmac;
    const uint64_t sid = forced_session != 0 ? forced_session : init.session_id;
    (void)ComputeClientAuthHmac(key, ip.server_nonce, cn, sid, self, pipe_name_, &hmac);
    SessionAuthPayload ap{cn, hmac};
    std::string packed;
    (void)PackSessionAuth(ap, &packed);
    auth.type = MessageType::kSessionAuth;
    auth.message_id = NewMessageId();
    auth.session_id = sid;
    auth.payload = packed;
    return auth;
  }
  std::string pipe_name_;
};

struct Fixture {
  std::string pipe;
  std::string key;
  IpcSecurityPolicy policy;
  IpcServer server;
  CountingHandler handler;
  explicit Fixture(IpcSecurityPolicy p = {})
      : policy(std::move(p)),
        server([]() { std::string n; MakePipeName(&n); return n; }(),
               GenerateRandomString(kSessionKeySize), policy) {
    key = server.SessionKeyForTest();
    pipe = server.PipeName();
  }
  bool Start() { return server.Start(&handler); }
};

static IpcMessage MakeReq(uint64_t session_id, uint64_t ticket = 77, uint32_t browser = 11) {
  IpcMessage m;
  m.type = MessageType::kNavigationRequest;
  m.message_id = NewMessageId();
  m.session_id = session_id;
  m.ticket_id = ticket;
  m.browser_instance_id = browser;
  m.payload = "https://example.com/";
  return m;
}

void TestValidClientAndAuthentication() {
  Fixture f;
  EXPECT(f.Start());
  IpcClient client(f.pipe);
  const bool connected = client.Connect(f.server.ProtectedKeyForTest());
  std::cout << "[diag] connect=" << connected << " error=" << client.LastConnectErrorForTest()
            << " counters auth=" << f.server.Counters().authenticated_sessions
            << " unauth=" << f.server.Counters().unauthorized_connections
            << " handshake=" << f.server.Counters().failed_handshakes
            << " proto=" << f.server.Counters().protocol_rejections
            << " accept=" << f.server.LastAcceptErrorForTest()
            << " server=" << f.server.LastErrorForTest() << std::endl;
  EXPECT(connected);
  EXPECT(client.IsConnected() && client.SessionId() != 0);
  EXPECT(f.server.Counters().authenticated_sessions == 1);
  EXPECT(f.handler.Count() == 0); // handshake messages never hit navigation handler

  IpcMessage req = MakeReq(client.SessionId());
  EXPECT(client.SendAsync(req));
  IpcMessage resp;
  const bool got_resp = client.WaitForResponse(req.message_id, &resp, 3000);
  std::cout << "[diag] got_resp=" << got_resp << " connected=" << client.IsConnected()
            << " handler=" << f.handler.Count()
            << " nav=" << f.server.Counters().navigation_messages
            << " proto=" << f.server.Counters().protocol_rejections
            << " server=" << f.server.LastErrorForTest() << std::endl;
  EXPECT(got_resp);
  EXPECT(resp.type == MessageType::kNavigationAccepted && resp.ticket_id == req.ticket_id);
  EXPECT(f.handler.Count() == 1);
  client.Disconnect();
  EXPECT(!client.IsConnected());
  SleepMs(100);
  EXPECT(f.server.ActiveSessionsForTest() == 0);
  f.server.Stop();
}

void TestIdentityVerificationWrongSidAndPid() {
  ProcessIdentity me;
  EXPECT(GetCurrentProcessIdentity(&me));
  ProcessIdentity wrong_sid = me;
  wrong_sid.sid = "S-1-5-18";
  std::string reason;
  EXPECT(!VerifyClientIdentity(wrong_sid, me, {}, 0, &reason) &&
         reason == "client SID differs from server user");
  ProcessIdentity wrong_session = me;
  wrong_session.session_id = me.session_id + 1;
  EXPECT(!VerifyClientIdentity(wrong_session, me, {}, 0, &reason) &&
         reason == "client session differs from server session");
  EXPECT(!VerifyClientIdentity(me, me, {}, GetCurrentProcessId() + 100000, &reason) &&
         reason == "client PID not authorized");
  EXPECT(!VerifyClientIdentity(me, me, {"C:\\Windows\\System32\\notepad.exe"}, 0, &reason) &&
         reason == "client executable not authorized");
  EXPECT(VerifyClientIdentity(me, me, {me.image_path}, GetCurrentProcessId(), &reason));

  IpcSecurityPolicy p;
  p.allowed_pid = 1; // unauthorized PID (not the test process)
  Fixture f(p);
  EXPECT(f.Start());
  IpcClient client(f.pipe);
  EXPECT(!client.Connect(f.server.ProtectedKeyForTest()));
  EXPECT(f.server.Counters().unauthorized_connections >= 1);
  EXPECT(f.handler.Count() == 0);
  f.server.Stop();

  IpcSecurityPolicy p2;
  p2.allowed_image_paths = {"C:\\Windows\\System32\\notepad.exe"};
  Fixture f2(p2);
  EXPECT(f2.Start());
  IpcClient client2(f2.pipe);
  EXPECT(!client2.Connect(f2.server.ProtectedKeyForTest()));
  EXPECT(f2.server.Counters().unauthorized_connections >= 1);
  EXPECT(f2.handler.Count() == 0);
  f2.server.Stop();
}

void TestInvalidSessionAndNonceResponse() {
  Fixture f;
  EXPECT(f.Start());
  const std::string protected_key = f.server.ProtectedKeyForTest();

  // Invalid session ID in auth response.
  {
    RawPeer peer;
    peer.pipe_name_ = f.pipe;
    EXPECT(peer.Open(f.pipe));
    IpcMessage init;
    EXPECT(peer.Read(&init) && init.type == MessageType::kSessionInit);
    SessionInitPayload p;
    EXPECT(UnpackSessionInit(init.payload, &p) &&
           ConstantTimeEqual(p.protected_key, protected_key));
    EXPECT(peer.Send(peer.BuildAuth(init, f.key, init.session_id + 999)));
    IpcMessage ready;
    EXPECT(!peer.Read(&ready) || ready.type != MessageType::kSessionReady);
  }
  EXPECT(f.server.Counters().authenticated_sessions == 0);

  // Tampered HMAC (wrong key) must be rejected.
  {
    RawPeer peer;
    peer.pipe_name_ = f.pipe;
    EXPECT(peer.Open(f.pipe));
    IpcMessage init;
    EXPECT(peer.Read(&init) && init.type == MessageType::kSessionInit);
    SessionInitPayload p;
    EXPECT(UnpackSessionInit(init.payload, &p));
    ProcessIdentity self;
    EXPECT(GetCurrentProcessIdentity(&self));
    const std::string cn = GenerateRandomString(kNonceSize);
    std::string wrong_key = GenerateRandomString(kSessionKeySize), hmac;
    EXPECT(ComputeClientAuthHmac(wrong_key, p.server_nonce, cn, init.session_id,
                                 self, f.pipe, &hmac));
    SessionAuthPayload ap{cn, hmac};
    std::string packed;
    IpcMessage auth;
    auth.type = MessageType::kSessionAuth;
    auth.message_id = NewMessageId();
    auth.session_id = init.session_id;
    EXPECT(PackSessionAuth(ap, &packed));
    auth.payload = packed;
    EXPECT(peer.Send(auth));
    IpcMessage ready;
    EXPECT(!peer.Read(&ready) || ready.type != MessageType::kSessionReady);
  }
  EXPECT(f.server.Counters().authenticated_sessions == 0);
  EXPECT(f.server.Counters().failed_handshakes >= 1);
  EXPECT(f.handler.Count() == 0);
  f.server.Stop();
}

void TestExpiredNonceAndReplay() {
  IpcSecurityPolicy p;
  p.auth_timeout_ms = 250;
  Fixture f(p);
  EXPECT(f.Start());
  {
    RawPeer peer;
    peer.pipe_name_ = f.pipe;
    EXPECT(peer.Open(f.pipe));
    IpcMessage init;
    EXPECT(peer.Read(&init) && init.type == MessageType::kSessionInit);
    SleepMs(400); // challenge expires
    (void)peer.Send(peer.BuildAuth(init, f.key));
    IpcMessage ready;
    EXPECT(!peer.Read(&ready));
  }
  EXPECT(f.server.Counters().authenticated_sessions == 0);
  EXPECT(f.server.Counters().expired_rejections >= 1);
  EXPECT(f.handler.Count() == 0);
  f.server.Stop();

  // Old session ID cannot be reused (old sessions rejected).
  Fixture f2;
  EXPECT(f2.Start());
  uint64_t old_session = 0;
  {
    IpcClient c(f2.pipe);
    EXPECT(c.Connect(f2.server.ProtectedKeyForTest()));
    old_session = c.SessionId();
    c.Disconnect();
  }
  SleepMs(100);
  {
    RawPeer peer;
    peer.pipe_name_ = f2.pipe;
    EXPECT(peer.Open(f2.pipe));
    IpcMessage init;
    EXPECT(peer.Read(&init) && init.type == MessageType::kSessionInit);
    (void)peer.Send(peer.BuildAuth(init, f2.key, old_session));
    IpcMessage ready;
    EXPECT(!peer.Read(&ready));
  }
  EXPECT(f2.handler.Count() == 0);
  f2.server.Stop();
}

void TestDuplicateConnectionAndDisconnect() {
  Fixture f;
  EXPECT(f.Start());
  IpcClient c1(f.pipe);
  std::cout << "[step] dup c1 connect" << std::endl;
  EXPECT(c1.Connect(f.server.ProtectedKeyForTest()));
  EXPECT(f.server.ActiveSessionsForTest() == 1);
  IpcClient c2(f.pipe);
  std::cout << "[step] dup c2 connect" << std::endl;
  const bool c2_connected = c2.Connect(f.server.ProtectedKeyForTest());
  std::cout << "[step] dup c2 connect returned " << c2_connected
            << " err=" << c2.LastConnectErrorForTest() << std::endl;
  EXPECT(!c2_connected);
  EXPECT(f.server.Counters().duplicate_connections >= 1);
  EXPECT(f.server.Counters().authenticated_sessions == 1);
  std::cout << "[step] dup c1 disconnect" << std::endl;
  c1.Disconnect();
  SleepMs(100);
  EXPECT(f.server.ActiveSessionsForTest() == 0);
  IpcClient c3(f.pipe);
  std::cout << "[step] dup c3 connect" << std::endl;
  EXPECT(c3.Connect(f.server.ProtectedKeyForTest()));
  EXPECT(f.server.Counters().authenticated_sessions == 2);
  c3.Disconnect();
  std::cout << "[step] dup server stop" << std::endl;
  f.server.Stop();
  std::cout << "[step] dup fixture destroy" << std::endl;
}

void TestUnauthorizedMessagesNeverReachNavigation() {
  Fixture f;
  EXPECT(f.Start());

  // Pre-auth navigation request must never reach the handler.
  {
    RawPeer peer;
    EXPECT(peer.Open(f.pipe));
    EXPECT(peer.Send(MakeReq(999)));
    SleepMs(120);
  }
  EXPECT(f.handler.Count() == 0);
  EXPECT(f.server.Counters().authenticated_sessions == 0);
  EXPECT(f.server.Counters().protocol_rejections >= 1);

  // Authenticated client sending semantically invalid messages.
  for (int scenario = 0; scenario < 6; ++scenario) {
    IpcClient client(f.pipe);
    EXPECT(client.Connect(f.server.ProtectedKeyForTest()));
    const uint64_t sid = client.SessionId();
    const size_t before = f.handler.Count();
    IpcMessage bad = MakeReq(sid);
    switch (scenario) {
      case 0: bad.session_id = sid + 1; EXPECT(client.SendAsync(bad)); break;
      case 1: bad.type = static_cast<MessageType>(77); EXPECT(client.SendAsync(bad)); break;
      case 2: bad.payload = "javascript:alert(1)"; EXPECT(client.SendAsync(bad)); break;
      case 3: bad.ticket_id = 0; EXPECT(client.SendAsync(bad)); break;
      case 4: bad.payload = std::string("\xff\xfe", 2); EXPECT(client.SendAsync(bad)); break;
      case 5: bad.message_id = 12345; EXPECT(client.SendAsync(bad));
              EXPECT(client.SendAsync(bad)); break; // duplicate message ID
      default: break;
    }
    SleepMs(180);
    EXPECT(f.handler.Count() == before);
    client.Disconnect();
  }

  // Authenticated raw peer sending frame-level corruption: bad version,
  // truncated frame, unknown type, oversized payload.
  for (int scenario = 0; scenario < 4; ++scenario) {
    RawPeer peer;
    peer.pipe_name_ = f.pipe;
    EXPECT(peer.Open(f.pipe));
    IpcMessage init;
    EXPECT(peer.Read(&init));
    EXPECT(peer.Send(peer.BuildAuth(init, f.key)));
    IpcMessage ready;
    EXPECT(peer.Read(&ready) && ready.type == MessageType::kSessionReady);
    const size_t before = f.handler.Count();
    std::string frame;
    EXPECT(Serialize(MakeReq(ready.session_id), &frame));
    switch (scenario) {
      case 0: frame[4] = 0x63; EXPECT(peer.SendRaw(frame)); break; // version 99
      case 1: EXPECT(peer.SendRaw(frame.substr(0, kHeaderSize - 3))); break; // truncated
      case 2: frame[6] = 0x55; EXPECT(peer.SendRaw(frame)); break; // unknown type
      case 3: frame[35] = 0x7f; EXPECT(peer.SendRaw(frame)); break; // huge payload length
      default: break;
    }
    SleepMs(120);
    EXPECT(f.handler.Count() == before);
  }
  f.server.Stop();
}

static LONG WINAPI CrashFilter(EXCEPTION_POINTERS* info) {
  if (!info || !info->ExceptionRecord) return EXCEPTION_CONTINUE_SEARCH;
  std::cerr << "[crash] code=0x" << std::hex << info->ExceptionRecord->ExceptionCode
            << " addr=" << info->ExceptionRecord->ExceptionAddress << std::dec << std::endl;
  HANDLE proc = GetCurrentProcess();
  SymInitialize(proc, nullptr, TRUE);
  void* frames[32] = {};
  USHORT count = CaptureStackBackTrace(0, 32, frames, nullptr);
  for (USHORT i = 0; i < count; ++i) {
    char buf[sizeof(SYMBOL_INFO) + 256] = {};
    auto* sym = reinterpret_cast<SYMBOL_INFO*>(buf);
    sym->SizeOfStruct = sizeof(SYMBOL_INFO);
    sym->MaxNameLen = 255;
    DWORD64 disp = 0;
    const char* name = SymFromAddr(proc, reinterpret_cast<DWORD64>(frames[i]), &disp, sym)
                           ? sym->Name : "?";
    std::cerr << "[frame] " << i << " " << name << "+" << disp << " @" << frames[i] << std::endl;
  }
  return EXCEPTION_EXECUTE_HANDLER;
}

int main() {
  SetUnhandledExceptionFilter(CrashFilter);
  std::cout << "[test] TestValidClientAndAuthentication" << std::endl;
  TestValidClientAndAuthentication();
  std::cout << "[test] TestIdentityVerificationWrongSidAndPid" << std::endl;
  TestIdentityVerificationWrongSidAndPid();
  std::cout << "[test] TestInvalidSessionAndNonceResponse" << std::endl;
  TestInvalidSessionAndNonceResponse();
  std::cout << "[test] TestExpiredNonceAndReplay" << std::endl;
  TestExpiredNonceAndReplay();
  std::cout << "[test] TestDuplicateConnectionAndDisconnect" << std::endl;
  TestDuplicateConnectionAndDisconnect();
  std::cout << "[test] TestUnauthorizedMessagesNeverReachNavigation" << std::endl;
  TestUnauthorizedMessagesNeverReachNavigation();
  std::cout << "ipc_auth_tests: " << (g_failures == 0 ? "PASS" : "FAIL")
            << " (" << g_checks << " checks, " << g_failures << " failures)\n";
  return g_failures == 0 ? 0 : 1;
}
