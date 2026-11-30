// core/session/stateline.cpp — see stateline.hpp. lib/stateline.js, pattern by pattern; each regular expression is
// matched by hand, with the JavaScript's greedy meaning (none of these patterns needs backtracking to succeed).
#include "stateline.hpp"
#include "jsutil.hpp"

#include <vector>

namespace deck { namespace session {

using js::isSpace;
using js::nextCodePoint;
static const size_t npos = std::string::npos;

static uint32_t cpAt(const std::string& s, size_t i, size_t* next = nullptr) {
  if (i >= s.size()) { if (next) *next = i; return 0; }
  size_t j = i; const uint32_t c = nextCodePoint(s, j);
  if (next) *next = j;
  return c;
}
static size_t skipSpaces(const std::string& s, size_t i) {
  while (i < s.size()) { size_t j; if (!isSpace(cpAt(s, i, &j))) break; i = j; }
  return i;
}
static bool houseEmoji(uint32_t c) { return c == 0x2705 || c == 0x23F8 || c == 0x1F449; }   // ✅ ⏸ 👉
static bool lineTerminator(uint32_t c) { return c == '\n' || c == '\r' || c == 0x2028 || c == 0x2029; }

// \**\s*(DONE|WAITING|DECIDE)\s*:\s*\**  at i: the end, or npos
static size_t labelRest(const std::string& s, size_t i, std::string& label) {
  while (i < s.size() && s[i] == '*') i++;
  i = skipSpaces(s, i);
  static const char* const kLabels[] = { "DONE", "WAITING", "DECIDE" };
  size_t k = npos;
  for (const char* l : kLabels) if (s.compare(i, std::char_traits<char>::length(l), l) == 0) { label = l; k = i + label.size(); break; }
  if (k == npos) return npos;
  k = skipSpaces(s, k);
  if (k >= s.size() || s[k] != ':') return npos;
  k = skipSpaces(s, k + 1);
  while (k < s.size() && s[k] == '*') k++;
  return k;
}
// LABEL_RE = /(?:[✅⏸👉]️?\s*)?\**\s*(DONE|WAITING|DECIDE)\s*:\s*\**/gu  at i
static size_t labelAt(const std::string& s, size_t i, std::string& label) {
  size_t j;
  if (houseEmoji(cpAt(s, i, &j))) {
    size_t k = j, k2;
    if (cpAt(s, k, &k2) == 0xFE0F) k = k2;
    const size_t e = labelRest(s, skipSpaces(s, k), label);
    if (e != npos) return e;
  }
  return labelRest(s, i, label);
}

// s.split(re) where re is /\n\s*\n/ (dashes false) or /\n\s*\n|\n-{3,}/ (dashes true): the pieces
static std::vector<std::string> splitParagraphs(const std::string& s, bool dashes) {
  std::vector<std::string> out;
  size_t pos = 0, j = 0;
  while (j < s.size()) {
    if (s[j] != '\n') { j++; continue; }
    size_t end = npos;
    // \n\s*\n: the longest run of white space after it, back to its last \n
    for (size_t k = j + 1; k < s.size();) { size_t n; const uint32_t c = cpAt(s, k, &n); if (!isSpace(c)) break; if (c == '\n') end = n; k = n; }
    if (end == npos && dashes) { size_t k = j + 1; while (k < s.size() && s[k] == '-') k++; if (k - (j + 1) >= 3) end = k; }
    if (end == npos) { j++; continue; }
    out.push_back(s.substr(pos, j - pos));
    pos = j = end;
  }
  out.push_back(s.substr(pos));
  return out;
}

std::string statePlain(const std::string& in) {
  // .replace(/\[([^\]]*)\]\([^)]*\)/g, '$1')
  std::string a;
  for (size_t i = 0; i < in.size();) {
    if (in[i] == '[') {
      const size_t close = in.find(']', i + 1);
      if (close != npos && close + 1 < in.size() && in[close + 1] == '(') {
        const size_t paren = in.find(')', close + 2);
        if (paren != npos) { a.append(in, i + 1, close - i - 1); i = paren + 1; continue; }
      }
    }
    a += in[i++];
  }
  // .replace(/\*\*|__|`/g, '')
  std::string b;
  for (size_t i = 0; i < a.size();) {
    if (a.compare(i, 2, "**") == 0 || a.compare(i, 2, "__") == 0) { i += 2; continue; }
    if (a[i] == '`') { i++; continue; }
    b += a[i++];
  }
  // .replace(/^\s*(?:[-*•>]|\d+[.)])\s+/gm, ''): at each line start at or after the last match's end
  std::string c;
  size_t copied = 0, searchFrom = 0;
  for (size_t L = 0; L <= b.size();) {
    const bool lineStart = L == 0 || [&] { size_t p = L - 1; while (p > 0 && ((unsigned char)b[p] & 0xC0) == 0x80) p--; return lineTerminator(cpAt(b, p)); }();
    if (lineStart && L >= searchFrom && L < b.size()) {
      size_t k = skipSpaces(b, L), m = npos, n;
      const uint32_t ch = cpAt(b, k, &n);
      if (ch == '-' || ch == '*' || ch == '>' || ch == 0x2022) m = n;
      else if (k < b.size() && b[k] >= '0' && b[k] <= '9') { size_t d = k; while (d < b.size() && b[d] >= '0' && b[d] <= '9') d++; if (d < b.size() && (b[d] == '.' || b[d] == ')')) m = d + 1; }
      if (m != npos) {
        const size_t e = skipSpaces(b, m);
        if (e > m) { c.append(b, copied, L - copied); copied = searchFrom = e; L = e; continue; }
      }
    }
    if (L >= b.size()) break;
    size_t n; cpAt(b, L, &n); L = n;
  }
  c.append(b, copied, npos);
  // .replace(/[✅⏸👉]️?/gu, '')
  std::string d;
  for (size_t i = 0; i < c.size();) {
    size_t n; const uint32_t ch = cpAt(c, i, &n);
    if (houseEmoji(ch)) { size_t n2; if (cpAt(c, n, &n2) == 0xFE0F) n = n2; i = n; continue; }
    d.append(c, i, n - i); i = n;
  }
  // .replace(/\s+/g, ' ').trim()
  return js::trim(js::collapseSpaces(d));
}

std::map<std::string, std::string> stateSections(const std::string& s) {
  struct Mark { size_t start, end; std::string label; };
  std::vector<Mark> marks;
  for (size_t i = 0; i < s.size();) {
    std::string label;
    const size_t e = labelAt(s, i, label);
    if (e != npos) { marks.push_back({ i, e, label }); i = e; continue; }
    size_t n; cpAt(s, i, &n); i = n;
  }
  std::map<std::string, std::string> out;
  for (size_t m = 0; m < marks.size(); m++) {
    const size_t end = m + 1 < marks.size() ? marks[m + 1].start : s.size();
    // the first paragraph that has text: a "---" rule or a blank line ends the section
    std::string body;
    for (const std::string& p : splitParagraphs(s.substr(marks[m].end, end - marks[m].end), true)) if (!js::trim(p).empty()) { body = p; break; }
    const std::string v = statePlain(body);
    if (!v.empty()) out[marks[m].label] = v;
  }
  return out;
}

static char lower(char c) { return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c; }
static bool startsWithI(const std::string& s, size_t at, const char* p) {
  const size_t n = std::char_traits<char>::length(p);
  if (s.size() < at + n) return false;
  for (size_t i = 0; i < n; i++) if (lower(s[at + i]) != lower(p[i])) return false;
  return true;
}
// /^(nothing|none|no decision|n\/a)\b/i
static bool asksNothing(const std::string& s) {
  for (const char* w : { "nothing", "none", "no decision", "n/a" }) {
    const size_t n = std::char_traits<char>::length(w);
    if (startsWithI(s, 0, w) && (s.size() == n || !js::isWordChar((unsigned char)s[n]))) return true;
  }
  return false;
}

nlohmann::json stateLine(const std::optional<std::string>& lastText, const std::optional<std::string>& recap) {
  using nlohmann::json;
  const std::string text = lastText ? *lastText : std::string();
  const auto sec = stateSections(text);
  auto it = sec.find("DECIDE");
  if (it != sec.end() && !asksNothing(it->second)) return json{ { "text", it->second }, { "needsYou", true }, { "from", "decide" } };
  it = sec.find("WAITING");
  if (it != sec.end()) return json{ { "text", it->second }, { "needsYou", false }, { "from", "waiting" } };
  // String(recap || '').replace(/\(disable recaps in \/config\)/i, ''): the first one only
  std::string rc = recap ? *recap : std::string();
  static const char kNote[] = "(disable recaps in /config)";
  for (size_t i = 0; i + sizeof(kNote) - 1 <= rc.size(); i++) if (startsWithI(rc, i, kNote)) { rc.erase(i, sizeof(kNote) - 1); break; }
  const std::string r = statePlain(rc);
  if (!r.empty()) return json{ { "text", r }, { "needsYou", false }, { "from", "recap" } };
  // the last paragraph of the newest text
  std::string last;
  for (const std::string& p : splitParagraphs(text, false)) { const std::string v = statePlain(p); if (!v.empty()) last = v; }
  if (last.empty()) return json();
  // 200 code points at most: 199 and an ellipsis
  size_t i = 0, cps = 0, cut = npos;
  while (i < last.size()) { if (cps == 199) cut = i; size_t n; cpAt(last, i, &n); i = n; cps++; }
  if (cps > 200) last = last.substr(0, cut) + "\xE2\x80\xA6";
  return json{ { "text", last }, { "needsYou", false }, { "from", "latest" } };
}

}}  // namespace deck::session
