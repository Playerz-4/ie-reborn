#pragma once
#include <windows.h>
#include <string>

namespace ierb::dialogs {

using DownloadController = bool (*)(unsigned int id, const wchar_t* action);

void SetDownloadController(DownloadController controller);
void ShowDownloadsDialog(HWND owner);
void ShowAddonsDialog(HWND owner);
void ShowProfileDialog(HWND owner);
void ShowThemesDialog(HWND owner);

} // namespace ierb::dialogs
