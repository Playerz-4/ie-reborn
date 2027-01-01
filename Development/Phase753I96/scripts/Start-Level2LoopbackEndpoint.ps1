# Phase 7.5.3I.9.6 Level 2 - controlled loopback-only HTTP test endpoint.
# Preflight preparation only: this script does NOT launch Internet Explorer or
# send any navigation. It is intended to be started only after the separate
# explicit authorization for the scoped Level 2 runtime experiment.
#
# Invariants:
#   - Binds 127.0.0.1 only (loopback); refuses non-loopback prefixes.
#   - Serves one deterministic HTML response for the unique test path.
#   - Records HTTP method, exact requested URL, status code and timestamp.
#   - No external network access, credentials, personal data, or registry writes.

[CmdletBinding()]
param(
  [Parameter(Mandatory = $true)]
  [ValidatePattern('^[A-Za-z0-9._-]+$')]
  [string]$TestId,

  [ValidateRange(1024, 65535)]
  [int]$Port = 31337,

  [string]$EvidenceFile = (Join-Path $PSScriptRoot '..\artifacts\level2-loopback-served.log'),

  # Safety cap only. The harness controls normal shutdown; this must NOT stop
  # the listener after the first successful target navigation because CEF may
  # issue incidental follow-up requests (for example favicon) on the same origin.
  [ValidateRange(1, 1000)]
  [int]$MaxRequests = 100
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$prefix = "http://127.0.0.1:$Port/phase753-level2/"
$expectedPath = "/phase753-level2/$TestId"

$evidenceDir = Split-Path -Parent $EvidenceFile
if ($evidenceDir) { New-Item -ItemType Directory -Force -Path $evidenceDir | Out-Null }

$listener = [System.Net.HttpListener]::new()
$listener.Prefixes.Add($prefix)
$listener.Start()
Write-Host "LEVEL2_LOOPBACK_READY prefix=$prefix expected_path=$expectedPath max_requests=$MaxRequests evidence=$EvidenceFile"

$served = 0
$handled = 0
try {
  while ($listener.IsListening -and $handled -lt $MaxRequests) {
    $ctx = $listener.GetContext()
    $req = $ctx.Request
    $method = [string]$req.HttpMethod
    $url = $req.Url.ToString()
    $path = $req.Url.AbsolutePath
    $remote = if ($req.RemoteEndPoint) { $req.RemoteEndPoint.ToString() } else { '(unknown)' }
    $now = (Get-Date).ToUniversalTime().ToString('yyyy-MM-ddTHH:mm:ss.fffZ')
    $isExpected = [string]::Equals($path, $expectedPath, [StringComparison]::Ordinal)
    $isEvent = [string]::Equals($path, "/phase753-level2/$TestId/event", [StringComparison]::Ordinal)

    if ($isExpected) {
      $body = '<!doctype html><html><head><meta charset="utf-8"><title>IE Reborn Level 3 Visual Test</title><style>body{font-family:Segoe UI,Arial,sans-serif;margin:24px;background:#f3f7fb;color:#111} .card{background:#fff;border:2px solid #2b6cb0;border-radius:10px;padding:20px;max-width:900px} h1{margin-top:0;color:#1a4f8a} #marker{font-size:22px;font-weight:700;color:#0a6b2f} button,input{font-size:16px;padding:8px;margin:6px 0} #out{padding:8px;background:#eef;border:1px solid #99c;min-height:28px}</style></head><body><div class="card"><h1>IE Reborn Level 3 CEF Visual Test</h1><div id="marker">IE-REBORN-LEVEL3 VISUAL OK id=' + $TestId + '</div><div id="compat">IE-REBORN-LEVEL2 OK id=' + $TestId + '</div><p>This page is served by the controlled local loopback endpoint and must render inside the genuine IE window content area via CEF.</p><label>Type here: <input id="inp" value="" placeholder="keyboard test"></label><br><button id="btn">Click test</button><div id="out">not clicked</div><p id="ua"></p><script>(function(){var base="/phase753-level2/' + $TestId + '/event";function send(kv){try{var q=[];for(var k in kv){q.push(encodeURIComponent(k)+"="+encodeURIComponent(String(kv[k])));}var u=base+"?"+q.join("&");if(navigator.sendBeacon){navigator.sendBeacon(u);}else{fetch(u,{method:"GET",keepalive:true}).catch(function(){});}}catch(e){}}var inp=document.getElementById("inp");var btn=document.getElementById("btn");var out=document.getElementById("out");var marker=document.getElementById("marker");document.getElementById("ua").textContent="UA:"+navigator.userAgent;send({kind:"ready",ua:navigator.userAgent,title:document.title,marker:marker.textContent});inp.addEventListener("focus",function(){send({kind:"focus",target:"inp"});});inp.addEventListener("keydown",function(e){send({kind:"keydown",target:"inp",key:e.key});});inp.addEventListener("input",function(){send({kind:"input",target:"inp",len:inp.value.length,value:inp.value});});btn.addEventListener("click",function(){out.textContent="CLICKED:"+inp.value;marker.textContent="IE-REBORN-LEVEL3 CLICKED";send({kind:"click",target:"btn",value:inp.value,marker:marker.textContent,out:out.textContent});});window.addEventListener("focus",function(){send({kind:"window_focus"});});})();</script></div></body></html>'
      $bytes = [Text.Encoding]::UTF8.GetBytes($body)
      $ctx.Response.StatusCode = 200
      $ctx.Response.StatusDescription = 'OK'
      $ctx.Response.ContentType = 'text/html; charset=utf-8'
      $ctx.Response.ContentLength64 = $bytes.Length
      $ctx.Response.OutputStream.Write($bytes, 0, $bytes.Length)
      $ctx.Response.Close()
      $served++
      $line = "SERVED ts=$now method=$method url=$url status=200 test_id=$TestId request_count=$served handled_count=$($handled + 1) remote=$remote"
    } elseif ($isEvent) {
      $q = $req.Url.Query
      $bytes = [Text.Encoding]::UTF8.GetBytes('ok')
      $ctx.Response.StatusCode = 200
      $ctx.Response.StatusDescription = 'OK'
      $ctx.Response.ContentType = 'text/plain; charset=utf-8'
      $ctx.Response.ContentLength64 = $bytes.Length
      $ctx.Response.OutputStream.Write($bytes, 0, $bytes.Length)
      $ctx.Response.Close()
      $line = "EVENT ts=$now method=$method url=$url query=$q test_id=$TestId handled_count=$($handled + 1) remote=$remote"
    } else {
      $ctx.Response.StatusCode = 404
      $ctx.Response.StatusDescription = 'Not Found'
      $ctx.Response.Close()
      $line = "UNEXPECTED ts=$now method=$method url=$url status=404 test_id=$TestId handled_count=$($handled + 1) remote=$remote"
    }
    $handled++
    Add-Content -LiteralPath $EvidenceFile -Value $line -Encoding UTF8
    Write-Host $line
  }
} finally {
  try { $listener.Stop() } catch {}
  try { $listener.Close() } catch {}
  Write-Host "LEVEL2_LOOPBACK_STOPPED served=$served handled=$handled"
}
