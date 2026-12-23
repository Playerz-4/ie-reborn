#pragma once

#include <string>

namespace phase73e {

struct BookmarkEntry {
  std::string title;
  std::string url;
};

enum class BookmarkOpenStatus {
  kOpened,
  kInvalidUrl,
  kMissingUrl,
  kMalformedData,
  kBrowserNotFound,
  kBrowserClosed,
  kNavigationRejected,
  kShuttingDown,
};

const char* BookmarkOpenStatusName(BookmarkOpenStatus s);

struct BookmarkOpenResult {
  bool ok = false;
  BookmarkOpenStatus status = BookmarkOpenStatus::kNavigationRejected;
  std::string message;
};

}  // namespace phase73e
