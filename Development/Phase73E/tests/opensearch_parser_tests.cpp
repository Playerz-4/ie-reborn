#include <iostream>
#include <string>
#include "search/OpenSearchParser.h"
namespace {
int g_failures=0;
#define EXPECT_TRUE(c) do{ if(!(c)){ std::cerr<<"FAIL line "<<__LINE__<<" "<<#c<<"\n"; ++g_failures; } }while(0)
void TestValid() {
  const std::string xml = R"xml(<?xml version="1.0"?>
<OpenSearchDescription xmlns="http://a9.com/-/spec/opensearch/1.1/">
  <ShortName>Example</ShortName>
  <Url type="text/html" template="https://example.com/search?q={searchTerms}"/>
  <Url type="application/x-suggestions+json" template="https://example.com/suggest?q={searchTerms}"/>
</OpenSearchDescription>)xml";
  auto r = phase73e::ParseOpenSearchDocument(xml);
  EXPECT_TRUE(r.ok);
  EXPECT_TRUE(r.provider.name=="Example");
  EXPECT_TRUE(r.provider.search_url_template.find("{searchTerms}")!=std::string::npos);
  EXPECT_TRUE(r.provider.suggestions_url_template.find("suggest")!=std::string::npos);
}
void TestInvalid() {
  auto r = phase73e::ParseOpenSearchDocument("<html></html>");
  EXPECT_TRUE(!r.ok);
  auto r2 = phase73e::ParseOpenSearchDocument("");
  EXPECT_TRUE(!r2.ok);
  const std::string bad = R"xml(<OpenSearchDescription><ShortName>X</ShortName><Url type="text/html" template="javascript:{searchTerms}"/></OpenSearchDescription>)xml";
  auto r3 = phase73e::ParseOpenSearchDocument(bad);
  EXPECT_TRUE(!r3.ok);
}
}
int main(){ TestValid(); TestInvalid(); if(g_failures){ std::cerr<<"opensearch_parser_tests: "<<g_failures<<" failure(s)\n"; return 1;} std::cout<<"opensearch_parser_tests: PASS\n"; return 0; }
