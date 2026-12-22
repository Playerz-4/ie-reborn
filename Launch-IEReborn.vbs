Option Explicit

Dim url
url = "https://example.com"
If WScript.Arguments.Count > 0 Then url = WScript.Arguments(0)

Dim fso, shell, baseDir, devDir
Set fso = CreateObject("Scripting.FileSystemObject")
Set shell = CreateObject("WScript.Shell")
baseDir = fso.GetParentFolderName(WScript.ScriptFullName)
devDir = fso.BuildPath(baseDir, "Development")
If Not fso.FolderExists(devDir) Then
    ' allow running from Development\scripts
    If fso.FileExists(fso.BuildPath(baseDir, "Setup-IEReborn.ps1")) Then
        devDir = fso.GetParentFolderName(baseDir)
        baseDir = fso.GetParentFolderName(devDir)
    End If
End If

' Auto-setup (download/register) if staged build is missing.
Dim stagedX64, stagedX86, setupPs1
stagedX64 = fso.BuildPath(devDir, "build\stage\x64\IERebornBHO.dll")
stagedX86 = fso.BuildPath(devDir, "build\stage\x86\IERebornBHO.dll")
setupPs1 = fso.BuildPath(devDir, "scripts\Setup-IEReborn.ps1")
If (Not fso.FileExists(stagedX64)) And (Not fso.FileExists(stagedX86)) Then
    If fso.FileExists(setupPs1) Then
        shell.Run "powershell.exe -NoProfile -ExecutionPolicy Bypass -File """ & setupPs1 & """ -NoLaunch -Url """ & url & """", 1, True
    End If
End If

' Ensure per-user registration/icons exist (safe, no admin).
Dim enablePs1
enablePs1 = fso.BuildPath(devDir, "scripts\Enable-IEReborn.ps1")
If fso.FileExists(enablePs1) Then
    shell.Run "powershell.exe -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File """ & enablePs1 & """", 0, True
End If

Dim iePath, iePathX86, pf, pf86
pf = shell.ExpandEnvironmentStrings("%ProgramFiles%")
pf86 = shell.ExpandEnvironmentStrings("%ProgramFiles(x86)%")
iePath = pf & "\Internet Explorer\iexplore.exe"
iePathX86 = pf86 & "\Internet Explorer\iexplore.exe"
If Not fso.FileExists(iePath) And fso.FileExists(iePathX86) Then iePath = iePathX86

Dim launched
launched = False

' Brute force 1: COM automation (opens real IE frame, avoids Edge redirect).
On Error Resume Next
Dim ie
Set ie = Nothing
Set ie = CreateObject("InternetExplorer.Application")
If Err.Number = 0 And Not ie Is Nothing Then
    ie.Visible = True
    ie.Navigate url
    launched = True
End If
Err.Clear

' Brute force 2: InternetExplorerMedium (medium integrity / Protected Mode).
If Not launched Then
    Set ie = Nothing
    Set ie = CreateObject("InternetExplorerMedium.Application")
    If Err.Number = 0 And Not ie Is Nothing Then
        ie.Visible = True
        ie.Navigate url
        launched = True
    End If
    Err.Clear
End If

' Brute force 3: Shell.Application COM navigation to force IE.
If Not launched Then
    Dim sa
    Set sa = CreateObject("Shell.Application")
    If Err.Number = 0 And Not sa Is Nothing Then
        sa.ShellExecute iePath, "about:blank", "", "open", 1
        WScript.Sleep 1200
        Set ie = Nothing
        Set ie = CreateObject("ShellWindows")
        If Err.Number = 0 And Not ie Is Nothing Then
            Dim w, found
            found = False
            For Each w In ie
                If InStr(LCase(w.FullName), "iexplore.exe") > 0 Then
                    w.Navigate2 url
                    w.Visible = True
                    found = True
                    Exit For
                End If
            Next
            If found Then launched = True
        End If
    End If
    Err.Clear
End If
On Error Goto 0

' Brute force 4: direct iexplore.exe launch (last resort; may be redirected by Windows/Edge on some systems).
If Not launched Then
    If fso.FileExists(iePath) Then
        shell.Run """" & iePath & """ " & url, 1, False
        launched = True
    ElseIf fso.FileExists(iePathX86) Then
        shell.Run """" & iePathX86 & """ " & url, 1, False
        launched = True
    Else
        MsgBox "Internet Explorer (iexplore.exe) was not found on this system." & vbCrLf & _
               "IE Reborn needs the real IE frame to host the Chromium overlay.", vbCritical, "IE Reborn"
        WScript.Quit 1
    End If
End If

MsgBox "IE Reborn launched." & vbCrLf & vbCrLf & _
       "If you see normal IE/Trident content, the Chromium overlay BHO did not attach." & vbCrLf & _
       "If Edge opened instead, Windows is forcing the IE-to-Edge redirect on this PC." & vbCrLf & vbCrLf & _
       "Log: %LOCALAPPDATA%\IE-Reborn\cef.log", vbInformation, "IE Reborn"
