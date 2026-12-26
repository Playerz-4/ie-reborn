#include <windows.h>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <chrono>
#include "ipc/IpcServer.h"
#include "LoggingBridge.h"
#include "ipc/IpcBootstrap.h"
#include "ipc/IpcCrypto.h"
#include "ipc/IpcIdentity.h"
#include "router/NavigationRouter.h"

int wmain(int argc, wchar_t** argv) {
  using namespace phase75;
  using namespace phase75::ipc;
  std::wstring bootstrap = DefaultBootstrapPath();
  for (int i=1;i<argc;i++){ if(wcscmp(argv[i],L"--bootstrap")==0 && i+1<argc) bootstrap=argv[++i]; }
  auto router = std::make_shared<NavigationRouter>([](uint32_t,const std::string&,std::string*){ return true; }, []{ return (uint64_t)GetTickCount64(); });
  std::string pipe; if(!MakePipeName(&pipe)){ std::cerr<<"pipe name failed\n"; return 2; }
  auto key = GenerateRandomString(kSessionKeySize);
  IpcSecurityPolicy policy; // strict defaults
  IpcServer server(pipe, key, policy);
  i95::LoggingBridge host(router, bootstrap + L".host.log");
  if(!server.Start(&host)){ std::cerr<<"server start failed\n"; return 3; }
  IpcBootstrapData bd; bd.pipe_name=pipe; bd.protected_key=server.ProtectedKeyForTest();
  std::string err;
  if(!WriteBootstrapFile(bootstrap, bd, &err)){ std::cerr<<"bootstrap write failed: "<<err<<"\n"; server.Stop(); return 4; }
  std::wcout<<L"HOST_READY pipe="<<std::wstring(pipe.begin(),pipe.end())<<L" bootstrap="<<bootstrap<<L"\n";
  std::wcout.flush();
  // Run until killed.
  for(;;) std::this_thread::sleep_for(std::chrono::seconds(1));
}

