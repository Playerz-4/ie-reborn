#pragma once
#include "ipc/CefHostIpcBridge.h"
#include <fstream>
#include <mutex>
#include <string>
#include <iostream>
#include <chrono>
#include <iomanip>
#include <sstream>

namespace i95 {
class LoggingBridge final : public phase75::ipc::IpcServer::Handler {
 public:
  LoggingBridge(std::shared_ptr<phase75::NavigationRouter> router, std::wstring logPath)
    : inner_(std::move(router), /*allow_external_ticket_creation=*/true), logPath_(std::move(logPath)) {}
  std::optional<phase75::ipc::IpcMessage> OnMessage(const phase75::ipc::IpcMessage& msg,
                                                const phase75::ipc::ProcessIdentity& client,
                                                uint64_t session_id) override {
    Log("IPC_MESSAGE_RECEIVED", "type=" + std::to_string((int)msg.type) + " session=" + std::to_string(session_id) + " browser=" + std::to_string(msg.browser_instance_id) + " ticket=" + std::to_string(msg.ticket_id) + " pid=" + std::to_string(client.pid));
    Log("IPC_MESSAGE_AUTHENTICATED", "session=" + std::to_string(session_id));
    Log("IPC_MESSAGE_VALIDATED", "type=" + std::to_string((int)msg.type));
    auto out = inner_.OnMessage(msg, client, session_id);
    if (out.has_value()) {
      Log("ROUTER_EVENT_RECEIVED", "browser=" + std::to_string(msg.browser_instance_id) + " ticket=" + std::to_string(msg.ticket_id));
      if (out->type == phase75::ipc::MessageType::kNavigationAccepted) Log("ROUTER_EVENT_ACCEPTED", "browser=" + std::to_string(msg.browser_instance_id) + " ticket=" + std::to_string(out->ticket_id));
      else Log("ROUTER_EVENT_REJECTED", "reason=see_payload");
    }
    return out;
  }
  void OnSessionOpened(uint64_t session_id, const phase75::ipc::ProcessIdentity& client) override {
    Log("IPC_SESSION_READY", "session=" + std::to_string(session_id) + " pid=" + std::to_string(client.pid));
    inner_.OnSessionOpened(session_id, client);
  }
  void OnSessionClosed(uint64_t session_id, const phase75::ipc::ProcessIdentity& client) override {
    Log("IPC_DISCONNECTED", "session=" + std::to_string(session_id) + " pid=" + std::to_string(client.pid));
    inner_.OnSessionClosed(session_id, client);
  }
 private:
  void Log(const std::string& milestone, const std::string& detail) {
    using namespace std::chrono;
    auto now = system_clock::now();
    auto t = system_clock::to_time_t(now);
    std::tm tm{}; gmtime_s(&tm, &t);
    auto ms = duration_cast<milliseconds>(now.time_since_epoch()) % 1000;
    std::ostringstream os;
    os << std::put_time(&tm, "%Y-%m-%dT%H:%M:%S") << '.' << std::setfill('0') << std::setw(3) << ms.count() << "Z " << milestone;
    if(!detail.empty()) os << " " << detail;
    std::lock_guard<std::mutex> l(mu_);
    std::ofstream out(logPath_, std::ios::app);
    out << os.str() << "\n";
    std::cout << os.str() << "\n";
  }
  phase75::ipc::CefHostIpcBridge inner_;
  std::wstring logPath_;
  std::mutex mu_;
};
}
