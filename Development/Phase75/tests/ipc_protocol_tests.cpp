#include <windows.h>
#include <cstdint>
#include <iostream>
#include <string>
#include "ipc/IpcAuth.h"
#include "ipc/IpcCrypto.h"
#include "ipc/IpcIdentity.h"
#include "ipc/IpcProtocol.h"
#include "ipc/NamedPipe.h"

using namespace phase75;
using namespace phase75::ipc;

static int g_failures = 0;
static int g_checks = 0;
#define EXPECT(cond) do { ++g_checks; if (!(cond)) { ++g_failures; \
  std::cerr << "FAIL line " << __LINE__ << ": " #cond << "\n"; } } while (0)

static IpcMessage MakeNav(uint64_t ticket = 42, uint32_t browser = 7,
                          const std::string& url = "https://example.com/") {
  IpcMessage m;
  m.type = MessageType::kNavigationRequest;
  m.message_id = NewMessageId();
  m.session_id = 12345;
  m.ticket_id = ticket;
  m.browser_instance_id = browser;
  m.payload = url;
  return m;
}

void TestRoundTrip() {
  auto m = MakeNav();
  std::string frame;
  EXPECT(Serialize(m, &frame));
  EXPECT(frame.size() == kHeaderSize + m.payload.size());
  IpcMessage out;
  std::string reason;
  EXPECT(Deserialize(frame.data(), frame.size(), &out, &reason));
  EXPECT(out.version == kProtocolVersion);
  EXPECT(out.type == m.type && out.message_id == m.message_id && out.session_id == m.session_id);
  EXPECT(out.ticket_id == m.ticket_id && out.browser_instance_id == m.browser_instance_id);
  EXPECT(out.payload == m.payload);
  EXPECT(reason.empty());
}

void TestInvalidTypesVersionsIds() {
  std::string reason, frame;
  auto m = MakeNav();
  m.version = 2;
  EXPECT(!Serialize(m, &frame));
  EXPECT(!ValidateMessage(m, &reason) && reason == "unsupported protocol version");
  m = MakeNav();
  m.type = static_cast<MessageType>(0);
  EXPECT(!Serialize(m, &frame));
  m.type = static_cast<MessageType>(11);
  EXPECT(!Serialize(m, &frame));
  m = MakeNav();
  m.message_id = 0;
  EXPECT(!Serialize(m, &frame));
  m = MakeNav();
  m.session_id = 0;
  EXPECT(!Serialize(m, &frame));
  m = MakeNav(0, 7);
  EXPECT(!Serialize(m, &frame));
  m = MakeNav(42, 0);
  EXPECT(!Serialize(m, &frame));
  EXPECT(IsClientToServerType(MessageType::kNavigationRequest));
  EXPECT(!IsClientToServerType(MessageType::kSessionInit));
  EXPECT(IsServerToClientType(MessageType::kSessionInit));
  EXPECT(!IsServerToClientType(MessageType::kNavigationRequest));
}

void TestLengthAndFrameValidation() {
  std::string reason, frame;
  auto m = MakeNav(42, 7, std::string(kMaxPayload + 1, 'a'));
  EXPECT(!ValidateMessage(m, &reason) && reason == "oversized payload");
  EXPECT(!Serialize(m, &frame));
  m = MakeNav();
  EXPECT(Serialize(m, &frame));
  IpcMessage out;
  EXPECT(!Deserialize(frame.data(), kHeaderSize - 1, &out, &reason));
  EXPECT(!Deserialize(frame.data(), frame.size() - 1, &out, &reason));
  EXPECT(!Deserialize(frame.data(), frame.size() + 1, &out, &reason));
  std::string bad = frame;
  bad[0] ^= 0xff;
  EXPECT(!Deserialize(bad.data(), bad.size(), &out, &reason) && reason == "bad magic");
  std::string huge = frame;
  huge[32] = static_cast<char>(0x7f); // payload_length[0]
  huge[33] = static_cast<char>(0x7f);
  huge[34] = static_cast<char>(0x7f);
  huge[35] = static_cast<char>(0x7f);
  EXPECT(!Deserialize(huge.data(), huge.size(), &out, &reason));
}

