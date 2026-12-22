// IE Reborn - HTTPS-first navigation policy.
//
// This module is deliberately free of Windows and Chromium headers so that the
// exact same code path is exercised by the CI unit tests and by the shipping
// browser.  It implements the "HTTPS-first and secure connections" rules:
//
//   * a bare domain typed by the user defaults to https://
//   * an explicit http:// navigation is upgraded to https:// when the host is
//     eligible (not loopback, not link-local, not an explicitly opted-out host)
//   * hosts covered by HSTS are always forced to https://
//   * nothing is ever silently downgraded or accepted without TLS
//
// The rules explicitly do NOT "blindly replace every HTTP URL with HTTPS":
// loopback and private-range hosts keep http:// so that local development
// servers and device dashboards keep working.

#pragma once

#include <string>
#include <vector>

namespace ierb::urlpolicy {

// ---------------------------------------------------------------------------
// Scheme classification
// ---------------------------------------------------------------------------

enum class Scheme {
    Unknown,
    Http,
    Https,
    Ws,
    Wss,
    File,
    Data,
    About,
    Blob,
    Javascript,
    ViewSource,
    Ftp,
    Mailto,
    Tel,
    Chrome,          // chrome:// and devtools://
    ChromeExtension, // chrome-extension://
    Res,             // internal resource scheme
    Ierb,            // ie-reborn internal scheme
    Data64
};

// Returns the scheme of `input`.  Scheme detection follows RFC 3986: a scheme
// is ALPHA *( ALPHA / DIGIT / "+" / "-" / "." ) followed by ":".
// `input` may be a full URL or a bare host ("example.com").
Scheme DetectScheme(const std::wstring& input);

// Lowercase scheme text without the trailing ':' ("https", "about", ...).
std::wstring SchemeName(Scheme scheme);

// True when the scheme is one that can be navigated by the browser engine.
bool IsNavigable(Scheme scheme);

// True when the scheme carries its own transport-level encryption.
bool IsSecure(Scheme scheme);

// ---------------------------------------------------------------------------
// Host helpers
// ---------------------------------------------------------------------------

// Extracts the host component of a URL.  Returns an empty string when the
// input has no host (for example "about:blank").
std::wstring ExtractHost(const std::wstring& url);

// True for hosts that must never be upgraded away from http://:
//   * "localhost" and any "*.localhost"
//   * IPv4/IPv6 loopback (127.0.0.0/8, ::1)
//   * IPv4 link-local (169.254.0.0/16) and "0.0.0.0"
//   * IPv6 unique-local (fc00::/7) and link-local (fe80::/10)
//   * the ".local" mDNS suffix
bool IsLocalHost(const std::wstring& host);

// True for hosts that are RFC1918 / CGNAT / private IPv4 ranges, or IPv6
// unique-local addresses.  These are typically plain-HTTP appliances on a
// local network.
bool IsPrivateHost(const std::wstring& host);

// True when a host must never be upgraded away from http://.  This is the
// union of IsLocalHost() and IsPrivateHost(): loopback, link-local and
// private-range addresses are overwhelmingly used by local development
// servers, routers, printers and NAS devices that only speak plain HTTP, and
// silently rewriting them to https:// would break them.
//
// This is the "do not blindly replace every HTTP URL with HTTPS" rule and the
// "do not unnecessarily break localhost or local development services" rule.
bool IsNonUpgradableHost(const std::wstring& host);

// True when `host` is an IP literal (v4 or v6).
bool IsIpLiteral(const std::wstring& host);

// ---------------------------------------------------------------------------
// HSTS store
// ---------------------------------------------------------------------------

// Minimal, portable HTTP Strict Transport Security store.  The browser loads
// the persisted list at startup and consults it before every navigation.
// `include_sub_domains` mirrors the HSTS directive of the same name.
class HstsStore {
public:
    // Records an HSTS policy for `host`.  Returns false when the host is empty
    // or is a loopback host (loopback is exempt from HSTS by definition).
    bool Add(const std::wstring& host, bool include_sub_domains);

    // Removes an HSTS policy.  Returns false when nothing was removed.
    bool Remove(const std::wstring& host);

    // True when `host` (or one of its parent domains, when the policy carries
    // include_sub_domains) is pinned to https://.
    bool IsForcedHttps(const std::wstring& host) const;

    // Number of stored policies.
    size_t size() const { return entries_.size(); }
    bool empty() const { return entries_.empty(); }
    void Clear() { entries_.clear(); }

    // Serialization used to persist the store next to the other profile data.
    // Format: one "host" or "host|includeSubDomains" record per line.
    std::vector<std::wstring> Serialize() const;
    static HstsStore Deserialize(const std::vector<std::wstring>& lines);

private:
    struct Entry {
        std::wstring host;
        bool include_sub_domains = false;
    };
    std::vector<Entry> entries_;
};

// ---------------------------------------------------------------------------
// Navigation policy
// ---------------------------------------------------------------------------

struct Options {
    // Upgrade eligible http:// navigations to https://.
    bool upgrade_http = true;
    // Hosts (and their sub-domains when `upgrade_excluded_include_subdomains`
    // is set) that must stay on http://.
    std::vector<std::wstring> upgrade_excluded_hosts;
    bool upgrade_excluded_include_subdomains = false;
    // Persisted HSTS policies.
    HstsStore hsts;
    // When true a host that is covered by HSTS may never be downgraded.
    bool enforce_hsts = true;
};

enum class Action {
    Navigate,    // navigate to Decision::url
    Blocked,     // refuse the navigation
    Unchanged    // nothing to do
};

struct Decision {
    Action action = Action::Navigate;
    std::wstring url;        // absolute URL to navigate to
    bool upgraded = false;   // an http:// -> https:// upgrade was applied
    bool hsts_forced = false;// HSTS pinned the host to https://
    bool insecure = false;   // the resulting URL is NOT encrypted
    std::wstring reason;     // human readable explanation (English)

    bool IsSecure() const { return !insecure; }
};

// Applies the HTTPS-first policy to user supplied input.
//   * empty input              -> "about:blank"
//   * "example.com"            -> "https://example.com"
//   * "http://example.com"     -> "https://example.com" (when eligible)
//   * "http://localhost:8080"  -> unchanged, insecure == true
//   * "https://example.com"    -> unchanged
//   * "about:blank"            -> unchanged
//   * "javascript:alert(1)"   -> unchanged (handled by the engine)
Decision Evaluate(const std::wstring& input, const Options& options);

// Convenience wrapper using default options.
Decision Evaluate(const std::wstring& input);

// ---------------------------------------------------------------------------
// Certificate policy
// ---------------------------------------------------------------------------

enum class CertificatePolicy {
    // Certificate problems are surfaced to the user and navigation fails.
    // This is the only policy the browser may use; "ignore" is not offered.
    Enforce
};

// Returns the certificate policy that must be applied to `url`.  Always
// Enforce - the module intentionally offers no way to bypass a bad
// certificate, so that a caller cannot silently downgrade security.
CertificatePolicy CertificatePolicyFor(const std::wstring& url);

// ---------------------------------------------------------------------------
// Well known endpoints (always https)
// ---------------------------------------------------------------------------

// Base URL used for browser update checks.
extern const wchar_t* const kUpdateCheckUrl;
// Base URL used for extension store requests.
extern const wchar_t* const kExtensionStoreUrl;
// Base URL of the Chromium DevTools frontend served locally by the engine.
extern const wchar_t* const kDevToolsUrl;

} // namespace ierb::urlpolicy
