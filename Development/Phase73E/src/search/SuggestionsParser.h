#pragma once
#include <string>
#include <vector>

namespace phase73e {

struct SuggestionResult {
  bool ok = false;
  std::string query;
  std::vector<std::string> suggestions;
  std::string error;
};

SuggestionResult ParseOpenSearchJsonSuggestions(const std::string& json, const std::string& expected_query);
SuggestionResult ParseBingAutosuggestJson(const std::string& json);

} // namespace phase73e
