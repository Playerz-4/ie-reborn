#include <windows.h>
#include <chrono>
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

// Unvalidated frame encoder for negative tests: deliberately allows malformed
// messages onto the wire so server-side validation is exercised.
static std::string BuildRawFrame(const IpcMessage& m) {
  std::string out;
  auto u16 = [&](uint16_t v) {
    out.push_back(static_cast<char>(v & 0xff));
    out.push_back(static_cast<char>((v >> 8) & 0xff));
  };
  auto u32 = [&](uint32_t v) {
    for (int i = 0; i < 4; ++i) out.push_back(static_cast<char>((v >> (8 * i)) & 0xff));
  };
  auto u64 = [&](uint64_t v) {
    for (int i = 0; i < 8; ++i) out.push_back(static_cast<char>((v >> (8 * i)) & 0xff));
  };
  u32(kMagic);
  u16(m.version);
  u16(static_cast<uint16_t>(m.type));
  u64(m.message_id);
  u64(m.session_id);
  u64(m.ticket_id);
  u32(m.browser_instance_id);
  u32(static_cast<uint32_t>(m.payload.size()));
  out.append(m.payload);
  return out;
}

void TestValidClientAndAuthentication() {
  Fixture f;
  EXPECT(f.Start());
  IpcClient client(f.pipe);
  const bool connected = client.Connect(f.server.ProtectedKeyForTest());
  EXPECT(connected);
  EXPECT(client.IsConnected() && client.SessionId() != 0);
  EXPECT(f.server.Counters().authenticated_sessions == 1);
  EXPECT(f.handler.Count() == 0); // handshake messages never hit navigation handler

  IpcMessage req = MakeReq(client.SessionId());
  EXPECT(client.SendAsync(req));
  IpcMessage resp;
  const bool got_resp = client.WaitForResponse(req.message_id, &resp, 3000);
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
  EXPECT(c1.Connect(f.server.ProtectedKeyForTest()));
  EXPECT(f.server.ActiveSessionsForTest() == 1);
  IpcClient c2(f.pipe);
  EXPECT(!c2.Connect(f.server.ProtectedKeyForTest()));
  EXPECT(f.server.Counters().duplicate_connections >= 1);
  EXPECT(f.server.Counters().authenticated_sessions == 1);
  c1.Disconnect();
  SleepMs(100);
  EXPECT(f.server.ActiveSessionsForTest() == 0);
  IpcClient c3(f.pipe);
  EXPECT(c3.Connect(f.server.ProtectedKeyForTest()));
  EXPECT(f.server.Counters().authenticated_sessions == 2);
  c3.Disconnect();
  f.server.Stop();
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

  // Client-side defense: SendAsync refuses malformed messages before enqueuing.
  {
    IpcClient client(f.pipe);
    EXPECT(client.Connect(f.server.ProtectedKeyForTest()));
    const uint64_t sid = client.SessionId();
    const size_t before = f.handler.Count();
    IpcMessage bad = MakeReq(sid);
    bad.session_id = sid + 1; EXPECT(!client.SendAsync(bad));
    bad = MakeReq(sid); bad.type = static_cast<MessageType>(77); EXPECT(!client.SendAsync(bad));
    bad = MakeReq(sid); bad.payload = "javascript:alert(1)"; EXPECT(!client.SendAsync(bad));
    bad = MakeReq(sid); bad.ticket_id = 0; EXPECT(!client.SendAsync(bad));
    bad = MakeReq(sid); bad.payload = std::string("\xff\xfe", 2); EXPECT(!client.SendAsync(bad));
    SleepMs(120);
    EXPECT(f.handler.Count() == before);
    client.Disconnect();
  }

  // Authenticated raw peers sending semantically invalid frames: server must
  // validate session, type, URL, ticket, UTF-8 and duplicate message IDs.
  for (int scenario = 0; scenario < 6; ++scenario) {
    RawPeer peer;
    peer.pipe_name_ = f.pipe;
    EXPECT(peer.Open(f.pipe));
    IpcMessage init;
    EXPECT(peer.Read(&init));
    EXPECT(peer.Send(peer.BuildAuth(init, f.key)));
    IpcMessage ready;
    EXPECT(peer.Read(&ready) && ready.type == MessageType::kSessionReady);
    const size_t before = f.handler.Count();
    IpcMessage bad = MakeReq(ready.session_id);
    switch (scenario) {
      case 0: bad.session_id = ready.session_id + 1; break;
      case 1: bad.type = static_cast<MessageType>(77); break;
      case 2: bad.payload = "javascript:alert(1)"; break;
      case 3: bad.ticket_id = 0; break;
      case 4: bad.payload = std::string("\xff\xfe", 2); break;
      case 5:
        bad.message_id = 12345;
        EXPECT(peer.SendRaw(BuildRawFrame(bad)));
        EXPECT(peer.SendRaw(BuildRawFrame(bad))); // duplicate message ID
        SleepMs(120);
        EXPECT(f.handler.Count() == before + 1); // only the first valid message
        continue;
      default: break;
    }
    EXPECT(peer.SendRaw(BuildRawFrame(bad)));
    SleepMs(120);
    EXPECT(f.handler.Count() == before);
  }

  // Authenticated raw peer sending frame-level corruption: bad version,
  // truncated frame, unknown type, oversized payload length.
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
      case 3: frame[39] = 0x7f; EXPECT(peer.SendRaw(frame)); break; // huge payload length
      default: break;
    }
    SleepMs(120);
    EXPECT(f.handler.Count() == before);
  }
  f.server.Stop();
}

int main() {
  TestValidClientAndAuthentication();
  TestIdentityVerificationWrongSidAndPid();
  TestInvalidSessionAndNonceResponse();
  TestExpiredNonceAndReplay();
  TestDuplicateConnectionAndDisconnect();
  TestUnauthorizedMessagesNeverReachNavigation();
  std::cout << "ipc_auth_tests: " << (g_failures == 0 ? "PASS" : "FAIL")
            << " (" << g_checks << " checks, " << g_failures << " failures)\n";
  return g_failures == 0 ? 0 : 1;
}
