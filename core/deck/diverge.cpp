// core/deck/diverge.cpp - see diverge.hpp. lib/diverge.js, function for function.
#include "diverge.hpp"
#include "util.hpp"
#include <cmath>
#include <cstdio>
#include <set>

namespace deck { namespace core { namespace diverge {

namespace {
bool isDig(char c) { return c >= '0' && c <= '9'; }
// every value of `"<key>":"<value>"` in the text, in order
template <class F> void eachValue(const std::string& t, const char* key, F f) {
  const std::string pat = std::string("\"") + key + "\":\"";
  for (size_t p = t.find(pat); p != std::string::npos; p = t.find(pat, p + 1)) {
    const size_t a = p + pat.size(), b = t.find('"', a);
    if (b == std::string::npos) break;
    f(t.substr(a, b - a));
  }
}
struct Copy { std::string file; uint64_t size = 0; std::set<std::string> ids; std::string last; bool hasLast = false; };
bool readCopy(Files& files, const std::string& file, Copy& c) {
  if (file.empty()) return false;
  std::string text;
  if (!files.read(file, text)) return false;
  const FileStat st = files.stat(file);
  c.file = file; c.size = st.exists ? st.size : text.size();
  eachValue(text, "uuid", [&](const std::string& v) { c.ids.insert(v); });
  eachValue(text, "timestamp", [&](const std::string& v) { c.last = v; c.hasLast = true; });
  return true;
}
std::string stripAnsi(const std::string& s) {
  std::string o;
  for (size_t i = 0; i < s.size(); i++) {
    const char c = s[i];
    if (c == '\r') continue;
    if (c == 0x1b) {
      if (i + 1 < s.size() && s[i + 1] == '[') { i += 2; while (i < s.size() && !(s[i] >= '@' && s[i] <= '~')) i++; continue; }
      if (i + 1 < s.size() && s[i + 1] == ']') { i += 2; while (i < s.size() && s[i] != 0x07 && !(s[i] == 0x1b && i + 1 < s.size() && s[i + 1] == '\\')) i++; if (i < s.size() && s[i] == 0x1b) i++; continue; }
      if (i + 1 < s.size() && (s[i + 1] == '(' || s[i + 1] == ')')) { i += 2; continue; }
    }
    o += c;
  }
  return o;
}
}  // namespace

std::string plain(const std::string& text) { return stripAnsi(text); }

bool refusedAsDiverged(const std::string& text) {
  const std::string t = stripAnsi(text);
  const size_t a = t.find("already exists under ");
  return a != std::string::npos && t.find(" and has DIVERGED from the source", a) != std::string::npos;
}
json refusalLasts(const std::string& text) {
  const std::string t = stripAnsi(text);
  json out = { { "target", nullptr }, { "source", nullptr } };
  for (const char* w : { "target", "source" }) {
    const std::string pat = std::string(w) + " last active:";
    const size_t p = t.find(pat);
    if (p == std::string::npos) continue;
    size_t a = p + pat.size();
    while (a < t.size() && (t[a] == ' ' || t[a] == '\t')) a++;
    size_t b = a;
    while (b < t.size() && t[b] != ' ' && t[b] != '\t' && t[b] != '\n') b++;
    const std::string v = t.substr(a, b - a);
    if (v.size() >= 5 && isDig(v[0]) && isDig(v[1]) && isDig(v[2]) && isDig(v[3]) && v[4] == '-') out[w] = v;
  }
  return out;
}
std::string findSession(Files& files, const std::string& configDir, const std::string& sid) {
  if (configDir.empty() || sid.empty()) return std::string();
  const std::string projects = joinPath(configDir, "projects");
  for (const std::string& slug : files.list(projects)) {
    const std::string f = joinPath(joinPath(projects, slug), sid + ".jsonl");
    if (files.isFile(f)) return f;
  }
  return std::string();
}
json compare(Files& files, const std::string& sourceFile, const std::string& targetFile) {
  Copy s, t;
  if (!readCopy(files, sourceFile, s) || !readCopy(files, targetFile, t)) return nullptr;
  size_t shared = 0;
  for (const std::string& id : s.ids) if (t.ids.count(id)) shared++;
  auto side = [&](const Copy& c) { return json{ { "file", c.file }, { "size", (double)c.size }, { "last", c.hasLast ? json(c.last) : json(nullptr) }, { "only", (double)(c.ids.size() - shared) } }; };
  return { { "source", side(s) }, { "target", side(t) }, { "shared", (double)shared } };
}
std::string stamp(double ms) {
  // civil-from-days (Howard Hinnant), UTC
  const long long secs = (long long)std::floor(ms / 1000.0);
  long long days = secs / 86400, rem = secs % 86400;
  if (rem < 0) { rem += 86400; days--; }
  days += 719468;
  const long long era = (days >= 0 ? days : days - 146096) / 146097;
  const unsigned doe = (unsigned)(days - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  long long y = (long long)yoe + era * 400;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  const unsigned d = doy - (153 * mp + 2) / 5 + 1, m = mp < 10 ? mp + 3 : mp - 9;
  if (m <= 2) y++;
  char buf[48];
  std::snprintf(buf, sizeof buf, "%04lld%02u%02uT%02lld%02lld%02lldZ", y, m, d, rem / 3600, (rem % 3600) / 60, rem % 60);
  return buf;
}
std::string backupName(const std::string& file, double ms) { return file + ".superseded-" + stamp(ms); }
std::string backUp(Files& files, const std::string& file, double ms) {
  std::string dest = backupName(file, ms);
  for (int n = 1; files.stat(dest).exists; n++) dest = backupName(file, ms) + "-" + std::to_string(n);
  return files.copy(file, dest) ? dest : std::string();
}
std::string sizeWords(double n) {
  char b[48];
  if (!(n >= 0)) return "?";
  if (n < 1024) { std::snprintf(b, sizeof b, "%.0f B", n); return b; }
  if (n < 1048576) { std::snprintf(b, sizeof b, "%.0f KB", std::floor(n / 1024 + 0.5)); return b; }
  if (n < 1073741824.0) { std::snprintf(b, sizeof b, n < 10485760 ? "%.1f MB" : "%.0f MB", n / 1048576); return b; }
  std::snprintf(b, sizeof b, "%.1f GB", n / 1073741824.0);
  return b;
}
std::string lastWords(const json& isoJ) {
  const std::string s = isoJ.is_string() ? isoJ.get<std::string>() : std::string();
  // ^\d{4}-\d\d-\d\dT\d\d:\d\d(?::\d\d(?:\.\d+)?)?Z$
  auto dd = [&](size_t i, size_t n) { if (i + n > s.size()) return false; for (size_t k = 0; k < n; k++) if (!isDig(s[i + k])) return false; return true; };
  if (!(s.size() > 16 && dd(0, 4) && s[4] == '-' && dd(5, 2) && s[7] == '-' && dd(8, 2) && s[10] == 'T' && dd(11, 2) && s[13] == ':' && dd(14, 2))) return "unknown";
  size_t i = 16;
  if (s[i] == ':') {
    if (!dd(i + 1, 2)) return "unknown";
    i += 3;
    if (i < s.size() && s[i] == '.') { size_t k = i + 1; while (k < s.size() && isDig(s[k])) k++; if (k == i + 1) return "unknown"; i = k; }
  }
  if (i + 1 != s.size() || s[i] != 'Z') return "unknown";
  return s.substr(0, 10) + " " + s.substr(11, 5) + " UTC";
}
json stripView(const std::string& sid, const std::string& srcId, const std::string& srcLabel,
               const std::string& tgtId, const std::string& tgtLabel, const json& cmp, const json& lasts) {
  auto side = [&](const std::string& id, const std::string& label, const char* which) {
    const bool c = cmp.is_object();
    json last = nullptr;
    if (c && cmp[which]["last"].is_string()) last = cmp[which]["last"];
    else if (lasts.is_object() && lasts.contains(which) && lasts[which].is_string()) last = lasts[which];
    return json{ { "account", id }, { "label", label.empty() ? id : label },
                 { "only", c ? cmp[which]["only"] : json(nullptr) }, { "size", c ? cmp[which]["size"] : json(nullptr) },
                 { "sizeText", c ? sizeWords(cmp[which]["size"].get<double>()) : std::string("?") },
                 { "last", last }, { "lastText", lastWords(last) } };
  };
  return { { "sid", sid }, { "shared", cmp.is_object() ? cmp["shared"] : json(nullptr) }, { "source", side(srcId, srcLabel, "source") }, { "target", side(tgtId, tgtLabel, "target") } };
}

}}}  // namespace deck::core::diverge
