#include "search/SearchProviderManager.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <windows.h>
#include <shlobj.h>

namespace phase73e {
namespace {
std::string Trim(const std::string& s) {
  size_t a = s.find_first_not_of(" \t\r\n");
  size_t b = s.find_last_not_of(" \t\r\n");
  if (a == std::string::npos) return "";
  return s.substr(a, b-a+1);
}
std::wstring ToWide(const std::string& s) {
  if (s.empty()) return L"";
  int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
  std::wstring out(len, L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), out.data(), len);
  return out;
}
std::string ToUtf8(const std::wstring& w) {
  if (w.empty()) return "";
  int len = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
  std::string out(len, '\0');
  WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), out.data(), len, nullptr, nullptr);
  return out;
}
std::string Escape(const std::string& s) {
  std::string o; o.reserve(s.size());
  for (char c : s) {
    if (c == '\\') o += "\\\\";
    else if (c == '\n') o += "\\n";
    else if (c == '=') o += "\\=";
    else o += c;
  }
  return o;
}
std::string Unescape(const std::string& s) {
  std::string o; o.reserve(s.size());
  for (size_t i=0;i<s.size();++i) {
    if (s[i]=='\\' && i+1<s.size()) {
      char n=s[i+1];
      if (n=='n') { o+='\n'; ++i; continue; }
      if (n=='\\') { o+='\\'; ++i; continue; }
      if (n=='=') { o+='='; ++i; continue; }
    }
    o+=s[i];
  }
  return o;
}
}

void SearchProviderManager::LoadDefaults() {
  providers_.clear();
  SearchProvider bing;
  bing.id = "bing"; bing.name = "Bing";
  bing.search_url_template = "https://www.bing.com/search?q={searchTerms}";
  // Suggestions endpoint is configurable; official Bing Autosuggest API requires key (not embedded).
  // We leave suggestions_url_template empty by default to avoid undocumented/unauthenticated endpoint claims.
  bing.suggestions_url_template = "";
  bing.suggestions_format = SuggestionsFormat::kNone;
  bing.is_default = true; bing.enabled = true;
  providers_.push_back(bing);

  SearchProvider google;
  google.id = "google"; google.name = "Google";
  google.search_url_template = "https://www.google.com/search?q={searchTerms}";
  google.suggestions_url_template = ""; google.suggestions_format = SuggestionsFormat::kNone;
  providers_.push_back(google);

  SearchProvider ddg;
  ddg.id = "duckduckgo"; ddg.name = "DuckDuckGo";
  ddg.search_url_template = "https://duckduckgo.com/?q={searchTerms}";
  ddg.suggestions_url_template = ""; ddg.suggestions_format = SuggestionsFormat::kNone;
  providers_.push_back(ddg);
}

bool SearchProviderManager::AddProvider(const SearchProvider& p, std::string* error) {
  auto v = ValidateSearchProvider(p);
  if (!v.ok) { if (error) *error = v.message; return false; }
  if (p.id.empty()) { if (error) *error = "provider id missing"; return false; }
  for (const auto& e : providers_) { if (e.id == p.id) { if (error) *error = "duplicate provider id"; return false; } }
  bool wasDefault = p.is_default;
  providers_.push_back(p);
  if (wasDefault) {
    for (auto& e : providers_) e.is_default = (e.id == p.id);
  } else if (!DefaultProvider()) {
    providers_.back().is_default = true;
  }
  return true;
}

bool SearchProviderManager::EditProvider(const std::string& id, const SearchProvider& updated, std::string* error) {
  auto v = ValidateSearchProvider(updated);
  if (!v.ok) { if (error) *error = v.message; return false; }
  for (auto& e : providers_) {
    if (e.id == id) {
      const bool makeDefault = updated.is_default;
      e = updated;
      e.id = id; // preserve id
      if (makeDefault) for (auto& x : providers_) x.is_default = (x.id == id);
      if (!DefaultProvider() && !providers_.empty()) providers_.front().is_default = true;
      return true;
    }
  }
  if (error) *error = "provider not found";
  return false;
}

