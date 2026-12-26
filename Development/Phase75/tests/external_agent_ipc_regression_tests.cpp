#include <windows.h>
#include <chrono>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include "ipc/CefHostIpcBridge.h"
#include "ipc/IpcClient.h"
#include "ipc/IpcServer.h"
#include "router/NavigationRouter.h"

using namespace phase75;
using namespace phase75::ipc;
static int g_failures=0,g_checks=0;
#define EXPECT(cond) do { ++g_checks; if(!(cond)){ ++g_failures; std::cerr<<"FAIL line "<<__LINE__<<": "#cond"\n"; } } while(0)
static void SleepMs(uint32_t ms){ std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

int main(){
  // Test A/B/E/F: two clients, same client correlation ticket id (=1) must not collide.
  auto router = std::make_shared<NavigationRouter>([](uint32_t,const std::string&,std::string*){ return true; }, []{ return (uint64_t)GetTickCount64(); });
  std::string pipe; EXPECT(MakePipeName(&pipe));
  auto key = GenerateRandomString(kSessionKeySize);
  IpcSecurityPolicy policy; policy.reject_duplicate_pid = false;
  IpcServer server(pipe, key, policy);
  CefHostIpcBridge host(router, /*allow_external_ticket_creation=*/true);
  EXPECT(server.Start(&host));

  IpcClient clientA(pipe);
  IpcClient clientB(pipe);
  IpcMessage ackA; bool gotA=false;
  IpcMessage ackB; bool gotB=false;
  EXPECT(clientA.Connect(server.ProtectedKeyForTest(), [&](const IpcMessage& msg){ if(msg.type==MessageType::kNavigationAccepted||msg.type==MessageType::kNavigationRejected){ ackA=msg; gotA=true; } }, {}));
  EXPECT(clientB.Connect(server.ProtectedKeyForTest(), [&](const IpcMessage& msg){ if(msg.type==MessageType::kNavigationAccepted||msg.type==MessageType::kNavigationRejected){ ackB=msg; gotB=true; } }, {}));

  IpcMessage regA; regA.type=MessageType::kBrowserInstance; regA.message_id=NewMessageId(); regA.session_id=clientA.SessionId(); regA.browser_instance_id=101;
  IpcMessage regB; regB.type=MessageType::kBrowserInstance; regB.message_id=NewMessageId(); regB.session_id=clientB.SessionId(); regB.browser_instance_id=202;
  EXPECT(clientA.SendAsync(regA));
  EXPECT(clientB.SendAsync(regB));
  SleepMs(100);

  // Both use client correlation ticket_id=1 (the Case B collision scenario).
  IpcMessage navA; navA.type=MessageType::kNavigationRequest; navA.message_id=NewMessageId(); navA.session_id=clientA.SessionId(); navA.browser_instance_id=101; navA.ticket_id=1; navA.payload="https://example.com/a";
  IpcMessage navB; navB.type=MessageType::kNavigationRequest; navB.message_id=NewMessageId(); navB.session_id=clientB.SessionId(); navB.browser_instance_id=202; navB.ticket_id=1; navB.payload="https://example.com/b";
  EXPECT(clientA.SendAsync(navA));
  for(int i=0;i<50 && !gotA;i++) SleepMs(20);
  EXPECT(gotA);
  EXPECT(ackA.type == MessageType::kNavigationAccepted);
  EXPECT(ackA.ticket_id == 1); // ack correlates to client correlation id
  EXPECT(ackA.browser_instance_id == 101);

  EXPECT(clientB.SendAsync(navB));
  for(int i=0;i<50 && !gotB;i++) SleepMs(20);
  EXPECT(gotB);
  EXPECT(ackB.type == MessageType::kNavigationAccepted); // must NOT collide/reject
  EXPECT(ackB.ticket_id == 1); // correlation id preserved
  EXPECT(ackB.browser_instance_id == 202);

  EXPECT(host.ProcessedRequestsForTest() == 2);
  EXPECT(router->TicketCount() >= 2);

  // Test D: duplicate same session/browser/correlation ticket is rejected.
  IpcMessage dup=navA; dup.message_id=NewMessageId(); bool gotDup=false; IpcMessage ackDup;
  // need to listen on A again; simplest: send and check processed count doesn't grow
  size_t before = host.ProcessedRequestsForTest();
  EXPECT(clientA.SendAsync(dup));
  SleepMs(200);
  EXPECT(host.ProcessedRequestsForTest() == before); // duplicate rejected

  // Test D2: different correlation id same browser is accepted (legitimate separate request).
  IpcMessage navA2=navA; navA2.message_id=NewMessageId(); navA2.ticket_id=2; navA2.payload="https://example.com/a2";
  bool gotA2=false; IpcMessage ackA2;
  // use a fresh client to observe ack simply
  IpcClient clientA2(pipe);
  IpcMessage ackA2b; bool gotA2b=false;
  EXPECT(clientA2.Connect(server.ProtectedKeyForTest(), [&](const IpcMessage& msg){ if(msg.type==MessageType::kNavigationAccepted||msg.type==MessageType::kNavigationRejected){ ackA2b=msg; gotA2b=true; } }, {}));
  IpcMessage regA2; regA2.type=MessageType::kBrowserInstance; regA2.message_id=NewMessageId(); regA2.session_id=clientA2.SessionId(); regA2.browser_instance_id=303;
  EXPECT(clientA2.SendAsync(regA2)); SleepMs(100);
  IpcMessage navA2b=navA2; navA2b.session_id=clientA2.SessionId(); navA2b.browser_instance_id=303; navA2b.message_id=NewMessageId();
  EXPECT(clientA2.SendAsync(navA2b));
  for(int i=0;i<50 && !gotA2b;i++) SleepMs(20);
  EXPECT(gotA2b);
  EXPECT(ackA2b.type == MessageType::kNavigationAccepted);

  // Test C: browser identity mismatch (browser owned by other session) rejected.
  IpcMessage hijack=navB; hijack.message_id=NewMessageId(); hijack.session_id=clientA.SessionId(); hijack.browser_instance_id=202; hijack.ticket_id=99; hijack.payload="https://example.com/hijack";
  // send from A but claim browser 202 owned by B
  IpcClient clientC(pipe); IpcMessage ackC; bool gotC=false;
  EXPECT(clientC.Connect(server.ProtectedKeyForTest(), [&](const IpcMessage& msg){ if(msg.type==MessageType::kNavigationAccepted||msg.type==MessageType::kNavigationRejected){ ackC=msg; gotC=true; } }, {}));
  hijack.session_id=clientC.SessionId(); hijack.message_id=NewMessageId();
  // browser 202 is owned by clientB session; clientC should be rejected
  EXPECT(clientC.SendAsync(hijack));
  for(int i=0;i<50 && !gotC;i++) SleepMs(20);
  EXPECT(gotC);
  EXPECT(ackC.type == MessageType::kNavigationRejected);

  clientA.Disconnect(); clientB.Disconnect(); clientA2.Disconnect(); clientC.Disconnect();
  server.Stop();
  std::cout << "external_agent_ipc_regression_tests: " << (g_failures==0?"PASS":"FAIL") << " ("<<g_checks<<" checks, "<<g_failures<<" failures)\n";
  return g_failures==0?0:1;
}
