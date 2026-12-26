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
  // Host side: router + authenticated IPC server (external-ticket mode, no CEF launch).
  auto router = std::make_shared<NavigationRouter>([](uint32_t,const std::string&,std::string*){ return true; }, []{ return (uint64_t)GetTickCount64(); });
  std::string pipe; EXPECT(MakePipeName(&pipe));
  auto key = GenerateRandomString(kSessionKeySize);
  IpcSecurityPolicy policy; policy.reject_duplicate_pid = false;
  IpcServer server(pipe, key, policy);
  CefHostIpcBridge host(router, /*allow_external_ticket_creation=*/true);
  EXPECT(server.Start(&host));

  // External-agent side: authenticate and send navigation events (no pre-existing ticket).
  IpcClient client(pipe);
  bool gotAccepted=false;
  EXPECT(client.Connect(server.ProtectedKeyForTest(), [&](const IpcMessage& msg){
    if(msg.type==MessageType::kNavigationAccepted) gotAccepted=true;
  }, {}));
  EXPECT(client.IsConnected());

  IpcMessage reg; reg.type=MessageType::kBrowserInstance; reg.message_id=NewMessageId(); reg.session_id=client.SessionId(); reg.browser_instance_id=42;
  EXPECT(client.SendAsync(reg));
  SleepMs(100);

  IpcMessage nav; nav.type=MessageType::kNavigationRequest; nav.message_id=NewMessageId(); nav.session_id=client.SessionId(); nav.browser_instance_id=42; nav.ticket_id=1001; nav.payload="https://example.com/from-agent";
  EXPECT(client.SendAsync(nav));
  for(int i=0;i<50 && !gotAccepted;i++) SleepMs(20);
  EXPECT(gotAccepted);
  EXPECT(host.ProcessedRequestsForTest() == 1);
  EXPECT(router->TicketCount() >= 1);

  // Second browser instance preserved separately.
  IpcMessage nav2=nav; nav2.message_id=NewMessageId(); nav2.browser_instance_id=43; nav2.ticket_id=1002; nav2.payload="https://example.com/second";
  EXPECT(client.SendAsync(nav2));
  SleepMs(200);
  EXPECT(host.ActiveBrowsersForTest() == 2);

  client.Disconnect();
  server.Stop();
  std::cout << "external_agent_ipc_tests: " << (g_failures==0?"PASS":"FAIL") << " ("<<g_checks<<" checks, "<<g_failures<<" failures)\n";
  return g_failures==0?0:1;
}