bool SearchProviderManager::RemoveProvider(const std::string& id, std::string* error) {
  auto it = std::find_if(providers_.begin(), providers_.end(), [&](const SearchProvider& p){ return p.id == id; });
  if (it == providers_.end()) { if (error) *error = "provider not found"; return false; }
  bool wasDefault = it->is_default;
  providers_.erase(it);
  if (wasDefault && !providers_.empty()) providers_.front().is_default = true;
  return true;
}

bool SearchProviderManager::SetDefaultProvider(const std::string& id, std::string* error) {
  bool found = false;
  for (auto& p : providers_) { if (p.id == id) found = true; }
  if (!found) { if (error) *error = "provider not found"; return false; }
  for (auto& p : providers_) p.is_default = (p.id == id);
  return true;
}

const SearchProvider* SearchProviderManager::GetProvider(const std::string& id) const {
  for (const auto& p : providers_) if (p.id == id) return &p;
  return nullptr;
}
const SearchProvider* SearchProviderManager::DefaultProvider() const {
  for (const auto& p : providers_) if (p.is_default) return &p;
  return providers_.empty() ? nullptr : &providers_.front();
}

std::wstring SearchProviderManager::DefaultConfigPath() {
  wchar_t buf[MAX_PATH] = {};
  if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, buf))) {
    std::filesystem::path p = std::filesystem::path(buf) / L"IE-Reborn" / L"SearchProviders.cfg";
    return p.wstring();
  }
  return L"IE-Reborn-SearchProviders.cfg";
}

bool SearchProviderManager::SaveToFile(const std::wstring& path, std::string* error) const {
  std::error_code ec;
  std::filesystem::create_directories(std::filesystem::path(path).parent_path(), ec);
  std::ofstream f(std::filesystem::path(path), std::ios::binary);
  if (!f) { if (error) *error = "cannot open config for write"; return false; }
  for (const auto& p : providers_) {
    f << "[provider]\n";
    f << "id=" << Escape(p.id) << "\n";
    f << "name=" << Escape(p.name) << "\n";
    f << "search_url_template=" << Escape(p.search_url_template) << "\n";
    f << "suggestions_url_template=" << Escape(p.suggestions_url_template) << "\n";
    f << "suggestions_format=" << SuggestionsFormatName(p.suggestions_format) << "\n";
    f << "icon_url=" << Escape(p.icon_url) << "\n";
    f << "enabled=" << (p.enabled ? "1" : "0") << "\n";
    f << "is_default=" << (p.is_default ? "1" : "0") << "\n";
    f << "\n";
  }
  return true;
}

bool SearchProviderManager::LoadFromFile(const std::wstring& path, std::string* error) {
  std::ifstream f(std::filesystem::path(path), std::ios::binary);
  if (!f) { if (error) *error = "cannot open config for read"; return false; }
  std::vector<SearchProvider> loaded;
  SearchProvider cur;
  bool in = false;
  std::string line;
  auto flush = [&]() {
    if (in) {
      auto v = ValidateSearchProvider(cur);
      if (v.ok && !cur.id.empty()) loaded.push_back(cur);
    }
    cur = SearchProvider{}; in = false;
  };
  while (std::getline(f, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    std::string t = Trim(line);
    if (t == "[provider]") { flush(); in = true; continue; }
    if (t.empty()) continue;
    auto eq = t.find('=');
    if (eq == std::string::npos) continue;
    std::string k = Trim(t.substr(0, eq));
    std::string v = Unescape(t.substr(eq + 1));
    if (k == "id") cur.id = v;
    else if (k == "name") cur.name = v;
    else if (k == "search_url_template") cur.search_url_template = v;
    else if (k == "suggestions_url_template") cur.suggestions_url_template = v;
    else if (k == "suggestions_format") cur.suggestions_format = ParseSuggestionsFormat(v);
    else if (k == "icon_url") cur.icon_url = v;
    else if (k == "enabled") cur.enabled = (v == "1" || v == "true");
    else if (k == "is_default") cur.is_default = (v == "1" || v == "true");
  }
  flush();
  if (loaded.empty()) { if (error) *error = "no valid providers loaded"; return false; }
  if (!std::any_of(loaded.begin(), loaded.end(), [](const SearchProvider& p){ return p.is_default; })) loaded.front().is_default = true;
  providers_ = std::move(loaded);
  return true;
}

} // namespace phase73e
