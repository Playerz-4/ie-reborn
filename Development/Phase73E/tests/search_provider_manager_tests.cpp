#include <iostream>
#include <filesystem>
#include "search/SearchProviderManager.h"
namespace {
int g_failures=0;
#define EXPECT_TRUE(c) do{ if(!(c)){ std::cerr<<"FAIL line "<<__LINE__<<" "<<#c<<"\n"; ++g_failures; } }while(0)
void TestDefaultsAndCrud() {
  phase73e::SearchProviderManager m; m.LoadDefaults();
  EXPECT_TRUE(m.providers().size()>=3);
  EXPECT_TRUE(m.DefaultProvider()!=nullptr);
  EXPECT_TRUE(m.DefaultProvider()->id=="bing");
  phase73e::SearchProvider custom; custom.id="custom"; custom.name="Custom"; custom.search_url_template="https://example.com/search?q={searchTerms}";
  std::string err;
  EXPECT_TRUE(m.AddProvider(custom,&err));
  EXPECT_TRUE(!m.AddProvider(custom,&err)); // duplicate
  EXPECT_TRUE(m.SetDefaultProvider("custom",&err));
  EXPECT_TRUE(m.DefaultProvider()->id=="custom");
  phase73e::SearchProvider edited=custom; edited.name="Custom2"; edited.search_url_template="https://example.com/find?q={searchTerms}";
  EXPECT_TRUE(m.EditProvider("custom",edited,&err));
  EXPECT_TRUE(m.GetProvider("custom")->name=="Custom2");
  EXPECT_TRUE(m.RemoveProvider("custom",&err));
  EXPECT_TRUE(m.GetProvider("custom")==nullptr);
}
void TestInvalid() {
  phase73e::SearchProviderManager m; m.LoadDefaults(); std::string err;
  phase73e::SearchProvider bad; bad.id="bad"; bad.name="Bad"; bad.search_url_template="https://example.com/no-token";
  EXPECT_TRUE(!m.AddProvider(bad,&err));
}
void TestPersist() {
  phase73e::SearchProviderManager m; m.LoadDefaults(); std::string err;
  auto p = std::filesystem::temp_directory_path() / L"ie-reborn-search-test.cfg";
  EXPECT_TRUE(m.SaveToFile(p.wstring(), &err));
  phase73e::SearchProviderManager m2;
  EXPECT_TRUE(m2.LoadFromFile(p.wstring(), &err));
  EXPECT_TRUE(m2.providers().size() == m.providers().size());
  EXPECT_TRUE(m2.DefaultProvider()!=nullptr);
  std::error_code ec; std::filesystem::remove(p, ec);
}
}
int main(){ TestDefaultsAndCrud(); TestInvalid(); TestPersist(); if(g_failures){ std::cerr<<"search_provider_manager_tests: "<<g_failures<<" failure(s)\n"; return 1;} std::cout<<"search_provider_manager_tests: PASS\n"; return 0; }
