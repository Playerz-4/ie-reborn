#pragma once
#include <string>
#include <vector>
#include "ierb_common.h"

namespace ierb::config {

std::wstring Root();
std::wstring ExtensionsFile();
std::wstring ThemesFile();
std::wstring ProfileFile();
std::wstring DownloadsFile();
std::wstring DownloadsDir();

void EnsureDirectories();

std::vector<std::wstring> ReadLines(const std::wstring& file);
bool WriteLines(const std::wstring& file, const std::vector<std::wstring>& lines);
bool AppendLine(const std::wstring& file, const std::wstring& line);

std::wstring ReadValue(const std::wstring& key, const std::wstring& fallback = L"");
bool WriteValue(const std::wstring& key, const std::wstring& value);

std::vector<std::wstring> ExtensionPaths();
bool SetExtensionPaths(const std::vector<std::wstring>& paths);
bool AddExtensionPath(const std::wstring& path);
bool RemoveExtensionPath(const std::wstring& path);

std::wstring EscapeJson(const std::wstring& value);
bool AppendDownloadRecord(const std::wstring& json);
std::vector<std::wstring> DownloadRecords(size_t limit = 200);
void ClearDownloadRecords();

} // namespace ierb::config
