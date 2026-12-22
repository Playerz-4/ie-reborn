// Tests for the HTTPS-first navigation policy (Development/Chromium/ierb_urlpolicy.*).
//
// These tests encode the rules from the "HTTPS-first and secure connections"
// section of the project brief.  Every assertion here is executable on both
// Linux (developer loop) and Windows (GitHub Actions).

#include "ierb_test.h"
#include "ierb_urlpolicy.h"

using ierb::urlpolicy::Decision;
using ierb::urlpolicy::Evaluate;
using ierb::urlpolicy::HstsStore;
using ierb::urlpolicy::Options;
using ierb::urlpolicy::Scheme;

namespace {

Options DefaultOptions() {
    return Options();
}

} // namespace

// ---------------------------------------------------------------------------
// Scheme detection
// ---------------------------------------------------------------------------

TEST(UrlPolicy, DetectsCommonSchemes) {
    EXPECT_TRUE(ierb::urlpolicy::DetectScheme(L"http://example.com") == Scheme::Http);
    EXPECT_TRUE(ierb::urlpolicy::DetectScheme(L"HTTPS://example.com") == Scheme::Https);
    EXPECT_TRUE(ierb::urlpolicy::DetectScheme(L"about:blank") == Scheme::About);
    EXPECT_TRUE(ierb::urlpolicy::DetectScheme(L"file:///C:/Windows") == Scheme::File);
    EXPECT_TRUE(ierb::urlpolicy::DetectScheme(L"data:text/html,hi") == Scheme::Data);
    EXPECT_TRUE(ierb::urlpolicy::DetectScheme(L"javascript:void(0)") == Scheme::Javascript);
    EXPECT_TRUE(ierb::urlpolicy::DetectScheme(L"view-source:https://example.com") ==
                Scheme::ViewSource);
    EXPECT_TRUE(ierb::urlpolicy::DetectScheme(L"chrome://version") == Scheme::Chrome);
    EXPECT_TRUE(ierb::urlpolicy::DetectScheme(L"devtools://devtools/x.html") == Scheme::Chrome);
    EXPECT_TRUE(ierb::urlpolicy::DetectScheme(L"chrome-extension://abc/x.html") ==
                Scheme::ChromeExtension);
    EXPECT_TRUE(ierb::urlpolicy::DetectScheme(L"res://frame.png") == Scheme::Res);
}

TEST(UrlPolicy, BareHostHasNoScheme) {
    EXPECT_TRUE(ierb::urlpolicy::DetectScheme(L"example.com") == Scheme::Unknown);
    EXPECT_TRUE(ierb::urlpolicy::DetectScheme(L"example.com/path?q=1") == Scheme::Unknown);
    // "example.com:8080" must not be parsed as the scheme "example.com".
    EXPECT_TRUE(ierb::urlpolicy::DetectScheme(L"example.com:8080") == Scheme::Unknown);
    EXPECT_TRUE(ierb::urlpolicy::DetectScheme(L"") == Scheme::Unknown);
    EXPECT_TRUE(ierb::urlpolicy::DetectScheme(L"   ") == Scheme::Unknown);
}

// ---------------------------------------------------------------------------
// Host extraction
// ---------------------------------------------------------------------------

TEST(UrlPolicy, ExtractsHost) {
    EXPECT_TRUE(ierb::urlpolicy::ExtractHost(L"https://www.example.com/a/b") ==
                L"www.example.com");
    EXPECT_TRUE(ierb::urlpolicy::ExtractHost(L"https://user:pw@example.com/x") ==
                L"example.com");
    EXPECT_TRUE(ierb::urlpolicy::ExtractHost(L"http://example.com:8080/x") == L"example.com");
    EXPECT_TRUE(ierb::urlpolicy::ExtractHost(L"http://[::1]:8080/x") == L"[::1]");
    EXPECT_TRUE(ierb::urlpolicy::ExtractHost(L"about:blank") == L"");
    EXPECT_TRUE(ierb::urlpolicy::ExtractHost(L"mailto:user@example.com") == L"");
    EXPECT_TRUE(ierb::urlpolicy::ExtractHost(L"https://EXAMPLE.COM/") == L"example.com");
}

