# Security policy for Phase 7.3 (source-level)

Per-user only. No HKLM. No admin. No Protected Mode bypass. No sandbox disable.

HKCU_CLASSES = r"HKCU\Software\Classes"
HKCU_BHO = r"HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects"
INSTALL_ROOT = r"%LOCALAPPDATA%\IE-Reborn"
PROFILES_ROOT = r"%LOCALAPPDATA%\IE-Reborn\Profiles"
PIPE_PREFIX = r"\\.\pipe\reborn"

FORBIDDEN = [
    "HKLM",
    "HKEY_LOCAL_MACHINE",
    "--no-sandbox",
    "DisableSandbox",
    "admin elevation",
]

def is_forbidden_commandline(arg_text: str) -> bool:
    lower = (arg_text or "").lower()
    return "--no-sandbox" in lower or "disable-sandbox" in lower
