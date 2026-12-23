#include <iostream>
#include <string>
#include "search/SuggestionsParser.h"
#include "search/SuggestionsDropdownModel.h"
namespace {
int g_failures=0;
#define EXPECT_TRUE(c) do{ if(!(c)){ std::cerr<<"FAIL line "<<__LINE__<<" "<<#c<<"\n"; ++g_failures; } }while(0)
void TestOpenSearchJson() {
  auto r = phase73e::ParseOpenSearchJsonSuggestions("[\"hel\",[\"hello\",\"help\",\"helmet\"]]", "hel");
  EXPECT_TRUE(r.ok);
  EXPECT_TRUE(r.suggestions.size()==3);
  EXPECT_TRUE(r.suggestions[0]=="hello");
  auto stale = phase73e::ParseOpenSearchJsonSuggestions("[\"old\",[\"old\"]]", "new");
  EXPECT_TRUE(!stale.ok);
  auto bad = phase73e::ParseOpenSearchJsonSuggestions("{nope}", "x");
  EXPECT_TRUE(!bad.ok);
}
void TestBingShape() {
  const std::string json = "{\"suggestionGroups\":[{\"searchSuggestions\":[{\"displayText\":\"bing\"},{\"displayText\":\"bing news\"}]}]}";
  auto r = phase73e::ParseBingAutosuggestJson(json);
  EXPECT_TRUE(r.ok);
  EXPECT_TRUE(r.suggestions.size()==2);
  EXPECT_TRUE(r.suggestions[1]=="bing news");
}
void TestDropdownModel() {
  phase73e::SuggestionsDropdownModel m;
  m.SetLoading("he");
  EXPECT_TRUE(m.state().open);
  EXPECT_TRUE(m.state().loading);
  m.SetSuggestions("he", {"hello","help"});
  EXPECT_TRUE(m.state().open);
  EXPECT_TRUE(!m.state().loading);
  EXPECT_TRUE(m.state().suggestions.size()==2);
  m.MoveSelection(+1);
  EXPECT_TRUE(m.state().selected_index==0);
  EXPECT_TRUE(m.SelectedOrQuery()=="hello");
  m.MoveSelection(+1);
  EXPECT_TRUE(m.state().selected_index==1);
  m.MoveSelection(+1); // wrap
  EXPECT_TRUE(m.state().selected_index==0);
  m.Close();
  EXPECT_TRUE(!m.state().open);
  // stale response ignored
  m.SetLoading("new");
  m.SetSuggestions("old", {"old"});
  EXPECT_TRUE(m.state().suggestions.empty());
}
}
int main(){ TestOpenSearchJson(); TestBingShape(); TestDropdownModel(); if(g_failures){ std::cerr<<"suggestions_parser_tests: "<<g_failures<<" failure(s)\n"; return 1;} std::cout<<"suggestions_parser_tests: PASS\n"; return 0; }
