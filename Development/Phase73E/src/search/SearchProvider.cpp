#include "search/SearchProvider.h"
#include "search/SearchUrl.h"
#include <algorithm>
#include <cctype>

namespace phase73e {
namespace {
std::string ToLowerAscii(std::string s){ for(char& c:s) c=(char)std::tolower((unsigned char)c); return s; }
bool HasControl(const std::string& s){ for(unsigned char c:s){ if(c<0x20) return true; } return false; }
}

std::string SuggestionsFormatName(SuggestionsFormat f) {
  switch (f) {
    case SuggestionsFormat::kNone: return "none";
    case SuggestionsFormat::kOpenSearchJson: return "opensearch-json";
    case SuggestionsFormat::kBingAutosuggestJson: return "bing-autosuggest-json";
  }
  return "none";
}
SuggestionsFormat ParseSuggestionsFormat(const std::string& s) {
  const std::string l = ToLowerAscii(s);
  if (l == "opensearch-json" || l == "json" || l == "opensearch") return SuggestionsFormat::kOpenSearchJson;
  if (l == "bing-autosuggest-json" || l == "bing") return SuggestionsFormat::kBingAutosuggestJson;
  return SuggestionsFormat::kNone;
}

SearchProviderValidationResult ValidateSearchProvider(const SearchProvider& p) {
  SearchProviderValidationResult r;
  if (p.name.empty() || HasControl(p.name)) { r.message = "provider name missing/invalid"; return r; }
  if (p.search_url_template.find("{searchTerms}") == std::string::npos) { r.message = "search_url_template missing {searchTerms}"; return r; }
  // Validate template shape by substituting a sample term.
  bool ok=false; std::string err;
  BuildSearchUrl(p.search_url_template, "test", &ok, &err);
  if (!ok) { r.message = "search_url_template invalid: " + err; return r; }
  if (!p.suggestions_url_template.empty()) {
    if (p.suggestions_url_template.find("{searchTerms}") == std::string::npos) { r.message = "suggestions_url_template missing {searchTerms}"; return r; }
    BuildSearchUrl(p.suggestions_url_template, "test", &ok, &err);
    if (!ok) { r.message = "suggestions_url_template invalid: " + err; return r; }
    if (p.suggestions_format == SuggestionsFormat::kNone) { r.message = "suggestions_format required when suggestions_url_template set"; return r; }
  } else {
    // No suggestions URL is allowed.
  }
  if (!p.icon_url.empty() && !IsSupportedSearchUrl(p.icon_url)) { r.message = "icon_url invalid"; return r; }
  r.ok = true; r.message = "ok"; return r;
}

} // namespace phase73e
