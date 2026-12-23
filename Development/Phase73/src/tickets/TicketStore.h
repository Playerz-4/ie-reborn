#pragma once
#include <string>
#include <unordered_map>
#include <chrono>
#include <random>
#include <stdexcept>

namespace reborn::tickets {

struct Ticket {
    std::wstring id;
    std::wstring tab_id;
    std::wstring renderer_id;
    std::wstring url;
    std::chrono::steady_clock::time_point expires_at;
    bool used = false;
};

class TicketStore {
public:
    explicit TicketStore(int ttl_seconds = 30) : ttl_seconds_(ttl_seconds) {}

    Ticket issue(const std::wstring& tab_id, const std::wstring& renderer_id, const std::wstring& url) {
        if (tab_id.empty() || renderer_id.empty() || url.empty()) throw std::invalid_argument("tab_id, renderer_id, url required");
        Ticket t;
        t.id = make_id();
        t.tab_id = tab_id;
        t.renderer_id = renderer_id;
        t.url = url;
        t.expires_at = std::chrono::steady_clock::now() + std::chrono::seconds(ttl_seconds_);
        tickets_[t.id] = t;
        return t;
    }

    Ticket consume(const std::wstring& ticket_id, const std::wstring& tab_id, const std::wstring& renderer_id, const std::wstring& url) {
        auto it = tickets_.find(ticket_id);
        if (it == tickets_.end()) throw std::out_of_range("unknown ticket");
        Ticket& t = it->second;
        if (t.used) throw std::runtime_error("ticket replay");
        if (std::chrono::steady_clock::now() >= t.expires_at) throw std::runtime_error("ticket expired");
        if (t.tab_id != tab_id || t.renderer_id != renderer_id || t.url != url) throw std::runtime_error("ticket mismatch");
        t.used = true;
        return t;
    }

private:
    int ttl_seconds_;
    std::unordered_map<std::wstring, Ticket> tickets_;
    std::mt19937_64 rng_{std::random_device{}()};

    std::wstring make_id() {
        static const wchar_t* hex = L"0123456789abcdef";
        std::wstring out; out.reserve(32);
        for (int i = 0; i < 32; ++i) out.push_back(hex[(rng_() >> (i % 16)) & 0xF]);
        return out;
    }
};

} // namespace reborn::tickets
