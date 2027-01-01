param([Parameter(Mandatory=$true)][string]$RuntimeDir)
$ErrorActionPreference = 'Stop'
if (-not (Test-Path -LiteralPath $RuntimeDir)) { throw "RuntimeDir not found: $RuntimeDir" }
$resolved = (Resolve-Path -LiteralPath $RuntimeDir).Path
if (-not (Test-Path -LiteralPath $resolved -PathType Container)) {
  $resolved = Split-Path -Parent $resolved
}
if (-not $resolved -or -not (Test-Path -LiteralPath $resolved -PathType Container)) {
  throw "RuntimeDir is not a directory and parent could not be resolved: $RuntimeDir"
}

# Blocker B fix: CEF/Chromium AppContainer sandbox (sandbox_win.cc AccessCheck)
# requires the executable/runtime dir to be readable+executable by the sandboxed
# process token. For LPAC/AppContainer this is satisfied by granting
# ALL RESTRICTED APPLICATION PACKAGES (S-1-15-2-2, aka *S-1-15-2-2 in icacls SID form)
# RX on the dedicated runtime dir. Scope: per-user/staged CEF runtime directory only.
# No write/modify/full control. Required after artifact download/copy because NTFS ACLs
# are not preserved by GitHub Actions artifact zip/upload-download.
$sid = 'S-1-15-2-2'
$grantPrincipal = '*S-1-15-2-2'
$acl = "$grantPrincipal" + ':(OI)(CI)(RX)'
$icaclsExe = Join-Path $env:SystemRoot 'System32\icacls.exe'
if (-not (Test-Path -LiteralPath $icaclsExe)) { throw "icacls.exe not found: $icaclsExe" }

"LPAC_ACL_APPLY_BEGIN dir=$resolved sid=$sid grant_principal=$grantPrincipal perm=(OI)(CI)(RX)"
& $icaclsExe $resolved /grant $acl /T /C | Out-Host
$grantExit = $LASTEXITCODE
if ($grantExit -ne 0) { throw "icacls /grant failed with exit code $grantExit for $resolved" }

# Verify resulting security descriptor includes the intended LPAC RX ACE.
$aclText = (& $icaclsExe $resolved | Out-String)
$verifyExit = $LASTEXITCODE
if ($verifyExit -ne 0) { throw "icacls verification read failed with exit code $verifyExit for $resolved" }
$hasSid = ($aclText -match [regex]::Escape($sid)) -or
          ($aclText -match [regex]::Escape($grantPrincipal)) -or
          ($aclText -match '(?i)ALL RESTRICTED APPLICATION PACKAGES') -or
          ($aclText -match '(?i)ALL RESTRICTED APP PACKAGES')
$hasRx = ($aclText -match [regex]::Escape('(OI)(CI)(RX)')) -or
         ($aclText -match [regex]::Escape('(OI)(CI)(R,X)')) -or
         ($aclText -match '(?i)\(OI\)\(CI\)\(RX\)')
if (-not $hasSid -or -not $hasRx) {
  "LPAC_ACL_VERIFY_FAIL dir=$resolved sid_present=$hasSid rx_present=$hasRx"
  $aclText | Out-Host
  throw "LPAC ACL verification failed for $resolved"
}
# Guardrail: never grant write/modify/full control to the LPAC SID/principal.
$dangerous = @('(F)', '(M)', '(W)', '(WDAC)', '(GW)', '(OI)(CI)(F)', '(OI)(CI)(M)', '(OI)(CI)(W)')
$dangerHits = @()
foreach ($d in $dangerous) {
  $sidPattern = "(\*?" + [regex]::Escape($sid) + "|ALL RESTRICTED APPLICATION PACKAGES|ALL RESTRICTED APP PACKAGES):[^\r\n]*" + [regex]::Escape($d)
  if ($aclText -match ("(?i)" + $sidPattern)) { $dangerHits += $d }
}
if ($dangerHits.Count -gt 0) {
  "LPAC_ACL_DANGEROUS_PERMISSION sid=$sid hits=$($dangerHits -join ',')"
  $aclText | Out-Host
  throw "LPAC ACL verification found excessive permission for ${sid}: $($dangerHits -join ',')"
}
"LPAC_ACL_VERIFIED dir=$resolved sid=$sid perm=(OI)(CI)(RX) dangerous_perms=none"
"LPAC_ACL_APPLIED dir=$resolved sid=$sid perm=(OI)(CI)(RX)"
