# The HTTPS-first navigation policy

The policy lives in `Development/Chromium/ierb_urlpolicy.h` and
`Development/Chromium/ierb_urlpolicy.cpp`. It is deliberately free of Windows
and Chromium headers, so the code that ships in the browser is exactly the
code the unit tests in `Tests/unit/test_urlpolicy.cpp` exercise.

## Rules

| Input | Result | Why |
|---|---|---|
| `example.com` | `https://example.com` | A bare host defaults to HTTPS. |
| `example.com/path?q=1` | `https://example.com/path?q=1` | Same, path and query preserved. |
| `example.com:8443/admin` | `https://example.com:8443/admin` | A host with a port is not a scheme. |
| `http://example.com/page` | `https://example.com/page` | Eligible HTTP navigation is upgraded. |
| `http://example.com/a?q=1#f` | `https://example.com/a?q=1#f` | The upgrade keeps the rest of the URL byte for byte. |
| `http://localhost:3000` | unchanged, **not secure** | Local development servers keep working. |
| `http://127.0.0.1:8080/x` | unchanged, **not secure** | Loopback is never upgraded. |
| `http://[::1]:3000/` | unchanged, **not secure** | IPv6 loopback is never upgraded. |
| `http://192.168.1.10/admin` | unchanged, **not secure** | Private range appliances usually speak plain HTTP. |
| `http://printer.local/` | unchanged, **not secure** | mDNS names are local. |
| `https://example.com` | unchanged | Already secure. |
| `about:blank`, `file:///…`, `data:…`, `javascript:…`, `chrome://…`, `res://…` | unchanged | The engine handles those schemes. |
| *(empty)* | `about:blank` | Nothing to navigate to. |

Two rules pull in opposite directions and both are deliberate:

* **"Default to HTTPS"** — a host the user types without a scheme is loaded
  over HTTPS.
* **"Do not blindly replace every HTTP URL with HTTPS"** — a host that is
  loopback, link-local or in a private range keeps `http://`, because those
  addresses are overwhelmingly local development servers, routers, printers
  and NAS devices that do not serve TLS, and rewriting them would break
  them.

## Hosts that are never upgraded

`IsNonUpgradableHost()` is true for:

* `localhost` and any `*.localhost`
* `127.0.0.0/8`, `::1`, `0.0.0.0`
* `169.254.0.0/16` (link-local)
* `fc00::/7` (IPv6 unique local), `fe80::/10` (IPv6 link-local)
* `*.local` (mDNS)
* `host.docker.internal`, `gateway.docker.internal`
* RFC1918 (`10/8`, `172.16/12`, `192.168/16`) and CGNAT (`100.64/10`)

A host can additionally be excluded by the user through
`Options::upgrade_excluded_hosts`.

## HSTS

`HstsStore` is a persisted list of HTTP Strict Transport Security policies.

* A host in the store is always loaded over HTTPS, even when the automatic
  upgrade is switched off.
* `include_sub_domains` covers every sub-domain.
* Loopback hosts can not be added: HSTS does not apply to them.
* The store is persisted in `%LOCALAPPDATA%\IE-Reborn\hsts.txt`, one
  `host` or `host|1` record per line, and is reloaded before every
  navigation.

Chromium's own network stack enforces HSTS for responses that carry a
`Strict-Transport-Security` header. That is the engine's built-in behaviour
and it is independent of the store above, which additionally covers
addresses the user types into the address bar.

## Certificates

`CertificatePolicy` has exactly one value, `Enforce`. There is deliberately
no "ignore" value, so no caller can silently downgrade the security of a
connection. The host does not override
`CefRequestHandler::OnCertificateError`, so Chromium's default behaviour
applies: the error is surfaced to the user and the navigation fails.

## Telling the user the truth

When a page was loaded over a connection that is not encrypted, the status
bar shows `Not secure` next to the engine information. The browser never
claims a plain HTTP connection is encrypted.

## Where the policy is applied

| Location | What it does |
|---|---|
| `Development/Browser/ierb_frame.cpp` — `NormalizeUrl()` | Resolves what the user typed in the address bar. |
| `Development/Browser/ierb_frame.cpp` — `NavigateActive()` | Records whether the resulting page is encrypted and shows it in the status bar. |
| `Development/Browser/ierb_host.cpp` — `IERebornClient::Navigate()` | Applies the policy to navigation that arrives over IPC. |
| `Development/Browser/ierb_host.cpp` — `OnBeforeBrowse()` | Upgrades the request **before it leaves the browser**, so a plain HTTP request never reaches the network. |

## Endpoints that always use HTTPS

`kUpdateCheckUrl` and `kExtensionStoreUrl` are HTTPS constants. The
DevTools frontend is served by the engine from a `devtools://` URL.

## Tests

`Tests/unit/test_urlpolicy.cpp` contains 27 test cases covering scheme
detection, host extraction, host classification, the default to HTTPS, the
HTTP upgrade, the local-host exemptions, HSTS (including
`include_sub_domains`, serialisation round trip and removal), the
certificate policy and the untouched non-HTTP schemes.
