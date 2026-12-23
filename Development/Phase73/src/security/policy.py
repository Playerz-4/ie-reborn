"""Security/registration policy constants for Phase 7.3 prototype.

Per-user only. No HKLM. No admin. No Protected Mode bypass. No sandbox disable.
"""

HKCU_CLASSES = r"HKCU\Software\Classes"
HKCU_BHO = r"HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects"
INSTALL_ROOT = r"%LOCALAPPDATA%\IE-Reborn"
PROFILES_ROOT = r"%LOCALAPPDATA%\IE-Reborn\Profiles"

FORBIDDEN = [
    "HKLM",
    "HKEY_LOCAL_MACHINE",
    "--no-sandbox",
    "admin elevation",
]