TEST(UrlPolicy, ClassifiesLocalHosts) {
    EXPECT_TRUE(ierb::urlpolicy::IsLocalHost(L"localhost"));
    EXPECT_TRUE(ierb::urlpolicy::IsLocalHost(L"app.localhost"));
    EXPECT_TRUE(ierb::urlpolicy::IsLocalHost(L"127.0.0.1"));
    EXPECT_TRUE(ierb::urlpolicy::IsLocalHost(L"127.1.2.3"));
    EXPECT_TRUE(ierb::urlpolicy::IsLocalHost(L"0.0.0.0"));
    EXPECT_TRUE(ierb::urlpolicy::IsLocalHost(L"::1"));
    EXPECT_TRUE(ierb::urlpolicy::IsLocalHost(L"[::1]"));
    EXPECT_TRUE(ierb::urlpolicy::IsLocalHost(L"169.254.1.1"));
    EXPECT_TRUE(ierb::urlpolicy::IsLocalHost(L"printer.local"));
    EXPECT_FALSE(ierb::urlpolicy::IsLocalHost(L"example.com"));
    EXPECT_FALSE(ierb::urlpolicy::IsLocalHost(L"notlocalhost.com"));
    // A RFC1918 address is a private *network* address, not a loopback one.
    EXPECT_FALSE(ierb::urlpolicy::IsLocalHost(L"192.168.0.10"));
}

TEST(UrlPolicy, NonUpgradableHostsCoverLocalAndPrivateRanges) {
    // Loopback and private-range hosts must keep working over plain HTTP.
    EXPECT_TRUE(ierb::urlpolicy::IsNonUpgradableHost(L"localhost"));
    EXPECT_TRUE(ierb::urlpolicy::IsNonUpgradableHost(L"127.0.0.1"));
    EXPECT_TRUE(ierb::urlpolicy::IsNonUpgradableHost(L"192.168.0.10"));
    EXPECT_TRUE(ierb::urlpolicy::IsNonUpgradableHost(L"10.1.2.3"));
    EXPECT_TRUE(ierb::urlpolicy::IsNonUpgradableHost(L"172.16.0.1"));
    EXPECT_TRUE(ierb::urlpolicy::IsNonUpgradableHost(L"::1"));
    EXPECT_FALSE(ierb::urlpolicy::IsNonUpgradableHost(L"example.com"));
    EXPECT_FALSE(ierb::urlpolicy::IsNonUpgradableHost(L"93.184.216.34"));
}

TEST(UrlPolicy, ClassifiesPrivateHosts) {
    EXPECT_TRUE(ierb::urlpolicy::IsPrivateHost(L"10.0.0.5"));
    EXPECT_TRUE(ierb::urlpolicy::IsPrivateHost(L"172.16.4.4"));
    EXPECT_TRUE(ierb::urlpolicy::IsPrivateHost(L"192.168.1.1"));
    EXPECT_FALSE(ierb::urlpolicy::IsPrivateHost(L"172.32.0.1"));
    EXPECT_FALSE(ierb::urlpolicy::IsPrivateHost(L"example.com"));
}

// ---------------------------------------------------------------------------
// Requirement: default to HTTPS when no protocol is supplied
// ---------------------------------------------------------------------------

TEST(UrlPolicy, BareDomainDefaultsToHttps) {
    Decision d = Evaluate(L"example.com");
    EXPECT_EQ(d.url, std::wstring(L"https://example.com"));
    EXPECT_TRUE(d.upgraded == false);   // nothing to upgrade, it was defaulted
    EXPECT_TRUE(d.insecure == false);
    EXPECT_TRUE(d.action == ierb::urlpolicy::Action::Navigate);
}

TEST(UrlPolicy, BareDomainWithPathAndPortDefaultsToHttps) {
    Decision d = Evaluate(L"example.com/some/path?q=1");
    EXPECT_EQ(d.url, std::wstring(L"https://example.com/some/path?q=1"));

    Decision port = Evaluate(L"example.com:8443/admin");
    EXPECT_EQ(port.url, std::wstring(L"https://example.com:8443/admin"));
}

TEST(UrlPolicy, BareLocalhostStaysOnHttp) {
    Decision d = Evaluate(L"localhost:3000");
    EXPECT_EQ(d.url, std::wstring(L"http://localhost:3000"));
    EXPECT_TRUE(d.insecure == true);
    EXPECT_TRUE(d.reason.find(L"not encrypted") != std::wstring::npos);
}

// ---------------------------------------------------------------------------
// Requirement: upgrade eligible HTTP navigation requests to HTTPS
// ---------------------------------------------------------------------------

TEST(UrlPolicy, UpgradesEligibleHttpNavigation) {
    Decision d = Evaluate(L"http://example.com/page");
    EXPECT_EQ(d.url, std::wstring(L"https://example.com/page"));
    EXPECT_TRUE(d.upgraded);
    EXPECT_TRUE(d.insecure == false);
}

