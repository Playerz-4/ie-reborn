#include "search/SuggestionsParser.h"
#include <cctype>

namespace phase73e {
namespace {
void SkipWs(const std::string& s, size_t& i) { while (i<s.size() && (s[i]==' '||s[i]=='\n'||s[i]=='\r'||s[i]=='\t')) ++i; }
bool ParseString(const std::string& s, size_t& i, std::string& out) {
  out.clear(); SkipWs(s,i); if (i>=s.size() || s[i] != '"') return false; ++i;
  while (i < s.size()) {
    char c = s[i++];
    if (c == '"') return true;
    if (c == '\\') {
      if (i >= s.size()) return false;
      char e = s[i++];
      switch(e) {
        case '"': out.push_back('"'); break;
        case '\\': out.push_back('\\'); break;
        case '/': out.push_back('/'); break;
        case 'n': out.push_back('\n'); break;
        case 'r': out.push_back('\r'); break;
        case 't': out.push_back('\t'); break;
        case 'u': {
          // minimal: skip 4 hex digits, emit '?' as placeholder to avoid complex unicode handling
          if (i+4 > s.size()) return false;
          out.push_back('?');
          i += 4;
          break;
        }
        default: return false;
      }
    } else {
      out.push_back(c);
    }
  }
  return false;
}
}

SuggestionResult ParseOpenSearchJsonSuggestions(const std::string& json, const std::string& expected_query) {
  SuggestionResult r;
  size_t i=0; SkipWs(json,i);
  if (i>=json.size() || json[i] != '[') { r.error = "malformed json: expected array"; return r; }
  ++i;
  std::string q;
  if (!ParseString(json, i, q)) { r.error = "malformed json: expected query string"; return r; }
  r.query = q;
  SkipWs(json,i);
  if (i>=json.size() || json[i] != ',') { r.error = "malformed json: expected comma"; return r; }
  ++i; SkipWs(json,i);
  if (i>=json.size() || json[i] != '[') { r.error = "malformed json: expected suggestions array"; return r; }
  ++i;
  while (true) {
    SkipWs(json,i);
    if (i < json.size() && json[i] == ']') { ++i; break; }
    std::string item;
    if (!ParseString(json, i, item)) { r.error = "malformed json: bad suggestion item"; return r; }
    r.suggestions.push_back(item);
    SkipWs(json,i);
    if (i < json.size() && json[i] == ',') { ++i; continue; }
    if (i < json.size() && json[i] == ']') { ++i; break; }
    r.error = "malformed json: expected comma or ]"; return r;
  }
  if (!expected_query.empty() && r.query != expected_query) {
    r.error = "stale response"; return r;
  }
  r.ok = true;
  return r;
}

SuggestionResult ParseBingAutosuggestJson(const std::string& json) {
  // Minimal extraction: look for "suggestionGroups" then "searchSuggestions" then "displayText" strings.
  // This is intentionally tolerant but safe; malformed JSON will just return no/partial results.
  SuggestionResult r;
  size_t pos = 0;
  while (true) {
    pos = json.find("\"displayText\"", pos);
    if (pos == std::string::npos) break;
    pos += 13;
    size_t colon = json.find(':', pos);
    if (colon == std::string::npos) break;
    size_t i = colon + 1;
    std::string val;
    if (ParseString(json, i, val)) r.suggestions.push_back(val);
    pos = i;
  }
  if (r.suggestions.empty()) {
    // Try OpenSearch-like fallback
    auto os = ParseOpenSearchJsonSuggestions(json, "");
    if (os.ok) return os;
    r.error = "no suggestions parsed";
    return r;
  }
  r.ok = true;
  return r;
}
} // namespace phase73e
