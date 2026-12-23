#pragma once
#include <string>
#include "search/SearchProvider.h"

namespace phase73e {
struct OpenSearchImportResult {
  bool ok = false;
  SearchProvider provider;
  std::string error;
};
// Parses a minimal OpenSearch 1.1 description. Untrusted input: validates extracted URLs.
OpenSearchImportResult ParseOpenSearchDocument(const std::string& xml, const std::string& source_url = "");
}
