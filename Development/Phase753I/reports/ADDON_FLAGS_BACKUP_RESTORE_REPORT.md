# Add-on Flags Backup Restore Report
- Backup captures per-CLSID: path, exists, FlagsExists, FlagsType, FlagsValue, timestamp (JSON when `-FlagsBackupPath` used).
- Uninstall/Rollback restores original Flags value when backup indicates it existed; does not invent Flags where none existed.
- Actual restoration run: NOT EXECUTED (no registry writes performed).
