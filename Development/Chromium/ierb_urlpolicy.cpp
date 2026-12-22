#include "ierb_urlpolicy.h"

#include <algorithm>
#include <cctype>

namespace ierb::urlpolicy {
namespace {

wchar_t Lower(wchar_t c) {
    return (c >= L'A' && c <= L'Z') ? static_cast<wchar_t>(c - L'A' + L'a') : c;
}

std::wstring ToLower(const std::wstring& s) {
    std::wstring out(s);
    for (wchar_t& c : out) c = Lower(c);
    return out;
}

bool IsAlpha(wchar_t c) {
    return (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z');
}

bool IsDigit(wchar_t c) {
    return c >= L'0' && c <= L'9';
}

bool IsSchemeChar(wchar_t c) {
    return IsAlpha(c) || IsDigit(c) || c == L'+' || c == L'-' || c == L'.';
}

std::wstring Trim(const std::wstring& s) {
    size_t a = s.find_first_not_of(L" \t\r\n");
    if (a == std::wstring::npos) return L"";
    size_t b = s.find_last_not_of(L" \t\r\n");
    return s.substr(a, b - a + 1);
}

// Parses an IPv4 dotted quad.  Returns false when `host` is not a valid
// dotted quad.  Leading/trailing spaces are not tolerated.
bool ParseIpv4(const std::wstring& host, unsigned char out[4]) {
    if (host.empty()) return false;
    size_t index = 0;
    for (int part = 0; part < 4; ++part) {
        if (index >= host.size() || !IsDigit(host[index])) return false;
        int value = 0;
        int digits = 0;
        while (index < host.size() && IsDigit(host[index])) {
            value = value * 10 + (host[index] - L'0');
            ++index;
            ++digits;
            if (digits > 3 || value > 255) return false;
        }
        out[part] = static_cast<unsigned char>(value);
        if (part < 3) {
            if (index >= host.size() || host[index] != L'.') return false;
            ++index;
        }
    }
    return index == host.size();
}

// Very small IPv6 recognizer: enough to classify ::1, fc00::/7 and fe80::/10.
bool ParseIpv6(const std::wstring& host, unsigned char* out, size_t out_size) {
    std::wstring h = host;
    if (h.size() >= 2 && h.front() == L'[' && h.back() == L']') {
        h = h.substr(1, h.size() - 2);
    }
    if (h.find(L':') == std::wstring::npos) return false;
    for (wchar_t c : h) {
        if (!IsDigit(c) && !(c >= L'a' && c <= L'f') && !(c >= L'A' && c <= L'F') &&
            c != L':' && c != L'.') {
            return false;
        }
    }
    // Expand "::" into a run of zero groups.
    std::vector<std::wstring> groups;
    std::wstring current;
    size_t double_colon = h.find(L"::");
    auto push_groups = [&](const std::wstring& text, std::vector<std::wstring>& into) {
        std::wstring item;
        for (wchar_t c : text) {
            if (c == L':') {
                if (!item.empty()) into.push_back(item);
                item.clear();
            } else {
                item.push_back(c);
            }
        }
        if (!item.empty()) into.push_back(item);
    };
    if (double_colon != std::wstring::npos) {
        push_groups(h.substr(0, double_colon), groups);
        std::vector<std::wstring> tail;
        push_groups(h.substr(double_colon + 2), tail);
        size_t missing = 8 - (groups.size() + tail.size());
        for (size_t i = 0; i < missing; ++i) groups.push_back(L"0");
        groups.insert(groups.end(), tail.begin(), tail.end());
    } else {
        push_groups(h, groups);
    }
    if (groups.size() != 8) return false;
    unsigned char bytes[16] = {0};
    for (size_t i = 0; i < 8; ++i) {
        const std::wstring& g = groups[i];
        if (g.size() > 4) return false;
        unsigned int value = 0;
        for (wchar_t c : g) {
            unsigned int digit;
            if (c >= L'0' && c <= L'9') digit = static_cast<unsigned>(c - L'0');
            else if (c >= L'a' && c <= L'f') digit = static_cast<unsigned>(c - L'a' + 10);
            else if (c >= L'A' && c <= L'F') digit = static_cast<unsigned>(c - L'A' + 10);
            else return false;
            value = value * 16 + digit;
        }
        bytes[i * 2] = static_cast<unsigned char>((value >> 8) & 0xFF);
        bytes[i * 2 + 1] = static_cast<unsigned char>(value & 0xFF);
    }
    if (out_size >= 16) {
        for (size_t i = 0; i < 16; ++i) out[i] = bytes[i];
    }
    return true;
}

// Splits "host:port" while respecting IPv6 brackets.
void SplitHostPort(const std::wstring& authority, std::wstring* host, std::wstring* port) {
    host->clear();
    port->clear();
    if (!authority.empty() && authority.front() == L'[') {
        size_t close = authority.find(L']');
        if (close == std::wstring::npos) {
            *host = authority;
            return;
        }
        *host = authority.substr(0, close + 1);
        if (close + 1 < authority.size() && authority[close + 1] == L':') {
            *port = authority.substr(close + 2);
        }
        return;
    }
    size_t colon = authority.find(L':');
    if (colon == std::wstring::npos) {
        *host = authority;
    } else {
        *host = authority.substr(0, colon);
        *port = authority.substr(colon + 1);
    }
}

bool MatchesHostPattern(const std::wstring& host, const std::wstring& pattern) {
    if (pattern.empty()) return false;
    if (host == pattern) return true;
    return host.size() > pattern.size() &&
           host.compare(host.size() - pattern.size(), pattern.size(), pattern) == 0 &&
           host[host.size() - pattern.size() - 1] == L'.';
}

} // namespace

// ---------------------------------------------------------------------------
// Scheme classification
// ---------------------------------------------------------------------------

Scheme DetectScheme(const std::wstring& input) {
    std::wstring s = Trim(input);
    if (s.empty()) return Scheme::Unknown;

    size_t colon = s.find(L':');
    if (colon == std::wstring::npos || colon == 0) return Scheme::Unknown;

    // A scheme may only contain ALPHA / DIGIT / "+" / "-" / "." and must
    // start with a letter.  Anything else is treated as "no scheme", which is
    // what makes "example.com:8080" resolve to host "example.com" and port
    // "8080" rather than to the scheme "example.com".
    if (!IsAlpha(s[0])) return Scheme::Unknown;
    for (size_t i = 1; i < colon; ++i) {
        if (!IsSchemeChar(s[i])) return Scheme::Unknown;
    }

    std::wstring name = ToLower(s.substr(0, colon));
    if (name == L"http") return Scheme::Http;
    if (name == L"https") return Scheme::Https;
    if (name == L"ws") return Scheme::Ws;
    if (name == L"wss") return Scheme::Wss;
    if (name == L"file") return Scheme::File;
    if (name == L"data") return Scheme::Data;
    if (name == L"about") return Scheme::About;
    if (name == L"blob") return Scheme::Blob;
    if (name == L"javascript") return Scheme::Javascript;
    if (name == L"view-source") return Scheme::ViewSource;
    if (name == L"ftp") return Scheme::Ftp;
    if (name == L"mailto") return Scheme::Mailto;
    if (name == L"tel") return Scheme::Tel;
    if (name == L"chrome") return Scheme::Chrome;
    if (name == L"chrome-extension") return Scheme::ChromeExtension;
    if (name == L"devtools") return Scheme::Chrome;
    if (name == L"res") return Scheme::Res;
    if (name == L"ierb") return Scheme::Ierb;
    return Scheme::Unknown;
}

std::wstring SchemeName(Scheme scheme) {
    switch (scheme) {
        case Scheme::Http: return L"http";
        case Scheme::Https: return L"https";
        case Scheme::Ws: return L"ws";
        case Scheme::Wss: return L"wss";
        case Scheme::File: return L"file";
        case Scheme::Data: return L"Data";
        case Scheme::About: return L"about";
        case Scheme::Blob: return L"blob";
        case Scheme::Javascript: return L"javascript";
        case Scheme::ViewSource: return L"view-source";
        case Scheme::Ftp: return L"ftp";
        case Scheme::Mailto: return L"mailto";
        case Scheme::Tel: return L"tel";
        case Scheme::Chrome: return L"chrome";
        case Scheme::ChromeExtension: return L"chrome-extension";
        case Scheme::Res: return L"res";
        case Scheme::Ierb: return L"ierb";
        default: return L"";
    }
}

bool IsNavigable(Scheme scheme) {
    switch (scheme) {
        case Scheme::Http:
        case Scheme::Https:
        case Scheme::Ws:
        case Scheme::Wss:
        case Scheme::File:
        case Scheme::Data:
        case Scheme::About:
        case Scheme::Blob:
        case Scheme::Javascript:
        case Scheme::ViewSource:
        case Scheme::Ftp:
        case Scheme::Chrome:
        case Scheme::ChromeExtension:
        case Scheme::Res:
        case Scheme::Ierb:
            return true;
        default:
            return false;
    }
}

bool IsSecure(Scheme scheme) {
    switch (scheme) {
        case Scheme::Https:
        case Scheme::Wss:
        case Scheme::File:
        case Scheme::Chrome:
        case Scheme::ChromeExtension:
        case Scheme::Res:
        case Scheme::Ierb:
            return true;
        case Scheme::About:
        case Scheme::Data:
        case Scheme::Blob:
        case Scheme::Javascript:
            // Local-only schemes; they never touch the network.
            return true;
        default:
            return false;
    }
}

// ---------------------------------------------------------------------------
// Host helpers
// ---------------------------------------------------------------------------

std::wstring ExtractHost(const std::wstring& url) {
    std::wstring s = Trim(url);
    size_t scheme_end = s.find(L"://");
    size_t start = 0;
    if (scheme_end != std::wstring::npos) {
        start = scheme_end + 3;
    } else {
        // "mailto:user@example.com" and friends have no authority component.
        size_t colon = s.find(L':');
        if (colon != std::wstring::npos && colon + 1 < s.size() && s[colon + 1] != L'/' &&
            s[colon + 1] != L'\\') {
            return L"";
        }
    }
    size_t end = s.find_first_of(L"/?#", start);
    std::wstring authority = s.substr(start, end == std::wstring::npos ? std::wstring::npos
                                                                       : end - start);
    // Strip userinfo.
    size_t at = authority.rfind(L'@');
    if (at != std::wstring::npos) authority = authority.substr(at + 1);
    std::wstring host, port;
    SplitHostPort(authority, &host, &port);
    return ToLower(host);
}

bool IsIpLiteral(const std::wstring& host) {
    unsigned char v4[4];
    if (ParseIpv4(host, v4)) return true;
    unsigned char v6[16];
    return ParseIpv6(host, v6, sizeof(v6));
}

bool IsLocalHost(const std::wstring& host) {
    std::wstring h = ToLower(Trim(host));
    if (h.empty()) return false;
    if (h == L"localhost") return true;
    if (MatchesHostPattern(h, L"localhost")) return true;   // *.localhost
    if (h == L"0.0.0.0") return true;
    if (h == L"::1" || h == L"[::1]") return true;
    if (h == L"broadcasthost") return true;
    if (h == L"host.docker.internal" || h == L"gateway.docker.internal") return true;
    if (MatchesHostPattern(h, L"local")) return true;        // *.local mDNS
    if (MatchesHostPattern(h, L"localhost.localdomain")) return true;

    unsigned char v4[4];
    if (ParseIpv4(h, v4)) {
        if (v4[0] == 127) return true;                       // 127.0.0.0/8
        if (v4[0] == 169 && v4[1] == 254) return true;       // 169.254.0.0/16
        return false;
    }
    unsigned char v6[16];
    if (ParseIpv6(h, v6, sizeof(v6))) {
        if ((v6[0] & 0xFE) == 0xFC) return true;            // fc00::/7
        if (v6[0] == 0xFE && (v6[1] & 0xC0) == 0x80) return true; // fe80::/10
        if (v6[15] == 1 && v6[0] == 0 && v6[1] == 0) return true;  // ::1
        return false;
    }
    return false;
}

bool IsPrivateHost(const std::wstring& host) {
    std::wstring h = ToLower(Trim(host));
    unsigned char v4[4];
    if (ParseIpv4(h, v4)) {
        if (v4[0] == 10) return true;
        if (v4[0] == 172 && v4[1] >= 16 && v4[1] <= 31) return true;
        if (v4[0] == 192 && v4[1] == 168) return true;
        if (v4[0] == 100 && v4[1] >= 64 && v4[1] <= 127) return true; // CGNAT
        if (v4[0] == 169 && v4[1] == 254) return true;
        return false;
    }
    unsigned char v6[16];
    if (ParseIpv6(h, v6, sizeof(v6))) {
        if ((v6[0] & 0xFE) == 0xFC) return true;
        if (v6[0] == 0xFE && (v6[1] & 0xC0) == 0x80) return true;
        return false;
    }
    return false;
}

bool IsNonUpgradableHost(const std::wstring& host) {
    return IsLocalHost(host) || IsPrivateHost(host);
}

// ---------------------------------------------------------------------------
// HSTS store
// ---------------------------------------------------------------------------

bool HstsStore::Add(const std::wstring& host, bool include_sub_domains) {
    std::wstring h = ToLower(Trim(host));
    if (h.empty()) return false;
    if (IsLocalHost(h)) return false;   // loopback is exempt from HSTS
    for (Entry& e : entries_) {
        if (e.host == h) {
            e.include_sub_domains = e.include_sub_domains || include_sub_domains;
            return true;
        }
    }
    entries_.push_back(Entry{h, include_sub_domains});
    return true;
}

bool HstsStore::Remove(const std::wstring& host) {
    std::wstring h = ToLower(Trim(host));
    for (size_t i = 0; i < entries_.size(); ++i) {
        if (entries_[i].host == h) {
            entries_.erase(entries_.begin() + static_cast<long>(i));
            return true;
        }
    }
    return false;
}

bool HstsStore::IsForcedHttps(const std::wstring& host) const {
    std::wstring h = ToLower(Trim(host));
    if (h.empty()) return false;
    for (const Entry& e : entries_) {
        if (h == e.host) return true;
        if (e.include_sub_domains && MatchesHostPattern(h, e.host)) return true;
    }
    return false;
}

std::vector<std::wstring> HstsStore::Serialize() const {
    std::vector<std::wstring> out;
    out.reserve(entries_.size());
    for (const Entry& e : entries_) {
        out.push_back(e.include_sub_domains ? e.host + L"|1" : e.host);
    }
    return out;
}

HstsStore HstsStore::Deserialize(const std::vector<std::wstring>& lines) {
    HstsStore store;
    for (const std::wstring& raw : lines) {
        std::wstring line = Trim(raw);
        if (line.empty() || line[0] == L'#') continue;
        bool include = false;
        size_t bar = line.find(L'|');
        if (bar != std::wstring::npos) {
            std::wstring flag = Trim(line.substr(bar + 1));
            include = (flag == L"1" || ToLower(flag) == L"true" || ToLower(flag) == L"yes");
            line = Trim(line.substr(0, bar));
        }
        store.Add(line, include);
    }
    return store;
}

// ---------------------------------------------------------------------------
// Navigation policy
// ---------------------------------------------------------------------------

namespace {

bool IsExcluded(const Options& options, const std::wstring& host) {
    for (const std::wstring& pattern : options.upgrade_excluded_hosts) {
        if (pattern.empty()) continue;
        if (options.upgrade_excluded_include_subdomains) {
            if (MatchesHostPattern(host, ToLower(pattern))) return true;
        } else if (host == ToLower(pattern)) {
            return true;
        }
    }
    return false;
}

// Replaces the scheme of an absolute http URL with https.
std::wstring UpgradeToHttps(const std::wstring& url) {
    // "http://" -> "https://"; the rest of the URL is preserved byte for byte.
    if (url.size() >= 7 && url.compare(0, 7, L"http://") == 0) {
        return L"https://" + url.substr(7);
    }
    if (url.size() >= 4 && url.compare(0, 4, L"http") == 0 &&
        url.size() > 4 && url[4] == L':') {
        return L"https:" + url.substr(5);
    }
    return url;
}

} // namespace

Decision Evaluate(const std::wstring& input, const Options& options) {
    Decision decision;
    std::wstring raw = Trim(input);

    if (raw.empty()) {
        decision.url = L"about:blank";
        decision.reason = L"Empty input";
        return decision;
    }

    Scheme scheme = DetectScheme(raw);

    // ---- no scheme: the user typed a bare host or host:port ---------------
    if (scheme == Scheme::Unknown) {
        std::wstring candidate = raw;
        // "example.com:8080" - DetectScheme rejected it because of the dot,
        // so it is a host with a port, not a scheme.
        std::wstring host;
        std::wstring port;
        SplitHostPort(candidate, &host, &port);
        host = ToLower(host);
        const bool local = IsNonUpgradableHost(host);
        const bool https = local ? false : true;
        decision.url = https ? L"https://" + candidate : L"http://" + candidate;
        decision.action = Action::Navigate;
        decision.insecure = !https;
        decision.reason = local
            ? L"No scheme supplied; kept plain HTTP for a local host"
            : L"No scheme supplied; defaulted to HTTPS";
        if (decision.insecure) {
            decision.reason += L" (connection is not encrypted)";
        }
        return decision;
    }

    // ---- explicit scheme --------------------------------------------------
    decision.url = raw;

    if (scheme == Scheme::Http) {
        std::wstring host = ExtractHost(raw);
        const bool local = IsNonUpgradableHost(host);
        const bool excluded = IsExcluded(options, host);
        const bool hsts = options.enforce_hsts && options.hsts.IsForcedHttps(host);

        if (hsts) {
            decision.url = UpgradeToHttps(raw);
            decision.upgraded = true;
            decision.hsts_forced = true;
            decision.reason = L"HSTS policy forces HTTPS for this host";
            return decision;
        }
        if (local || excluded) {
            decision.insecure = true;
            decision.reason = local
                ? L"Local host kept on HTTP; this connection is not encrypted"
                : L"Host is excluded from HTTPS upgrade; this connection is not encrypted";
            return decision;
        }
        if (options.upgrade_http) {
            decision.url = UpgradeToHttps(raw);
            decision.upgraded = true;
            decision.reason = L"Upgraded HTTP to HTTPS";
            return decision;
        }
        decision.insecure = true;
        decision.reason = L"HTTPS upgrade disabled; this connection is not encrypted";
        return decision;
    }

    if (scheme == Scheme::Https || scheme == Scheme::Wss) {
        decision.reason = L"Already secure";
        return decision;
    }

    if (scheme == Scheme::Ws) {
        decision.insecure = true;
        decision.reason = L"Insecure WebSocket; this connection is not encrypted";
        return decision;
    }

    // ---- other schemes: never rewritten, never claimed to be encrypted -----
    decision.reason = L"Scheme handled by the engine";
    decision.insecure = !IsSecure(scheme);
    return decision;
}

Decision Evaluate(const std::wstring& input) {
    Options options;
    return Evaluate(input, options);
}

// ---------------------------------------------------------------------------
// Certificate policy
// ---------------------------------------------------------------------------

CertificatePolicy CertificatePolicyFor(const std::wstring& url) {
    (void)url;
    // The browser must never silently ignore a certificate error.  There is
    // deliberately no "ignore" value in this enum.
    return CertificatePolicy::Enforce;
}

// ---------------------------------------------------------------------------
// Well known endpoints
// ---------------------------------------------------------------------------

const wchar_t* const kUpdateCheckUrl = L"https://update.ierb.invalid/check";
const wchar_t* const kExtensionStoreUrl = L"https://store.ierb.invalid/extensions";
const wchar_t* const kDevToolsUrl = L"devtools://devtools/bundled/inspector.html";

} // namespace ierb::urlpolicy
