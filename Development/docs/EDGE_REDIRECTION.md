# Why launching Internet Explorer opens Microsoft Edge

## Investigated mechanisms

On Windows 11, the installed `C:\Program Files\Internet Explorer\iexplore.exe` is a
small compatibility stub. Several Windows mechanisms can cause an IE launch to be
handled by Edge:

1. **IE-to-Edge redirection BHO / `ie_to_edge_bho.dll`** — a browser helper object
   registered under Internet Explorer that intercepts navigation and launches Edge.
2. **Protocol/App Path associations** — `http`/`https` shell associations and the
   Windows "Default apps" web browser setting can route URLs to Edge.
3. **IE Mode / Enterprise Mode Site List policies** — policy keys under
   `HKLM\SOFTWARE\Policies\Microsoft\Edge` and Internet Explorer policy keys can
   force sites into Edge IE Mode.
4. **Feature retirement flags** — Windows feature management can disable classic IE
   and replace its launch path; these are OS-managed and change across updates.

On this test machine, inspection found Edge/EdgeUpdate installed and registry values
such as `HKLM\SOFTWARE\Microsoft\Internet Explorer\Main\MSEdgePath`. No machine policy
forcing IE Mode was found during the inspection. Exact redirection behavior is
version/feature-flag dependent and may change after Windows updates.

## Safe testing solution

`scripts/Test-IELaunch.ps1` is read-only: it reports the launch targets, signatures,
associations, and relevant policy keys without changing anything.

`scripts/Edge-Redirect-Launch.ps1` tests **launching the untouched original IE11
binary from `Original/` directly**. Because it bypasses the Windows stub, it may open
classic IE locally; if Windows retirement flags block it, the script reports that.
It does not delete Edge, disable Defender/security, replace protected components,
or write registry values.

`iered://` protocol registration is deliberately not enabled by default. Any
association change must be performed by the user through Windows settings and must be
reversible; see `RECOVERY.md`.

## Limitations caused by IE11 retirement

- Classic IE11 is retired. Microsoft does not provide a supported way to make it the
  primary modern browser again.
- Modern web APIs (ES2020+, HTTP/2/3, current TLS/cipher behavior) are absent from
  MSHTML and cannot be added by simple DLL replacement.
- Edge/Chromium owns the supported web platform on Windows 11; IE Mode is a
  compatibility feature, not a general-purpose replacement browser.
- This project does not bypass these restrictions; it uses Chromium via WebView2
  under an IE-style shell.
