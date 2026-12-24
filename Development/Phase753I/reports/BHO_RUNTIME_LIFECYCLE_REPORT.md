# BHO Runtime Lifecycle Report
- SetSite(non-null): logs, stores site/browser, connects DWebBrowserEvents2 sink.
- SetSite(null): logs, detaches (Unadvise+release).
- OnQuit: logs and detaches.
- Ref counting handled by ATL CComObject/CComObjectRootEx.
- Runtime evidence: NOT CAPTURED (no authorized genuine IE runtime experiment in 7.5.3I).
