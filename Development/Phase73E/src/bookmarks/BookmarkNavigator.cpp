#include "bookmarks/BookmarkNavigator.h"

namespace phase73e {

const char* BookmarkOpenStatusName(BookmarkOpenStatus s) {
  switch (s) {
    case BookmarkOpenStatus::kOpened: return "OPENED";
    case BookmarkOpenStatus::kInvalidUrl: return "INVALID_URL";
    case BookmarkOpenStatus::kMissingUrl: return "MISSING_URL";
    case BookmarkOpenStatus::kMalformedData: return "MALFORMED_DATA";
    case BookmarkOpenStatus::kBrowserNotFound: return "BROWSER_NOT_FOUND";
    case BookmarkOpenStatus::kBrowserClosed: return "BROWSER_CLOSED";
    case BookmarkOpenStatus::kNavigationRejected: return "NAVIGATION_REJECTED";
    case BookmarkOpenStatus::kShuttingDown: return "SHUTTING_DOWN";
  }
  return "UNKNOWN";
}

BookmarkNavigator::BookmarkNavigator(BrowserNavigationController* navigation)
    : navigation_(navigation) {}

bool BookmarkNavigator::IsValidBookmarkUrl(const std::string& url) {
  // Delegate to navigation controller's URL rules (http/https/file, no control chars).
  return BrowserNavigationController::IsSupportedUrl(url);
}

BookmarkOpenResult BookmarkNavigator::Validate(const BookmarkEntry& entry) {
  BookmarkOpenResult r;
  // Missing URL
  if (entry.url.empty()) {
    r.ok = false; r.status = BookmarkOpenStatus::kMissingUrl; r.message = "bookmark URL missing"; return r;
  }
  // Malformed/unsafe URL (includes control chars, bad scheme, spaces)
  if (!IsValidBookmarkUrl(entry.url)) {
    // distinguish obvious malformed control-char cases
    for (unsigned char c : entry.url) {
      if (c <= 0x20 || c == 0x7f) {
        r.ok = false; r.status = BookmarkOpenStatus::kMalformedData; r.message = "bookmark URL malformed"; return r;
      }
    }
    r.ok = false; r.status = BookmarkOpenStatus::kInvalidUrl; r.message = "bookmark URL invalid/unsupported"; return r;
  }
  r.ok = true; r.status = BookmarkOpenStatus::kOpened; r.message = "valid";
  return r;
}

BookmarkOpenResult BookmarkNavigator::Open(int browser_instance_id, const BookmarkEntry& entry) const {
  BookmarkOpenResult out;
  auto v = Validate(entry);
  if (!v.ok) return v;
  if (!navigation_) {
    out.ok = false; out.status = BookmarkOpenStatus::kNavigationRejected; out.message = "navigation controller missing";
    return out;
  }
  NavigationResult nav = navigation_->Navigate(browser_instance_id, entry.url);
  if (nav.ok) {
    out.ok = true; out.status = BookmarkOpenStatus::kOpened; out.message = "bookmark navigation started";
    return out;
  }
  // Map navigation failures to bookmark status.
  const std::string& m = nav.message;
  if (m.find("unknown browser ID") != std::string::npos) {
    out.status = BookmarkOpenStatus::kBrowserNotFound;
  } else if (m.find("browser not active") != std::string::npos) {
    out.status = BookmarkOpenStatus::kBrowserClosed;
  } else if (m.find("shutting down") != std::string::npos) {
    out.status = BookmarkOpenStatus::kShuttingDown;
  } else {
    out.status = BookmarkOpenStatus::kNavigationRejected;
  }
  out.ok = false;
  out.message = nav.message;
  return out;
}

}  // namespace phase73e
