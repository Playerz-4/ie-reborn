#ifndef IERB_COMPANION_LOG_H_
#define IERB_COMPANION_LOG_H_

#include <string>

namespace companion {

// Thread-safe append-only UTF-8 diagnostic log. Every line is flushed.
bool InitLog(const std::wstring& path);
void LogLine(const std::string& line);
void LogLineW(const std::wstring& line);
void CloseLog();
std::wstring LogPath();

}  // namespace companion

#endif  // IERB_COMPANION_LOG_H_
