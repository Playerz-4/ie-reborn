#include "search/SearchController.h"
#include "search/SearchUrl.h"

namespace phase73e {

SearchController::SearchController(BrowserNavigationController* navigation) : navigation_(navigation) {}

SearchSubmitResult SearchController::BuildOnly(const SearchProvider& provider, const std::string& query) {
  SearchSubmitResult r;
  if (!provider.enabled) { r.message = "provider disabled"; return r; }
  bool ok=false; std::string err;
  std::string url = BuildSearchUrl(provider.search_url_template, query, &ok, &err);
  if (!ok) { r.message = err; return r; }
  r.ok = true; r.message = "ok"; r.resolved_url = url; return r;
}

SearchSubmitResult SearchController::SubmitSearch(int browser_instance_id, const SearchProvider& provider, const std::string& query) {
  SearchSubmitResult r = BuildOnly(provider, query);
  if (!r.ok) return r;
  if (!navigation_) { r.ok = false; r.message = "navigation controller missing"; return r; }
  auto nav = navigation_->Navigate(browser_instance_id, r.resolved_url);
  if (!nav.ok) { r.ok = false; r.message = nav.message; return r; }
  r.ok = true; r.message = "search navigation started";
  return r;
}

} // namespace phase73e
