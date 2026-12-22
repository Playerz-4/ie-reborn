Option Explicit

' IE Reborn - standalone application launcher.
' Starts the IE11-style frame with the sandboxed Chromium (CEF) engine.
' Never invokes iexplore.exe, Edge, or any system/policy changes.

Dim url
url = "https://example.com"
If WScript.Arguments.Count > 0 Then url = WScript.Arguments(0)

Dim fso, shell
Set fso = CreateObject("Scripting.FileSystemObject")
Set shell = CreateObject("WScript.Shell")

Dim rootDir
rootDir = fso.GetParentFolderName(WScript.ScriptFullName)
If Not fso.FolderExists(fso.BuildPath(rootDir, "Development")) Then
    ' Allow running from Development\scripts
    rootDir = fso.GetParentFolderName(fso.GetParentFolderName(WScript.ScriptFullName))
End If

Dim devDir, stageRoot, setupPs1, exe
devDir = fso.BuildPath(rootDir, "Development")
stageRoot = fso.BuildPath(devDir, "build\stage")
setupPs1 = fso.BuildPath(devDir, "scripts\Setup-IEReborn.ps1")

Dim archs, i, candidate
archs = Array("x64", "x86")
Set exe = Nothing
For i = 0 To UBound(archs)
    candidate = fso.BuildPath(fso.BuildPath(stageRoot, archs(i)), "IERebornBrowser.exe")
    If fso.FileExists(candidate) Then
        Set exe = fso.GetFile(candidate)
        If archs(i) = "x64" Then Exit For
    End If
Next

' First run: download the latest GitHub Actions build automatically.
If exe Is Nothing Then
    If fso.FileExists(setupPs1) Then
        shell.Run "powershell.exe -NoProfile -ExecutionPolicy Bypass -File """ & setupPs1 & """ -NoLaunch -Url """ & url & """", 1, True
        For i = 0 To UBound(archs)
            candidate = fso.BuildPath(fso.BuildPath(stageRoot, archs(i)), "IERebornBrowser.exe")
            If fso.FileExists(candidate) Then
                Set exe = fso.GetFile(candidate)
                If archs(i) = "x64" Then Exit For
            End If
        Next
    End If
End If

If exe Is Nothing Then
    MsgBox "IE Reborn executable not found." & vbCrLf & _
           "Could not download the build automatically. Check your internet connection or run Setup-IEReborn.ps1.", _
           vbCritical, "IE Reborn"
    WScript.Quit 1
End If

' Launch the standalone IE Reborn app directly (no Edge, no iexplore.exe).
shell.Run """" & exe.Path & """ """ & url & """", 1, False
