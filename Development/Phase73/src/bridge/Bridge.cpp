#include "Bridge.h"
namespace reborn::bridge {

bool Bridge::validate(const Message& msg) {
    if (msg.tab_id.empty() || msg.renderer_id.empty()) return false;
    switch (msg.type) {
        case MsgType::Navigate: case MsgType::UrlChanged: case MsgType::PopupRequest: case MsgType::DownloadRequest:
            return !msg.url.empty();
        case MsgType::TitleChanged: return true; // title may be empty
        case MsgType::LoadFailed: return true;
        default: return true;
    }
}

bool Bridge::send(const Message& msg) {
    // TODO: write to named pipe \\.\pipe\reborn-<session>-<user>. No admin, per-user ACL.
    return validate(msg);
}

} // namespace reborn::bridge
