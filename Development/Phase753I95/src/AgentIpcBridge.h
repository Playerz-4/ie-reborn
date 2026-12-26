#pragma once
#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include "ipc/IpcClient.h"
#include "ipc/IpcProtocol.h"

namespace ie_reborn::i95 {

struct AgentNavEvent {
  uint32_t browser_instance_id = 0;
  uint64_t ticket_id = 0; // agent-side correlation id
  std::string event_type;
  std::string url;
};

class AgentIpcBridge {
 public:
  AgentIpcBridge(std::string pipe_name, std::string protected_key)
      : pipe_name_(std::move(pipe_name)), protected_key_(std::move(protected_key)), client_(pipe_name_) {}
  ~AgentIpcBridge() { Stop(); }

  bool Start() {
    stop_ = false;
    bool ok = client_.Connect(protected_key_,
      [this](const phase75::ipc::IpcMessage& msg){ OnResponse(msg); },
      [this](const std::string& reason){ OnDisconnect(reason); });
    connected_ = ok;
    worker_ = std::thread([this]{ Worker(); });
    return ok;
  }
  void Stop() {
    stop_ = true;
    cv_.notify_all();
    if (worker_.joinable()) worker_.join();
    client_.Disconnect();
    connected_ = false;
  }
  bool Enqueue(const AgentNavEvent& ev) {
    std::lock_guard<std::mutex> l(mu_);
    if (queue_.size() >= max_queue_) { dropped_++; return false; }
    queue_.push_back(ev);
    cv_.notify_one();
    return true;
  }
  bool Connected() const { return connected_.load(); }
  uint64_t Sent() const { return sent_.load(); }
  uint64_t Dropped() const { return dropped_.load(); }

 private:
  void Worker() {
    while (!stop_) {
      AgentNavEvent ev;
      {
        std::unique_lock<std::mutex> l(mu_);
        cv_.wait_for(l, std::chrono::milliseconds(200), [&]{ return stop_ || !queue_.empty(); });
        if (stop_) break;
        if (queue_.empty()) continue;
        ev = queue_.front(); queue_.pop_front();
      }
      if (!client_.IsConnected()) {
        // reconnect attempt (simple)
        client_.Disconnect();
        connected_ = client_.Connect(protected_key_,
          [this](const phase75::ipc::IpcMessage& msg){ OnResponse(msg); },
          [this](const std::string& reason){ OnDisconnect(reason); });
        if (!client_.IsConnected()) { std::lock_guard<std::mutex> l(mu_); queue_.push_front(ev); std::this_thread::sleep_for(std::chrono::milliseconds(500)); continue; }
      }
      phase75::ipc::IpcMessage msg;
      msg.type = phase75::ipc::MessageType::kNavigationRequest;
      msg.message_id = phase75::ipc::NewMessageId();
      msg.session_id = client_.SessionId();
      msg.ticket_id = ev.ticket_id;
      msg.browser_instance_id = ev.browser_instance_id;
      msg.payload = ev.url;
      if (client_.SendAsync(msg)) sent_++; else { std::lock_guard<std::mutex> l(mu_); queue_.push_front(ev); }
    }
  }
  void OnResponse(const phase75::ipc::IpcMessage&) { acked_++; }
  void OnDisconnect(const std::string&) { connected_ = false; }

  std::string pipe_name_;
  std::string protected_key_;
  phase75::ipc::IpcClient client_;
  std::atomic<bool> stop_{false};
  std::atomic<bool> connected_{false};
  std::atomic<uint64_t> sent_{0};
  std::atomic<uint64_t> acked_{0};
  std::atomic<uint64_t> dropped_{0};
  size_t max_queue_ = 256;
  std::mutex mu_;
  std::condition_variable cv_;
  std::deque<AgentNavEvent> queue_;
  std::thread worker_;
};

} // namespace ie_reborn::i95