TEST(UrlPolicy, UpgradePreservesPathQueryAndFragment) {
    Decision d = Evaluate(L"http://example.com/a/b?q=1&r=2#frag");
    EXPECT_EQ(d.url, std::wstring(L"https://example.com/a/b?q=1&r=2#frag"));
}

TEST(UrlPolicy, UpgradeCanBeDisabled) {
    Options options = DefaultOptions();
    options.upgrade_http = false;
    Decision d = Evaluate(L"http://example.com", options);
    EXPECT_EQ(d.url, std::wstring(L"http://example.com"));
    EXPECT_TRUE(d.upgraded == false);
    EXPECT_TRUE(d.insecure == true);
}

// ---------------------------------------------------------------------------
// Requirement: do not blindly replace every HTTP URL with HTTPS
// ---------------------------------------------------------------------------

TEST(UrlPolicy, LocalDevelopmentServersAreNotBroken) {
    Decision loopback = Evaluate(L"http://127.0.0.1:8080/index.html");
    EXPECT_EQ(loopback.url, std::wstring(L"http://127.0.0.1:8080/index.html"));
    EXPECT_TRUE(loopback.insecure == true);

    Decision v6 = Evaluate(L"http://[::1]:3000/");
    EXPECT_EQ(v6.url, std::wstring(L"http://[::1]:3000/"));
    EXPECT_TRUE(v6.insecure == true);

    Decision lan = Evaluate(L"http://192.168.1.10/admin");
    EXPECT_EQ(lan.url, std::wstring(L"http://192.168.1.10/admin"));
    EXPECT_TRUE(lan.insecure == true);
}

TEST(UrlPolicy, ExcludedHostsStayOnHttp) {
    Options options = DefaultOptions();
    options.upgrade_excluded_hosts.push_back(L"intranet.example");
    Decision d = Evaluate(L"http://intranet.example/x", options);
    EXPECT_EQ(d.url, std::wstring(L"http://intranet.example/x"));
    EXPECT_TRUE(d.insecure == true);
}

TEST(UrlPolicy, InsecureConnectionsAreNeverClaimedToBeEncrypted) {
    Decision d = Evaluate(L"http://192.168.1.10/");
    EXPECT_TRUE(d.insecure == true);
    EXPECT_TRUE(d.IsSecure() == false);
    // The reason text must tell the user the connection is not encrypted.
    EXPECT_TRUE(d.reason.find(L"not encrypted") != std::wstring::npos);
}

// ---------------------------------------------------------------------------
// Requirement: support HSTS
// ---------------------------------------------------------------------------

TEST(UrlPolicy, HstsForcesHttpsEvenWhenUpgradeIsDisabled) {
    HstsStore store;
    EXPECT_TRUE(store.Add(L"secure.example", false));

    Options options = DefaultOptions();
    options.upgrade_http = false;
    options.hsts = store;

    Decision d = Evaluate(L"http://secure.example/", options);
    EXPECT_EQ(d.url, std::wstring(L"https://secure.example/"));
    EXPECT_TRUE(d.hsts_forced);
    EXPECT_TRUE(d.insecure == false);
}

TEST(UrlPolicy, HstsIncludeSubDomainsCoversChildren) {
    HstsStore store;
    store.Add(L"example.com", true);
    EXPECT_TRUE(store.IsForcedHttps(L"example.com"));
    EXPECT_TRUE(store.IsForcedHttps(L"api.example.com"));
    EXPECT_TRUE(store.IsForcedHttps(L"a.b.example.com"));
    EXPECT_TRUE(store.IsForcedHttps(L"notexample.com") == false);
}

TEST(UrlPolicy, HstsWithoutIncludeSubDomainsDoesNotCoverChildren) {
    HstsStore store;
    store.Add(L"example.com", false);
    EXPECT_TRUE(store.IsForcedHttps(L"example.com"));
    EXPECT_TRUE(store.IsForcedHttps(L"api.example.com") == false);
}

TEST(UrlPolicy, HstsRoundTripsThroughSerialization) {
    HstsStore store;
    store.Add(L"a.example", true);
    store.Add(L"b.example", false);

    std::vector<std::wstring> lines = store.Serialize();
    EXPECT_EQ(lines.size(), static_cast<size_t>(2));

    HstsStore restored = HstsStore::Deserialize(lines);
    EXPECT_EQ(restored.size(), static_cast<size_t>(2));
    EXPECT_TRUE(restored.IsForcedHttps(L"x.a.example"));
    EXPECT_TRUE(restored.IsForcedHttps(L"b.example"));
    EXPECT_TRUE(restored.IsForcedHttps(L"x.b.example") == false);
}

