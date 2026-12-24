# IE Add-on Policy Inspection
- Read-only inspection required; no policy modification.
- Relevant locations: `HKLM/HKCU\Software\Policies\Microsoft\Internet Explorer\Main` (Enable Browser Extensions), `HKCU/HKLM\Software\Microsoft\Windows\CurrentVersion\Policies\Ext` (RestrictToList, ListBox_Support_CLSID, per-CLSID allow/deny: 0 deny,1 allow,2 allow+user manage).
- This phase did not modify policies. Runtime inspection on target runner: NOT EXECUTED (can be added to authorized disposable-runner test).
- Reference: https://learn.microsoft.com/en-us/windows/client-management/mdm/policy-csp-internetexplorer
