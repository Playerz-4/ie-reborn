#pragma once
#include <string>
#include <functional>
#include <vector>

namespace reborn::bridge {

enum class MsgType { Navigate, Back, Forward, Refresh, Stop, UrlChanged, TitleChanged, LoadStarted, LoadFinished, LoadFailed, PopupRequest, DownloadRequest };

struct Message {
    MsgType type;
    std::wstring tab_id;
    std::wstring renderer_id;
    std::wstring url;    // for navigate/url_changed/popup
    std::wstring title;  // for title_changed
    std::wstring error;  // for load_failed
};

class Bridge {
public:
    using Handler = std::function<void(const Message&)>;
    void set_handler(Handler h) { handler_ = std::move(h); }
    // Source-only: real impl uses named pipe/IPC with authenticated per-user ACL.
    bool send(const Message& msg);
    void receive(const Message& msg) { if (handler_ && validate(msg)) handler_(msg); }
    static bool validate(const Message& msg);
private:
    Handler handler_;
};

} // namespace reborn::bridge