TEST(UrlPolicy, HstsIgnoresLoopbackHosts) {
    HstsStore store;
    EXPECT_TRUE(store.Add(L"localhost", true) == false);
    EXPECT_TRUE(store.Add(L"127.0.0.1", true) == false);
    EXPECT_TRUE(store.empty());
}

TEST(UrlPolicy, HstsCanBeRemoved) {
    HstsStore store;
    store.Add(L"secure.example", true);
    EXPECT_TRUE(store.Remove(L"secure.example"));
    EXPECT_TRUE(store.IsForcedHttps(L"secure.example") == false);
    EXPECT_TRUE(store.Remove(L"secure.example") == false);
}

// ---------------------------------------------------------------------------
// Requirement: never silently ignore certificate errors
// ---------------------------------------------------------------------------

TEST(UrlPolicy, CertificatePolicyIsAlwaysEnforce) {
    EXPECT_TRUE(ierb::urlpolicy::CertificatePolicyFor(L"https://example.com") ==
                ierb::urlpolicy::CertificatePolicy::Enforce);
    EXPECT_TRUE(ierb::urlpolicy::CertificatePolicyFor(L"https://expired.badssl.com") ==
                ierb::urlpolicy::CertificatePolicy::Enforce);
    EXPECT_TRUE(ierb::urlpolicy::CertificatePolicyFor(L"http://example.com") ==
                ierb::urlpolicy::CertificatePolicy::Enforce);
}

// ---------------------------------------------------------------------------
// Requirement: HTTPS for update checks and extension store connections
// ---------------------------------------------------------------------------

TEST(UrlPolicy, UpdateAndStoreEndpointsUseHttps) {
    EXPECT_TRUE(ierb::urlpolicy::kUpdateCheckUrl != nullptr);
    EXPECT_TRUE(ierb::urlpolicy::kExtensionStoreUrl != nullptr);
    EXPECT_TRUE(ierb::urlpolicy::kUpdateCheckUrl[0] == L'h');
    EXPECT_TRUE(ierb::urlpolicy::kUpdateCheckUrl[1] == L't');
    EXPECT_TRUE(ierb::urlpolicy::kUpdateCheckUrl[2] == L't');
    EXPECT_TRUE(ierb::urlpolicy::kUpdateCheckUrl[3] == L'p');
    EXPECT_TRUE(ierb::urlpolicy::kUpdateCheckUrl[4] == L's');
    EXPECT_TRUE(ierb::urlpolicy::kExtensionStoreUrl[0] == L'h');
    EXPECT_TRUE(ierb::urlpolicy::kExtensionStoreUrl[1] == L't');
    EXPECT_TRUE(ierb::urlpolicy::kExtensionStoreUrl[2] == L't');
    EXPECT_TRUE(ierb::urlpolicy::kExtensionStoreUrl[3] == L'p');
    EXPECT_TRUE(ierb::urlpolicy::kExtensionStoreUrl[4] == L's');
}

// ---------------------------------------------------------------------------
// Requirement: non-http schemes are preserved verbatim
// ---------------------------------------------------------------------------

TEST(UrlPolicy, NonHttpSchemesAreNotRewritten) {
    const wchar_t* inputs[] = {
        L"about:blank",
        L"file:///C:/Windows/System32",
        L"data:text/html,<h1>hi</h1>",
        L"javascript:void(0)",
        L"chrome://extensions",
        L"chrome-extension://abcdef/popup.html",
        L"view-source:https://example.com",
        L"mailto:someone@example.com",
        L"res://frame.png",
    };
    for (const wchar_t* input : inputs) {
        Decision d = Evaluate(input);
        EXPECT_EQ(d.url, std::wstring(input));
        EXPECT_TRUE(d.upgraded == false);
    }
}

TEST(UrlPolicy, EmptyInputBecomesAboutBlank) {
    Decision d = Evaluate(L"");
    EXPECT_EQ(d.url, std::wstring(L"about:blank"));
}

TEST(UrlPolicy, WhitespaceIsTrimmed) {
    Decision d = Evaluate(L"   example.com   ");
    EXPECT_EQ(d.url, std::wstring(L"https://example.com"));
}

TEST(UrlPolicy, AlreadySecureUrlsAreUnchanged) {
    Decision d = Evaluate(L"https://example.com/x");
    EXPECT_EQ(d.url, std::wstring(L"https://example.com/x"));
    EXPECT_TRUE(d.upgraded == false);
    EXPECT_TRUE(d.insecure == false);
}
