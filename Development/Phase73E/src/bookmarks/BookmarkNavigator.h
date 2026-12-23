#pragma once

#include <string>

#include "bookmarks/BookmarkEntry.h"
#include "navigation/BrowserNavigationController.h"

namespace phase73e {

class BookmarkNavigator {
 public:
  explicit BookmarkNavigator(BrowserNavigationController* navigation);

  // Validates and opens a bookmark in the target browser instance.
  // Never throws; returns structured result.
  BookmarkOpenResult Open(int browser_instance_id, const BookmarkEntry& entry) const;

  // Lightweight validation helper (does not mutate entry).
  static bool IsValidBookmarkUrl(const std::string& url);
  static BookmarkOpenResult Validate(const BookmarkEntry& entry);

 private:
  BrowserNavigationController* navigation_ = nullptr; // not owned
};

}  // namespace phase73e
