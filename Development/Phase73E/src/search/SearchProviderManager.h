#pragma once
#include <string>
#include <vector>
#include "search/SearchProvider.h"

namespace phase73e {

class SearchProviderManager {
 public:
  SearchProviderManager() = default;

  void LoadDefaults();
  bool AddProvider(const SearchProvider& p, std::string* error);
  bool EditProvider(const std::string& id, const SearchProvider& updated, std::string* error);
  bool RemoveProvider(const std::string& id, std::string* error);
  bool SetDefaultProvider(const std::string& id, std::string* error);
  const SearchProvider* GetProvider(const std::string& id) const;
  const SearchProvider* DefaultProvider() const;
  const std::vector<SearchProvider>& providers() const { return providers_; }

  bool SaveToFile(const std::wstring& path, std::string* error) const;
  bool LoadFromFile(const std::wstring& path, std::string* error);

  static std::wstring DefaultConfigPath();

 private:
  std::vector<SearchProvider> providers_;
};

} // namespace phase73e
