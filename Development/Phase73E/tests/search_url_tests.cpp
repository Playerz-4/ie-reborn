#include <iostream>
#include <string>
#include "search/SearchUrl.h"
namespace {
int g_failures=0;
#define EXPECT_TRUE(c) do{ if(!(c)){ std::cerr<<"FAIL line "<<__LINE__<<" "<<#c<<"\n"; ++g_failures; } }while(0)
void TestEncode() {
  EXPECT_TRUE(phase73e::UrlEncodeComponent("hello world")=="hello%20world");
  EXPECT_TRUE(phase73e::UrlEncodeComponent("a+b&c=d")=="a%2Bb%26c%3Dd");
}
void TestBuild() {
  bool ok=false; std::string err; auto url=phase73e::BuildSearchUrl("https://www.bing.com/search?q={searchTerms}", "cats & dogs", &ok, &err);
  EXPECT_TRUE(ok);
  EXPECT_TRUE(url.find("cats%20%26%20dogs")!=std::string::npos);
  phase73e::BuildSearchUrl("https://example.com/?q={searchTerms}", "", &ok, &err);
  EXPECT_TRUE(!ok);
  phase73e::BuildSearchUrl("https://example.com/?q=test", "x", &ok, &err);
  EXPECT_TRUE(!ok);
  phase73e::BuildSearchUrl("ftp://example.com/?q={searchTerms}", "x", &ok, &err);
  EXPECT_TRUE(!ok);
}
}
int main(){ TestEncode(); TestBuild(); if(g_failures){ std::cerr<<"search_url_tests: "<<g_failures<<" failure(s)\n"; return 1;} std::cout<<"search_url_tests: PASS\n"; return 0; }
