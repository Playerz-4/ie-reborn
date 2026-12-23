#include "search/OpenSearchParser.h"
#include <algorithm>
#include <cctype>

namespace phase73e {
namespace {
std::string ToLower(std::string s){ for(char& c:s) c=(char)std::tolower((unsigned char)c); return s; }
std::string DecodeXmlEntities(const std::string& s) {
  std::string o; o.reserve(s.size());
  for (size_t i=0;i<s.size();++i) {
    if (s[i]=='&') {
      if (s.compare(i,5,"&amp;")==0){ o+='&'; i+=4; continue; }
      if (s.compare(i,4,"&lt;")==0){ o+='<'; i+=3; continue; }
      if (s.compare(i,4,"&gt;")==0){ o+='>'; i+=3; continue; }
      if (s.compare(i,6,"&quot;")==0){ o+='"'; i+=5; continue; }
      if (s.compare(i,6,"&apos;")==0){ o+='\''; i+=5; continue; }
    }
    o+=s[i];
  }
  return o;
}
std::string ExtractTagContent(const std::string& xml, const std::string& tag) {
  std::string lower = ToLower(xml);
  std::string open = "<" + ToLower(tag);
  size_t p = lower.find(open);
  if (p == std::string::npos) return "";
  p = lower.find('>', p);
  if (p == std::string::npos) return "";
  ++p;
  std::string close = "</" + ToLower(tag) + ">";
  size_t e = lower.find(close, p);
  if (e == std::string::npos) return "";
  return DecodeXmlEntities(xml.substr(p, e-p));
}
std::string ExtractAttr(const std::string& tag, const std::string& attr) {
  std::string lower = ToLower(tag);
  std::string needle = ToLower(attr) + "=";
  size_t p = lower.find(needle);
  if (p == std::string::npos) return "";
  p += needle.size();
  if (p >= tag.size()) return "";
  char q = tag[p];
  if (q != '"' && q != '\'') return "";
  ++p;
  size_t e = tag.find(q, p);
  if (e == std::string::npos) return "";
  return DecodeXmlEntities(tag.substr(p, e-p));
}
}

OpenSearchImportResult ParseOpenSearchDocument(const std::string& xml, const std::string& /*source_url*/) {
  OpenSearchImportResult r;
  if (xml.empty()) { r.error = "empty document"; return r; }
  std::string lower = ToLower(xml);
  if (lower.find("opensearchdescription") == std::string::npos && lower.find("opensearch") == std::string::npos) {
    r.error = "not an OpenSearch description";
    return r;
  }
  r.provider.name = ExtractTagContent(xml, "ShortName");
  if (r.provider.name.empty()) r.provider.name = ExtractTagContent(xml, "os:ShortName");
  if (r.provider.name.empty()) { r.error = "missing ShortName"; return r; }
  r.provider.icon_url = ExtractTagContent(xml, "Image");

  // Find Url tags
  size_t pos = 0;
  while (true) {
    size_t p = lower.find("<url", pos);
    if (p == std::string::npos) p = lower.find("<os:url", pos);
    if (p == std::string::npos) break;
    size_t e = xml.find('>', p);
    if (e == std::string::npos) break;
    std::string tag = xml.substr(p, e-p+1);
    std::string type = ToLower(ExtractAttr(tag, "type"));
    std::string tmpl = ExtractAttr(tag, "template");
    std::string role = ToLower(ExtractAttr(tag, "rel"));
    if (role != "self") {
      if (type.find("text/html") != std::string::npos && !tmpl.empty() && r.provider.search_url_template.empty()) {
        r.provider.search_url_template = tmpl;
      } else if ((type.find("application/x-suggestions+json") != std::string::npos ||
                  type.find("application/json") != std::string::npos) && !tmpl.empty() && r.provider.suggestions_url_template.empty()) {
        r.provider.suggestions_url_template = tmpl;
        r.provider.suggestions_format = SuggestionsFormat::kOpenSearchJson;
      }
    }
    pos = e + 1;
  }
  if (r.provider.search_url_template.empty()) { r.error = "missing text/html Url template"; return r; }
  // id from name
  r.provider.id = ToLower(r.provider.name);
  for (char& c : r.provider.id) { if (!( (c>='a'&&c<='z')||(c>='0'&&c<='9'))) c='-'; }
  r.provider.enabled = true;
  auto v = ValidateSearchProvider(r.provider);
  if (!v.ok) { r.error = v.message; return r; }
  r.ok = true; r.message = "ok";
  return r;
}
} // namespace phase73e
