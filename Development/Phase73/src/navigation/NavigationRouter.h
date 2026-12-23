#pragma once
#include <string>
#include <unordered_map>
#include <cwctype>

namespace reborn::nav {

struct RouteResult {
    enum class Action { Navigate, Search, Ignore } action = Action::Ignore;
    std::wstring url;
    std::wstring reason;
};

class NavigationRouter {
public:
    std::wstring normalize(const std::wstring& raw) const {
        std::wstring s = trim(raw);
        if (s.empty()) return L"";
        std::wstring lower = tolower(s);
        if (starts_with(lower, L"about:") || starts_with(lower, L"javascript:") || starts_with(lower, L"res:")) return s;
        if (lower.find(L"://") != std::wstring::npos) return s;
        bool has_space = s.find(L' ') != std::wstring::npos;
        bool domain_like = !has_space && (s.find(L'.') != std::wstring::npos || starts_with(lower, L"localhost"));
        if (domain_like) return L"https://" + s;
        return L"https://www.bing.com/search?q=" + url_encode(s);
    }

    bool is_supported_for_vega(const std::wstring& url) const {
        auto l = tolower(url);
        return starts_with(l, L"http://") || starts_with(l, L"https://") || starts_with(l, L"file://");
    }

    RouteResult classify(const std::wstring& raw) const {
        std::wstring s = trim(raw);
        if (s.empty()) return {RouteResult::Action::Ignore, L"", L"empty"};
        std::wstring lower = tolower(s);
        if (starts_with(lower, L"javascript:") || starts_with(lower, L"vbscript:")) return {RouteResult::Action::Ignore, s, L"script-url"};
        if (starts_with(lower, L"about:blank")) return {RouteResult::Action::Ignore, s, L"about-blank"};
        if (starts_with(lower, L"res://")) return {RouteResult::Action::Ignore, s, L"ie-resource"};
        std::wstring normalized = normalize(s);
        if (!is_supported_for_vega(normalized)) return {RouteResult::Action::Ignore, normalized, L"unsupported-scheme"};
        bool has_space = s.find(L' ') != std::wstring::npos;
        bool domain_like = !has_space && (s.find(L'.') != std::wstring::npos || starts_with(lower, L"localhost"));
        if (s.find(L"://") == std::wstring::npos && !domain_like) return {RouteResult::Action::Search, normalized, L"bing-search"};
        return {RouteResult::Action::Navigate, normalized, L"supported-url"};
    }

    RouteResult route_for_tab(const std::wstring& tab_id, const std::wstring& raw) {
        RouteResult r = classify(raw);
        if (r.action == RouteResult::Action::Ignore) return r;
        auto it = last_by_tab_.find(tab_id);
        if (it != last_by_tab_.end() && it->second == r.url) return {RouteResult::Action::Ignore, r.url, L"duplicate"};
        last_by_tab_[tab_id] = r.url;
        return r;
    }

private:
    std::unordered_map<std::wstring, std::wstring> last_by_tab_;

    static std::wstring trim(const std::wstring& s) {
        size_t a = 0; while (a < s.size() && iswspace(s[a])) ++a;
        size_t b = s.size(); while (b > a && iswspace(s[b-1])) --b;
        return s.substr(a, b-a);
    }
    static std::wstring tolower(std::wstring s) { for (auto& c : s) c = (wchar_t)towlower(c); return s; }
    static bool starts_with(const std::wstring& s, const std::wstring& p) { return s.size() >= p.size() && s.compare(0, p.size(), p) == 0; }
    static std::wstring url_encode(const std::wstring& s) {
        // Minimal UTF-8/ASCII-safe encoding for search queries.
        std::wstring out;
        for (wchar_t c : s) {
            if ((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9') || c==L'-'||c==L'_'||c==L'.'||c==L'~') {
                out.push_back(c);
            } else if (c == L' ') {
                out.push_back(L'+');
            } else {
                // percent-encode as UTF-8 bytes
                unsigned int cp = (unsigned int)c;
                char buf[8]; int n = 0;
                if (cp < 0x80) { buf[n++] = (char)cp; }
                else if (cp < 0x800) { buf[n++] = (char)(0xC0 | (cp>>6)); buf[n++] = (char)(0x80 | (cp&0x3F)); }
                else { buf[n++] = (char)(0xE0 | (cp>>12)); buf[n++] = (char)(0x80 | ((cp>>6)&0x3F)); buf[n++] = (char)(0x80 | (cp&0x3F)); }
                const wchar_t* hex = L"0123456789ABCDEF";
                for (int i=0;i<n;i++) { out.push_back(L'%'); out.push_back(hex[(buf[i]>>4)&0xF]); out.push_back(hex[buf[i]&0xF]); }
            }
        }
        return out;
    }
};

} // namespace reborn::nav
