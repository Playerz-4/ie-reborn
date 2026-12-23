#pragma once
#include <string>
#include "navigation/BrowserNavigationController.h"
#include "search/SearchProvider.h"

namespace phase73e {

struct SearchSubmitResult {
  bool ok = false;
  std::string message;
  std::string resolved_url;
};

class SearchController {
 public:
  explicit SearchController(BrowserNavigationController* navigation);

  SearchSubmitResult SubmitSearch(int browser_instance_id, const SearchProvider& provider, const std::string& query);
  // Validates and builds URL without navigating.
  static SearchSubmitResult BuildOnly(const SearchProvider& provider, const std::string& query);

 private:
  BrowserNavigationController* navigation_ = nullptr; // not owned
};

} // namespace phase73e
