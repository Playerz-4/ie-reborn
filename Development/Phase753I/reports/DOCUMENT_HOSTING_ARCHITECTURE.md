# Document Hosting Architecture
- Intended: DocObject provides IE document/in-place hosting surface; hosted content coordinated to existing sandboxed CEF 156 host via authenticated IPC/navigation bridge.
- Current code: real in-place window lifecycle exists; CEF content rendering hookup not completed/proven.
- No --no-sandbox; CEF sandbox remains enabled in existing Phase75C host.
