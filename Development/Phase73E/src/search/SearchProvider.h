#pragma once
#include <string>
#include <vector>

namespace phase73e {

enum class SuggestionsFormat {
  kNone,
  kOpenSearchJson,
  kBingAutosuggestJson,
};

struct SearchProvider {
  std::string id;
  std::string name;
  std::string search_url_template; // must contain {searchTerms}
  std::string suggestions_url_template; // optional, may contain {searchTerms}
  SuggestionsFormat suggestions_format = SuggestionsFormat::kNone;
  std::string icon_url; // optional metadata
  bool enabled = true;
  bool is_default = false;
};

struct SearchProviderValidationResult {
  bool ok = false;
  std::string message;
};

SearchProviderValidationResult ValidateSearchProvider(const SearchProvider& p);
std::string SuggestionsFormatName(SuggestionsFormat f);
SuggestionsFormat ParseSuggestionsFormat(const std::string& s);

} // namespace phase73e
