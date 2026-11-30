// core/deck/tilemodel.cpp - see tilemodel.hpp. lib/tilemodel.js, function for function.
#include "tilemodel.hpp"
#include "util.hpp"
#include "../session/jsutil.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <map>

namespace deck { namespace core {

namespace js = deck::session::js;
using ojson = nlohmann::ordered_json;

const char* const kTileModelDir = "tile-model";

namespace {
inline bool isDigit(char c) { return c >= '0' && c <= '9'; }
inline bool isHex(char c) { return isDigit(c) || ((c | 32) >= 'a' && (c | 32) <= 'f'); }
std::string lowerTrim(const json& v) {
  std::string s;
  if (v.is_string()) s = v.get<std::string>();
  else if (v.is_number() || v.is_boolean()) s = v.dump();
  size_t a = 0, b = s.size();
  while (a < b && std::isspace((unsigned char)s[a])) a++;
  while (b > a && std::isspace((unsigned char)s[b - 1])) b--;
  s = s.substr(a, b - a);
  for (char& c : s) c = (char)std::tolower((unsigned char)c);
  return s;
}
bool defaultWord(const std::string& s) { return s == "default" || s == "account" || s == "account-default" || s == "none" || s == "clear"; }
bool endsWith(const std::string& s, const std::string& suf) { return s.size() >= suf.size() && s.compare(s.size() - suf.size(), suf.size(), suf) == 0; }
json refusal(const std::string& why) { return { { "ok", false }, { "error", why } }; }
}  // namespace

const std::vector<ModelChoice>& tileModels() {
  static const std::vector<ModelChoice> m = { { "claude-opus-5-5", "Opus 5.5", "opus" }, { "claude-sonnet-5-5", "Sonnet 5.5", "sonnet" },
    { "claude-haiku-5-5", "Haiku 5.5", "haiku" }, { "claude-fable-5-2", "Fable 5.2", "fable" } };
  return m;
}
const std::vector<std::string>& tileEfforts() {
  static const std::vector<std::string> e = { "low", "medium", "high", "xhigh", "max" };
  return e;
}

Clean cleanModel(const json& v, std::string& out) {
  out.clear();
  if (v.is_null()) return Clean::Default;
  const std::string s = lowerTrim(v);
  if (s.empty()) return Clean::Unknown;
  if (defaultWord(s)) return Clean::Default;
  for (const ModelChoice& m : tileModels()) if (s == m.id || s == m.alias) { out = m.id; return Clean::Value; }
  return Clean::Unknown;
}
Clean cleanEffort(const json& v, std::string& out) {
  out.clear();
  if (v.is_null()) return Clean::Default;
  const std::string s = lowerTrim(v);
  if (s.empty()) return Clean::Unknown;
  if (defaultWord(s)) return Clean::Default;
  for (const std::string& e : tileEfforts()) if (s == e) { out = e; return Clean::Value; }
  return Clean::Unknown;
}
std::string storedModel(const json& v) { std::string o; return cleanModel(v, o) == Clean::Value ? o : std::string(); }
std::string storedEffort(const json& v) { std::string o; return cleanEffort(v, o) == Clean::Value ? o : std::string(); }
std::string modelName(const std::string& id) {
  for (const ModelChoice& m : tileModels()) if (id == m.id) return m.name;
  return id;
}

json tileModelPlan(const std::string& curModel, const std::string& curEffort, const json& change) {
  std::string model = curModel, effort = curEffort;
  const json empty = json::object();
  const json& c = change.is_object() ? change : empty;
  if (js::get(c, "default") == json(true)) { model.clear(); effort.clear(); }
  if (c.find("model") != c.end()) {
    std::string m;
    const Clean k = cleanModel(c["model"], m);
    if (k == Clean::Unknown) return refusal("unknown model " + c["model"].dump() + " (opus, sonnet, haiku, fable, or default)");
    model = m;
  }
  if (c.find("effort") != c.end()) {
    std::string e;
    const Clean k = cleanEffort(c["effort"], e);
    if (k == Clean::Unknown) return refusal("unknown effort " + c["effort"].dump() + " (low, medium, high, xhigh, max, or default)");
    effort = e;
  }
  return { { "ok", true }, { "model", model }, { "effort", effort }, { "changed", model != curModel || effort != curEffort } };
}

json tileModelStep(const std::vector<std::string>& pending, const json& views, double now) {
  std::map<std::string, json> by;
  if (views.is_array()) for (const json& v : views) if (v.is_object()) by[js::str(js::get(v, "id"))] = v;
  json refresh = json::array(), drop = json::array();
  for (const std::string& id : pending) {
    auto it = by.find(id);
    if (it == by.end()) { drop.push_back(id); continue; }
    const json& v = it->second;
    if (js::get(v, "kind") != json("claude") || js::truthy(js::get(v, "asleep"))) { drop.push_back(id); continue; }
    if (!js::truthy(js::get(v, "running"))) { refresh.push_back(id); continue; }
    const json& lk = js::get(v, "lastKeyAt");
    const bool typed = lk.is_number() && lk.get<double>() != 0 && now - lk.get<double>() < kTileModelTypingMs;
    const json& bg = js::get(v, "background");
    if (js::truthy(js::get(v, "ready")) && !(bg.is_number() && bg.get<double>() > 0) && !js::truthy(js::get(v, "talking")) && !typed) refresh.push_back(id);
  }
  return { { "refresh", refresh }, { "drop", drop } };
}

bool tileModelIdOk(const std::string& id) {
  // /^tm-\d{8}T\d{6}Z-[0-9a-f]{4}$/i
  if (id.size() != 3 + 8 + 1 + 6 + 1 + 1 + 4 || id.compare(0, 3, "tm-") != 0) return false;
  for (size_t i = 3; i < 11; i++) if (!isDigit(id[i])) return false;
  if ((id[11] | 32) != 't') return false;
  for (size_t i = 12; i < 18; i++) if (!isDigit(id[i])) return false;
  if ((id[18] | 32) != 'z' || id[19] != '-') return false;
  for (size_t i = 20; i < 24; i++) if (!isHex(id[i])) return false;
  return true;
}
static bool tileIdOk(const std::string& s) {      // /^[0-9a-f-]{8,64}$/i
  if (s.size() < 8 || s.size() > 64) return false;
  for (char c : s) if (!(isHex(c) || c == '-')) return false;
  return true;
}

json tileModelCheckRequest(const json& raw, const std::string& id, double now) {
  if (!raw.is_object()) return refusal("not a request");
  if (js::str(js::get(raw, "id")) != id || !tileModelIdOk(id)) return refusal("the request names another id");
  if (js::get(raw, "kind") != json("tile-model")) return refusal("unknown kind " + (raw.contains("kind") ? raw["kind"].dump() : std::string("undefined")));
  const json& ex = js::get(raw, "expiresAt");
  if (ex.is_string()) {
    // Date.parse of an ISO stamp: YYYY-MM-DDTHH:MM:SS(.mmm)Z
    const std::string s = ex.get<std::string>();
    int Y = 0, M = 0, D = 0, h = 0, mi = 0, se = 0;
    if (std::sscanf(s.c_str(), "%d-%d-%dT%d:%d:%d", &Y, &M, &D, &h, &mi, &se) == 6) {
      auto days = [](int y, int m, int d) { y -= m <= 2; const int era = (y >= 0 ? y : y - 399) / 400; const unsigned yoe = (unsigned)(y - era * 400); const unsigned doy = (153u * (unsigned)(m + (m > 2 ? -3 : 9)) + 2) / 5 + (unsigned)d - 1; const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy; return (double)era * 146097 + (double)doe - 719468; };
      const double t = ((days(Y, M, D) * 24 + h) * 60 + mi) * 60000.0 + se * 1000.0;
      if (now > t) return refusal("expired: the session stopped waiting for it");
    }
  }
  const std::string tile = js::str(js::get(raw, "tile"));
  if (!tileIdOk(tile)) return refusal("no tile id (CLAUDE_DECK_TILE)");
  json change = json::object();
  if (js::get(raw, "default") == json(true)) change["default"] = true;
  for (const char* k : { "model", "effort" }) {
    const json& v = js::get(raw, k);
    if (raw.contains(k) && !v.is_null() && !(v.is_string() && v.get<std::string>().empty())) change[k] = v;
  }
  if (change.empty()) return refusal("nothing asked: give a model, an effort or default");
  const json p = tileModelPlan("", "", change);
  if (!js::truthy(js::get(p, "ok"))) return p;
  std::string lower = tile; for (char& c : lower) c = (char)std::tolower((unsigned char)c);
  std::string by = js::str(js::get(raw, "by"));
  std::string collapsed; bool sp = false;
  for (char c : by) { if (std::isspace((unsigned char)c)) { sp = true; continue; } if (sp && !collapsed.empty()) collapsed += ' '; sp = false; collapsed += c; }
  if (collapsed.size() > 80) collapsed.resize(80);
  return { { "ok", true }, { "req", { { "id", id }, { "tile", lower }, { "change", change }, { "by", collapsed } } } };
}

// ---------------------------------------------------------------- the inbox
TileModelInbox::TileModelInbox(Files& files, Clock& clock, std::string dir, std::function<json(const json&)> apply)
  : files_(files), clock_(clock), dir_(std::move(dir)), apply_(std::move(apply)) {}

void TileModelInbox::start() { files_.makeDirs(dir_); drain(); }

std::vector<json> TileModelInbox::drain() {
  std::vector<json> done;
  if (busy_) return done;
  busy_ = true;
  struct Free { bool& b; ~Free() { b = false; } } freeIt{ busy_ };
  const std::vector<std::string> names = files_.list(dir_);
  static const char kRequest[] = ".request.json";
  for (const std::string& n : names) {
    if (!endsWith(n, kRequest)) continue;
    const std::string id = n.substr(0, n.size() - (sizeof kRequest - 1));
    if (!tileModelIdOk(id)) continue;
    const std::string taken = joinPath(dir_, id + ".taken.json"), ackFile = joinPath(dir_, id + ".ack.json");
    if (!files_.rename(joinPath(dir_, n), taken)) continue;
    json raw;
    { std::string body;
      if (files_.read(taken, body)) {
        if (body.compare(0, 3, "\xEF\xBB\xBF") == 0) body.erase(0, 3);
        raw = json::parse(body, nullptr, false);
        if (raw.is_discarded()) raw = json();
      } }
    const double nowMs = clock_.nowMs();
    const json c = tileModelCheckRequest(raw, id, nowMs);
    const bool checked = js::truthy(js::get(c, "ok"));
    json res;
    if (!checked) res = refusal(js::str(js::get(c, "error")));
    else {
      try { res = apply_ ? apply_(c["req"]) : json(); if (!js::truthy(res)) res = refusal("nothing applied"); }
      catch (const std::exception& e) { std::string w = e.what(); if (w.size() > 300) w.resize(300); res = refusal(w.empty() ? "Error" : w); }
      catch (...) { res = refusal("refused"); }
    }
    const std::string at = isoTime(clock_.nowMs());
    ojson ack;
    ack["id"] = id;
    if (js::truthy(js::get(res, "ok"))) {
      ack["ok"] = true;
      ack["tileId"] = js::truthy(js::get(res, "tileId")) ? ojson(js::get(res, "tileId")) : ojson();
      ack["model"] = js::truthy(js::get(res, "model")) ? ojson(js::get(res, "model")) : ojson();
      ack["effort"] = js::truthy(js::get(res, "effort")) ? ojson(js::get(res, "effort")) : ojson();
      ack["applies"] = js::truthy(js::get(res, "applies")) ? ojson(js::get(res, "applies")) : ojson("at the next idle");
    } else { ack["ok"] = false; ack["error"] = js::truthy(js::get(res, "error")) ? ojson(js::get(res, "error")) : ojson("refused"); }
    ack["at"] = at;
    if (files_.write(ackFile + ".tmp", ack.dump())) files_.rename(ackFile + ".tmp", ackFile);
    files_.remove(taken);
    ojson row;
    row["at"] = isoTime(clock_.nowMs()); row["id"] = id;
    row["tile"] = checked ? ojson(c["req"]["tile"]) : ojson(); row["by"] = checked ? ojson(c["req"]["by"]) : ojson();
    row["ok"] = ack["ok"];
    if (ack["ok"].get<bool>()) { row["model"] = ack["model"]; row["effort"] = ack["effort"]; row["applies"] = ack["applies"]; } else row["error"] = ack["error"];
    { const std::string file = joinPath(dir_, "log.jsonl"); std::string all; if (!files_.read(file, all)) all.clear(); files_.write(file, all + row.dump() + "\n"); }
    done.push_back(json::parse(ack.dump()));
  }
  // answers nobody read and stranded taken files older than a day
  for (const std::string& n : names) {
    if (!endsWith(n, ".ack.json") && !endsWith(n, ".taken.json")) continue;
    const std::string p = joinPath(dir_, n);
    const FileStat st = files_.stat(p);
    if (st.exists && !st.isDir && clock_.nowMs() - st.mtimeMs > kTileModelPruneMs) files_.remove(p);
  }
  return done;
}

}}  // namespace deck::core
