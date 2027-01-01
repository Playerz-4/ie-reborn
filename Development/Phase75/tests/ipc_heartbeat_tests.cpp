#include <windows.h>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <mutex>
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
#define EXPECT_EQ_U64(a,b) do { ++g_checks; uint64_t _a=(uint64_t)(a), _b=(uint64_t)(b); if (_a!=_b) { ++g_failures; \
  std::cerr << "FAIL line " << __LINE__ << ": " #a " == " #b " (" << _a << " != " << _b << ")\n"; } } while (0)

static void SleepMs(uint32_t ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

struct LifecycleHandler : public IpcServer::Handler {
  std::optional<IpcMessage> OnMessage(const IpcMessage& msg, const ProcessIdentity&, uint64_t) override {
    std::lock_guard<std::mutex> l(mu);
    messages.push_back(msg);
    return std::nullopt;
  }
  void OnSessionOpened(uint64_t session_id, const ProcessIdentity& client) override {
    std::lock_guard<std::mutex> l(mu);
    opened.push_back(session_id);
    opened_pids.push_back(client.pid);
  }
  void OnSessionClosed(uint64_t session_id, const ProcessIdentity& client) override {
    std::lock_guard<std::mutex> l(mu);
    closed.push_back(session_id);
    closed_pids.push_back(client.pid);
  }
  size_t OpenCount() const { std::lock_guard<std::mutex> l(mu); return opened.size(); }
  size_t CloseCount() const { std::lock_guard<std::mutex> l(mu); return closed.size(); }
  mutable std::mutex mu;
  std::vector<IpcMessage> messages;
  std::vector<uint64_t> opened;
  std::vector<uint64_t> closed;
  std::vector<uint32_t> opened_pids;
  std::vector<uint32_t> closed_pids;
};

struct RawPeer {
  HANDLE pipe = INVALID_HANDLE_VALUE;
  std::string pipe_name;
  ~RawPeer() { PipeTransport::ClosePipe(&pipe); }
  bool Open(const std::string& name) { pipe_name = name; return PipeTransport::OpenClientPipe(name, 2000, &pipe); }
  bool Read(IpcMessage* out, uint32_t timeout_ms = 3000) {
    std::string frame; bool to = false; std::string reason;
    return PipeTransport::ReadFrame(pipe, &frame, timeout_ms, &to, &reason) &&
           Deserialize(frame.data(), frame.size(), out, &reason);
  }
  bool Send(const IpcMessage& msg) {
    std::string frame; return Serialize(msg, &frame) && PipeTransport::WriteFrame(pipe, frame, 3000);
  }
  bool SendRaw(const std::string& raw) { return PipeTransport::WriteFrame(pipe, raw, 3000); }
};

static std::string BuildRawFrame(const IpcMessage& m) {
  std::string out;
  auto u16 = [&](uint16_t v) { out.push_back(static_cast<char>(v & 0xff)); out.push_back(static_cast<char>((v >> 8) & 0xff)); };
  auto u32 = [&](uint32_t v) { for (int i = 0; i < 4; ++i) out.push_back(static_cast<char>((v >> (8 * i)) & 0xff)); };
  auto u64 = [&](uint64_t v) { for (int i = 0; i < 8; ++i) out.push_back(static_cast<char>((v >> (8 * i)) & 0xff)); };
  u32(kMagic); u16(m.version); u16(static_cast<uint16_t>(m.type)); u64(m.message_id); u64(m.session_id);
  u64(m.ticket_id); u32(m.browser_instance_id); u32(static_cast<uint32_t>(m.payload.size())); out.append(m.payload);
  return out;
}

static bool AuthenticateRawPeer(RawPeer& peer, const std::string& pipe, const std::string& key,
                                IpcMessage* init_out, uint64_t* session_out) {
  if (!peer.Open(pipe)) return false;
  IpcMessage init;
  if (!peer.Read(&init) || init.type != MessageType::kSessionInit) return false;
  SessionInitPayload ip;
  if (!UnpackSessionInit(init.payload, &ip)) return false;
  ProcessIdentity self;
  if (!GetCurrentProcessIdentity(&self)) return false;
  const std::string cn = GenerateRandomString(kNonceSize);
  std::string hmac;
  if (!ComputeClientAuthHmac(key, ip.server_nonce, cn, init.session_id, self, pipe, &hmac)) return false;
  SessionAuthPayload ap{cn, hmac};
  std::string packed;
  if (!PackSessionAuth(ap, &packed)) return false;
  IpcMessage auth;
  auth.type = MessageType::kSessionAuth; auth.message_id = NewMessageId(); auth.session_id = init.session_id; auth.payload = packed;
  if (!peer.Send(auth)) return false;
  IpcMessage ready;
  if (!peer.Read(&ready) || ready.type != MessageType::kSessionReady || ready.session_id != init.session_id) return false;
  if (init_out) *init_out = init;
  if (session_out) *session_out = init.session_id;
  return true;
}

static void TestHeartbeatProtocolValidation() {
  IpcMessage hb;
  hb.type = MessageType::kHeartbeat; hb.message_id = NewMessageId(); hb.session_id = 123;
  std::string reason;
  EXPECT(ValidateMessage(hb, &reason));
  EXPECT(IsClientToServerType(MessageType::kHeartbeat));
  EXPECT(!IsServerToClientType(MessageType::kHeartbeat));

  IpcMessage ack;
  ack.type = MessageType::kHeartbeatAck; ack.message_id = NewMessageId(); ack.session_id = 123;
  EXPECT(ValidateMessage(ack, &reason));
  EXPECT(IsServerToClientType(MessageType::kHeartbeatAck));
  EXPECT(!IsClientToServerType(MessageType::kHeartbeatAck));

  IpcMessage bad = hb; bad.payload = "x"; EXPECT(!ValidateMessage(bad, &reason));
  bad = hb; bad.ticket_id = 1; EXPECT(!ValidateMessage(bad, &reason));
  bad = hb; bad.browser_instance_id = 2; EXPECT(!ValidateMessage(bad, &reason));
  bad = hb; bad.session_id = 0; EXPECT(!ValidateMessage(bad, &reason));
  bad = hb; bad.message_id = 0; EXPECT(!ValidateMessage(bad, &reason));

  std::string frame;
  EXPECT(Serialize(hb, &frame));
  IpcMessage out;
  EXPECT(Deserialize(frame.data(), frame.size(), &out, &reason));
  EXPECT(out.type == MessageType::kHeartbeat);
  EXPECT(out.session_id == hb.session_id);
  EXPECT(out.message_id == hb.message_id);
  EXPECT(out.payload.empty());
}

static void TestHeartbeatKeepsSessionAliveBeyondIdleTimeout() {
  std::cout << "TEST: 90-second real idle heartbeat stability\n";
  std::string pipe; EXPECT(MakePipeName(&pipe));
  auto key = GenerateRandomString(kSessionKeySize);
  IpcSecurityPolicy policy; // default idle_timeout_ms=60000
  IpcServer server(pipe, key, policy);
  LifecycleHandler handler;
  EXPECT(server.Start(&handler));

  std::atomic<uint32_t> heartbeat_acks{0};
  std::atomic<uint32_t> disconnects{0};
  std::mutex evmu;
  std::vector<std::string> events;
  auto log = [&](const std::string& e) { std::lock_guard<std::mutex> l(evmu); events.push_back(e); std::cerr << "  [hb-test] " << e << "\n"; };

  IpcClient client(pipe);
  const bool connected = client.Connect(server.ProtectedKeyForTest(),
    [&](const IpcMessage& msg) { if (msg.type == MessageType::kHeartbeatAck) heartbeat_acks.fetch_add(1); },
    [&](const std::string& reason) {
      disconnects.fetch_add(1);
      std::lock_guard<std::mutex> l(evmu);
      events.push_back(std::string("disconnect:") + reason);
      std::cerr << "  [hb-test] disconnect: " << reason << "\n";
    });
  EXPECT(connected);
  EXPECT(client.IsConnected());
  const uint64_t session_id = client.SessionId();
  EXPECT(session_id != 0);
  log(std::string("connected session_id=") + std::to_string(session_id));
  SleepMs(200);
  EXPECT(handler.OpenCount() == 1);
  EXPECT(server.ActiveSessionsForTest() == 1);
  EXPECT(server.Counters().authenticated_sessions == 1);

  const auto start = std::chrono::steady_clock::now();
  while (std::chrono::steady_clock::now() - start < std::chrono::seconds(95)) {
    SleepMs(1000);
    if (!client.IsConnected()) { log("client disconnected early"); break; }
  }
  const auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
      std::chrono::steady_clock::now() - start).count();
  log(std::string("elapsed_ms=") + std::to_string((long long)elapsed_ms));

  EXPECT(client.IsConnected());
  EXPECT_EQ_U64(client.SessionId(), session_id);
  EXPECT(handler.OpenCount() == 1);
  EXPECT(handler.CloseCount() == 0);
  EXPECT(server.ActiveSessionsForTest() == 1);
  EXPECT(server.Counters().authenticated_sessions == 1);
  EXPECT(server.Counters().expired_rejections == 0);
  EXPECT(disconnects.load() == 0);

  const uint32_t acks = heartbeat_acks.load();
  const auto counters = server.Counters();
  log(std::string("heartbeat_acks_client=") + std::to_string(acks));
  log(std::string("heartbeats_received_server=") + std::to_string(counters.heartbeats_received));
  log(std::string("heartbeat_acks_sent_server=") + std::to_string(counters.heartbeat_acks_sent));
  EXPECT(acks >= 4);
  EXPECT(counters.heartbeats_received >= 4);
  EXPECT(counters.heartbeat_acks_sent >= 4);
  EXPECT(counters.heartbeats_received == counters.heartbeat_acks_sent);

  client.Disconnect();
  SleepMs(300);
  EXPECT(!client.IsConnected());
  EXPECT(handler.CloseCount() == 1);
  EXPECT(server.ActiveSessionsForTest() == 0);
  {
    std::lock_guard<std::mutex> l(handler.mu);
    EXPECT(handler.closed.size() == 1);
    if (!handler.closed.empty()) EXPECT_EQ_U64(handler.closed[0], session_id);
  }
  server.Stop();
  std::cout << "  RESULT elapsed_ms=" << (long long)elapsed_ms
            << " session_id=" << session_id
            << " acks=" << acks
            << " server_hb_recv=" << counters.heartbeats_received
            << " server_hb_ack_sent=" << counters.heartbeat_acks_sent
            << " session_opened=" << handler.OpenCount()
            << " session_closed=" << handler.CloseCount() << "\n";
}