void TestUtf8AndUrlValidation() {
  std::string frame;
  EXPECT(IsValidUtf8("https://example.com/caf\xc3\xa9"));
  EXPECT(!IsValidUtf8(std::string("\xff", 1)));
  EXPECT(!IsValidUtf8(std::string("\xc0\xaf", 2)));       // overlong
  EXPECT(!IsValidUtf8(std::string("\xed\xa0\x80", 3)));   // surrogate
  EXPECT(!IsValidUtf8(std::string("\xe2\x82", 2)));       // truncated
  EXPECT(IsValidNavigationUrl("https://example.com/path?q=1"));
  EXPECT(IsValidNavigationUrl("http://localhost:8080/"));
  EXPECT(IsValidNavigationUrl("file:///C:/temp/a.txt"));
  EXPECT(IsValidNavigationUrl("about:blank"));
  EXPECT(!IsValidNavigationUrl("javascript:alert(1)"));
  EXPECT(!IsValidNavigationUrl("JAVASCRIPT:alert(1)"));
  EXPECT(!IsValidNavigationUrl("vbscript:msgbox(1)"));
  EXPECT(!IsValidNavigationUrl("data:text/html,<script>"));
  EXPECT(!IsValidNavigationUrl("https://example.com/a b"));
  EXPECT(!IsValidNavigationUrl(""));
  auto m = MakeNav(42, 7, "javascript:alert(1)");
  EXPECT(!Serialize(m, &frame));
}

void TestSessionPayloadsAndContract() {
  SessionInitPayload in;
  in.server_nonce = GenerateRandomString(kNonceSize);
  in.protected_key = std::string(128, 'K');
  std::string packed;
  EXPECT(PackSessionInit(in, &packed));
  SessionInitPayload out;
  EXPECT(UnpackSessionInit(packed, &out));
  EXPECT(out.server_nonce == in.server_nonce && out.protected_key == in.protected_key);
  EXPECT(!UnpackSessionInit(packed.substr(0, 10), &out));
  in.server_nonce = "short";
  EXPECT(!PackSessionInit(in, &packed));

  SessionAuthPayload a;
  a.client_nonce = GenerateRandomString(kNonceSize);
  a.hmac = GenerateRandomString(kNonceSize);
  SessionAuthPayload out_auth;
  EXPECT(PackSessionAuth(a, &packed) && UnpackSessionAuth(packed, &out_auth));
  EXPECT(out_auth.client_nonce == a.client_nonce && out_auth.hmac == a.hmac);
  EXPECT(!UnpackSessionAuth(std::string(63, 'x'), &a));

  NavigationIpcMessage c;
  c.ticket_id = 99;
  c.browser_instance_id = 5;
  c.url = "https://example.com/caf\xc3\xa9";
  c.status = "accepted";
  c.error = "none";
  EXPECT(EncodeNavigationPayload(c, &packed));
  NavigationIpcMessage d;
  EXPECT(DecodeNavigationPayload(packed, &d));
  EXPECT(d.ticket_id == c.ticket_id && d.browser_instance_id == c.browser_instance_id);
  EXPECT(d.url == c.url && d.status == c.status && d.error == c.error);
  IpcMessage m = MakeNav(99, 5, c.url);
  m.payload = packed;
  EXPECT(ToNavigationContract(m, &d) && d.status == "accepted");
  EXPECT(!DecodeNavigationPayload(std::string("\xff\xff\xff\xff", 4), &d));
}

