#include "search/SearchUrl.h"
#include <cctype>
#include <iomanip>
#include <sstream>

namespace phase73e {
namespace {
bool StartsWith(const std::string& s, const std::string& p) { return s.size() >= p.size() && s.compare(0,p.size(),p)==0; }
std::string ToLowerAscii(std::string s){ for(char& c: s) c=(char)std::tolower((unsigned char)c); return s; }
}

std::string UrlEncodeComponent(const std::string& value) {
  std::ostringstream out;
  for (unsigned char c : value) {
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
        c == '-' || c == '_' || c == '.' || c == '~') {
      out << static_cast<char>(c);
    } else if (c == ' ') {
      out << "%20";
    } else {
      out << '%' << std::uppercase << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(c);
      out << std::nouppercase << std::dec;
    }
  }
  return out.str();
}

bool IsSupportedSearchUrl(const std::string& url) {
  if (url.empty()) return false;
  for (unsigned char c : url) { if (c <= 0x20 || c == 0x7f) return false; }
  const std::string lower = ToLowerAscii(url);
  if (!(StartsWith(lower, "https://") || StartsWith(lower, "http://") || StartsWith(lower, "file://"))) return false;
  const auto pos = lower.find("://");
  return pos != std::string::npos && lower.size() > pos + 3;
}

std::string BuildSearchUrl(const std::string& template_url, const std::string& query, bool* ok, std::string* error) {
  if (ok) *ok = false;
  if (error) *error = "";
  if (template_url.empty()) { if (error) *error = "search template missing"; return {}; }
  const std::string needle = "{searchTerms}";
  auto pos = template_url.find(needle);
  if (pos == std::string::npos) { if (error) *error = "search template missing {searchTerms}"; return {}; }
  if (query.empty()) { if (error) *error = "search query empty"; return {}; }
  std::string url = template_url;
  const std::string enc = UrlEncodeComponent(query);
  while ((pos = url.find(needle)) != std::string::npos) {
    url.replace(pos, needle.size(), enc);
  }
  if (!IsSupportedSearchUrl(url)) { if (error) *error = "resulting search URL invalid"; return {}; }
  if (ok) *ok = true;
  return url;
}
}