static void TestReconnectAfterDisconnect() {
  std::cout << "TEST: reconnect after intentional disconnect\n";
  std::string pipe; EXPECT(MakePipeName(&pipe));
  auto key = GenerateRandomString(kSessionKeySize);
  IpcServer server(pipe, key, IpcSecurityPolicy{});
  LifecycleHandler handler;
  EXPECT(server.Start(&handler));

  IpcClient c1(pipe);
  EXPECT(c1.Connect(server.ProtectedKeyForTest()));
  const uint64_t s1 = c1.SessionId();
  EXPECT(s1 != 0);
  SleepMs(100);
  EXPECT(handler.OpenCount() == 1);
  EXPECT(server.ActiveSessionsForTest() == 1);

  c1.Disconnect(); // intentional disconnect
  SleepMs(300);
  EXPECT(handler.CloseCount() >= 1);
  EXPECT(server.ActiveSessionsForTest() == 0);

  IpcClient c2(pipe);
  EXPECT(c2.Connect(server.ProtectedKeyForTest()));
  const uint64_t s2 = c2.SessionId();
  EXPECT(s2 != 0);
  EXPECT(s2 != s1); // replacement session gets new ID
  SleepMs(100);
  EXPECT(handler.OpenCount() == 2);
  EXPECT(server.ActiveSessionsForTest() == 1);
  EXPECT(server.Counters().authenticated_sessions == 2);

  // Old session cannot be used (it is disconnected/closed). New session is active.
  EXPECT(c2.IsConnected());
  // Prove new session still works by sending a heartbeat-like wait? easiest: wait response for a no-op by sending BrowserInstance.
  IpcMessage bi;
  bi.type = MessageType::kBrowserInstance; bi.message_id = NewMessageId(); bi.session_id = s2; bi.browser_instance_id = 42;
  EXPECT(c2.SendAsync(bi));
  SleepMs(100);
  EXPECT(c2.IsConnected());

  c2.Disconnect();
  SleepMs(200);
  EXPECT(server.ActiveSessionsForTest() == 0);
  server.Stop();
  std::cout << "  RESULT old_session=" << s1 << " new_session=" << s2 << " opened=" << handler.OpenCount() << " closed=" << handler.CloseCount() << "\n";
}

