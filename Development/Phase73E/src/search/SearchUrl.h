#pragma once
#include <string>
namespace phase73e {
std::string UrlEncodeComponent(const std::string& value);
std::string BuildSearchUrl(const std::string& template_url, const std::string& query, bool* ok, std::string* error);
bool IsSupportedSearchUrl(const std::string& url);
}
