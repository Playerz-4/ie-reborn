#pragma once
#include <string>
#include <vector>
#include <optional>
#include <cstdint>

namespace reborn::bridge {

enum class MsgType {
    Navigate, Back, Forward, Refresh, Stop, Shutdown,
    UrlChanged, TitleChanged, LoadStarted, LoadFinished, LoadFailed,
    PopupRequest, DownloadRequest, Ack, Error
};

struct Message {
    MsgType type = MsgType::Error;
    std::wstring tab_id;
    std::wstring renderer_id;
    std::wstring request_id;
    std::wstring url;      // navigate/url_changed/popup/download
    std::wstring title;    // title_changed
    std::wstring error;    // load_failed/error
    std::wstring ticket_id; // required for Navigate (single-use ticket validated by host)
};

struct ValidationResult {
    bool ok = false;
    std::wstring reason;
};

// Validation rules (source-level). No unrestricted filesystem/registry commands.
inline ValidationResult validate(const Message& msg) {
    if (msg.tab_id.empty()) return {false, L"tab_id required"};
    if (msg.renderer_id.empty()) return {false, L"renderer_id required"};
    if (msg.request_id.empty()) return {false, L"request_id required"};
    switch (msg.type) {
        case MsgType::Navigate:
            if (msg.url.empty()) return {false, L"navigate.url required"};
            if (msg.ticket_id.empty()) return {false, L"navigate.ticket_id required"};
            return {true, L""};
        case MsgType::UrlChanged:
        case MsgType::PopupRequest:
        case MsgType::DownloadRequest:
            if (msg.url.empty()) return {false, L"url required"};
            return {true, L""};
        case MsgType::TitleChanged:
        case MsgType::LoadStarted:
        case MsgType::LoadFinished:
        case MsgType::Back:
        case MsgType::Forward:
        case MsgType::Refresh:
        case MsgType::Stop:
        case MsgType::Shutdown:
        case MsgType::Ack:
        case MsgType::LoadFailed:
        case MsgType::Error:
            return {true, L""};
    }
    return {false, L"unknown type"};
}

inline bool is_renderer_to_host_allowed(MsgType t) {
    switch (t) {
        case MsgType::UrlChanged:
        case MsgType::TitleChanged:
        case MsgType::LoadStarted:
        case MsgType::LoadFinished:
        case MsgType::LoadFailed:
        case MsgType::PopupRequest:
        case MsgType::DownloadRequest:
        case MsgType::Ack:
        case MsgType::Error:
            return true;
        default:
            return false; // renderer must not command host/navigation
    }
}

inline bool is_host_to_renderer_allowed(MsgType t) {
    switch (t) {
        case MsgType::Navigate:
        case MsgType::Back:
        case MsgType::Forward:
        case MsgType::Refresh:
        case MsgType::Stop:
        case MsgType::Shutdown:
        case MsgType::Ack:
        case MsgType::Error:
            return true;
        default:
            return false;
    }
}

} // namespace reborn::bridge