static void TestInvalidHeartbeatCases() {
  std::cout << "TEST: invalid heartbeat cases\n";
  std::string pipe; EXPECT(MakePipeName(&pipe));
  auto key = GenerateRandomString(kSessionKeySize);
  IpcServer server(pipe, key, IpcSecurityPolicy{});
  LifecycleHandler handler;
  EXPECT(server.Start(&handler));

  // Heartbeat with wrong session ID on an authenticated raw peer.
  {
    RawPeer peer;
    uint64_t sid = 0;
    EXPECT(AuthenticateRawPeer(peer, pipe, key, nullptr, &sid));
    IpcMessage hb;
    hb.type = MessageType::kHeartbeat; hb.message_id = NewMessageId(); hb.session_id = sid + 999;
    EXPECT(peer.Send(hb));
    SleepMs(200);
    EXPECT(server.Counters().protocol_rejections >= 1);
  }
  SleepMs(100);
  EXPECT(server.ActiveSessionsForTest() == 0);

  // Malformed heartbeat (payload non-empty) sent raw.
  {
    RawPeer peer;
    uint64_t sid = 0;
    EXPECT(AuthenticateRawPeer(peer, pipe, key, nullptr, &sid));
    IpcMessage bad;
    bad.type = MessageType::kHeartbeat; bad.message_id = NewMessageId(); bad.session_id = sid; bad.payload = "x";
    EXPECT(peer.SendRaw(BuildRawFrame(bad)));
    SleepMs(200);
    EXPECT(server.Counters().protocol_rejections >= 1);
  }
  SleepMs(100);
  EXPECT(server.ActiveSessionsForTest() == 0);

  // Heartbeat after explicit session terminate should not be accepted as active session.
  {
    RawPeer peer;
    uint64_t sid = 0;
    EXPECT(AuthenticateRawPeer(peer, pipe, key, nullptr, &sid));
    IpcMessage term;
    term.type = MessageType::kSessionTerminate; term.message_id = NewMessageId(); term.session_id = sid;
    EXPECT(peer.Send(term));
    SleepMs(200);
    EXPECT(server.ActiveSessionsForTest() == 0);
    IpcMessage hb;
    hb.type = MessageType::kHeartbeat; hb.message_id = NewMessageId(); hb.session_id = sid;
    peer.Send(hb); // best effort; no crash / no new session
    SleepMs(100);
    EXPECT(server.ActiveSessionsForTest() == 0);
  }

  // Duplicate heartbeat message_id should be rejected.
  {
    RawPeer peer;
    uint64_t sid = 0;
    EXPECT(AuthenticateRawPeer(peer, pipe, key, nullptr, &sid));
    IpcMessage hb;
    hb.type = MessageType::kHeartbeat; hb.message_id = NewMessageId(); hb.session_id = sid;
    EXPECT(peer.Send(hb));
    IpcMessage ack;
    EXPECT(peer.Read(&ack, 3000));
    EXPECT(ack.type == MessageType::kHeartbeatAck);
    EXPECT(ack.message_id == hb.message_id);
    EXPECT(peer.Send(hb)); // duplicate
    SleepMs(200);
    EXPECT(server.Counters().protocol_rejections >= 1);
  }
  SleepMs(100);

  // Host shutdown during connected idle client (client should observe disconnect/stop cleanly).
  {
    std::string pipe2; EXPECT(MakePipeName(&pipe2));
    auto key2 = GenerateRandomString(kSessionKeySize);
    IpcServer server2(pipe2, key2, IpcSecurityPolicy{});
    LifecycleHandler h2;
    EXPECT(server2.Start(&h2));
    std::atomic<bool> disconnected{false};
    IpcClient c(pipe2);
    EXPECT(c.Connect(server2.ProtectedKeyForTest(), {}, [&](const std::string&) { disconnected.store(true); }));
    EXPECT(c.IsConnected());
    SleepMs(100);
    server2.Stop();
    SleepMs(500);
    // client should become disconnected or be disconnectable without hang
    c.Disconnect();
    EXPECT(!c.IsConnected());
  }

  // Client shutdown during heartbeat exchange window (disconnect locally).
  {
    std::string pipe3; EXPECT(MakePipeName(&pipe3));
    auto key3 = GenerateRandomString(kSessionKeySize);
    IpcServer server3(pipe3, key3, IpcSecurityPolicy{});
    LifecycleHandler h3;
    EXPECT(server3.Start(&h3));
    IpcClient c(pipe3);
    EXPECT(c.Connect(server3.ProtectedKeyForTest()));
    SleepMs(100);
    c.Disconnect();
    SleepMs(300);
    EXPECT(server3.ActiveSessionsForTest() == 0);
    server3.Stop();
  }

  server.Stop();
}

int main() {
  std::cout << "ipc_heartbeat_tests: starting\n";
  TestHeartbeatProtocolValidation();
  TestInvalidHeartbeatCases();
  TestReconnectAfterDisconnect();
  TestHeartbeatKeepsSessionAliveBeyondIdleTimeout(); // real 95s idle
  std::cout << "ipc_heartbeat_tests: " << (g_failures == 0 ? "PASS" : "FAIL")
            << " (" << g_checks << " checks, " << g_failures << " failures)\n";
  return g_failures == 0 ? 0 : 1;
}