void TestCryptoAndReplayGuard() {
  const std::string r1 = GenerateRandomString(kNonceSize);
  const std::string r2 = GenerateRandomString(kNonceSize);
  EXPECT(r1.size() == kNonceSize && r2.size() == kNonceSize && r1 != r2);
  const std::string key = GenerateRandomString(kSessionKeySize);
  std::string h1, h2;
  EXPECT(HmacSha256(key, "challenge", &h1) && HmacSha256(key, "challenge", &h2));
  EXPECT(h1.size() == kNonceSize && ConstantTimeEqual(h1, h2));
  EXPECT(HmacSha256(key, "challenge2", &h2) && !ConstantTimeEqual(h1, h2));
  EXPECT(!HmacSha256("", "challenge", &h1));

  std::string blob;
  EXPECT(ProtectUserBlob(key, &blob) && !blob.empty());
  std::string plain;
  EXPECT(UnprotectUserBlob(blob, &plain) && plain == key);
  std::string tampered = blob;
  tampered[tampered.size() / 2] ^= 0x01;
  EXPECT(!UnprotectUserBlob(tampered, &plain));

  ProcessIdentity id;
  EXPECT(GetCurrentProcessIdentity(&id) && id.pid == GetCurrentProcessId() && !id.sid.empty());
  std::string hmac;
  EXPECT(ComputeClientAuthHmac(key, r1, r2, 777, id, "\\\\.\\pipe\\test", &hmac));
  std::string transcript = BuildAuthTranscript(r1, r2, 777, id.pid, id.session_id, id.sid,
                                               "\\\\.\\pipe\\test");
  EXPECT(HmacSha256(key, transcript, &h1) && ConstantTimeEqual(h1, hmac));

  NonceReplayGuard guard(1000);
  EXPECT(guard.TryConsume(r1, r2, 100));
  EXPECT(!guard.TryConsume(r1, r2, 200));    // replay rejected
  EXPECT(guard.TryConsume(r1, r2, 1200));    // expired entry reusable after TTL
  EXPECT(!guard.IsSessionExpired(77, 100));
  guard.MarkSessionExpired(77, 100);
  EXPECT(guard.IsSessionExpired(77, 500));
  EXPECT(!guard.IsSessionExpired(77, 1200));
  EXPECT(guard.SizeForTest() > 0);
}

void TestPipeNameAndSddl() {
  std::string name, hex;
  EXPECT(MakePipeName(&name, &hex) && hex.size() == 32);
  EXPECT(PipeTransport::IsLocalPipeName(name));
  EXPECT(name.find("ie-reborn-p75-u") != std::string::npos);
  std::string name2, hex2;
  EXPECT(MakePipeName(&name2, &hex2) && name2 != name && hex2 != hex);
  EXPECT(!PipeTransport::IsLocalPipeName("\\\\remote\\pipe\\foo"));
  EXPECT(!PipeTransport::IsLocalPipeName("\\\\.\\pipe\\"));
  std::string sddl, deny;
  EXPECT(BuildUserOnlySddl(&sddl));
  EXPECT(sddl.find("D:P(A;;GA;;;") == 0);
  EXPECT(sddl.find("WD") == std::string::npos && sddl.find("AN") == std::string::npos);
  EXPECT(BuildDenyCurrentUserSddl(&deny));
  EXPECT(deny.find("D:P(D;;GA;;;") == 0);
  PSECURITY_DESCRIPTOR sd = nullptr;
  SECURITY_ATTRIBUTES sa{};
  EXPECT(CreateCustomSecurityAttributes(sddl, &sa, &sd) && sd != nullptr);
  if (sd) LocalFree(sd);
}

int main() {
  TestRoundTrip();
  TestInvalidTypesVersionsIds();
  TestLengthAndFrameValidation();
  TestUtf8AndUrlValidation();
  TestSessionPayloadsAndContract();
  TestCryptoAndReplayGuard();
  TestPipeNameAndSddl();
  std::cout << "ipc_protocol_tests: " << (g_failures == 0 ? "PASS" : "FAIL")
            << " (" << g_checks << " checks, " << g_failures << " failures)\n";
  return g_failures == 0 ? 0 : 1;
}
