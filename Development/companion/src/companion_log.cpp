#include "companion_log.h"

#include <mutex>
#include <fstream>
#include <windows.h>

namespace companion {

namespace {

std::mutex g_mutex;
std::ofstream g_stream;
std::wstring g_path;

std::string Narrow(const std::wstring& value) {
  if (value.empty()) return std::string();
  int size = WideCharToMultiByte(CP_UTF8, 0, value.c_str(), -1, nullptr, 0, nullptr, nullptr);
  if (size <= 0) return std::string();
  std::string result(static_cast<size_t>(size - 1), '\0');
  WideCharToMultiByte(CP_UTF8, 0, value.c_str(), -1, &result[0], size, nullptr, nullptr);
  return result;
}

}  // namespace

bool InitLog(const std::wstring& path) {
  std::lock_guard<std::mutex> lock(g_mutex);
  g_stream.close();
  g_path = path;
  g_stream.open(path, std::ios::out | std::ios::app | std::ios::binary);
  return g_stream.is_open();
}

void LogLine(const std::string& line) {
  std::lock_guard<std::mutex> lock(g_mutex);
  if (!g_stream.is_open()) return;
  g_stream << line << '\n';
  g_stream.flush();
}

void LogLineW(const std::wstring& line) {
  LogLine(Narrow(line));
}

void CloseLog() {
  std::lock_guard<std::mutex> lock(g_mutex);
  g_stream.flush();
  g_stream.close();
}

std::wstring LogPath() {
  std::lock_guard<std::mutex> lock(g_mutex);
  return g_path;
}

}  // namespace companion
