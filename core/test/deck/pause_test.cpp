// core/test/deck/pause_test.cpp - core/deck/pause.hpp against what the REAL lib/pause.js answered:
// core/test/fixtures/deck/pause.json, written by core/test/deck/gen-pause.js. The four reasons' PAUSE and RESUME texts
// (2026-12-01; "the Claude Deck" in the JS reads as this build's DECK_EDITION_THE), cleanKind, and every op of the
// scripted runs replayed on Pauses: what it returned, then each tile's view, saved mark, reason, canResume, talking.
#include "t.hpp"
#include "../../deck/pause.hpp"

void testPauseRules(const std::string& fixtures);

namespace {
std::string asEdition(std::string s) {
  const std::string from = "the Claude Deck", to = DECK_EDITION_THE;
  for (size_t at = s.find(from); at != std::string::npos; at = s.find(from, at + to.size())) s.replace(at, from.size(), to);
  return s;
}
deck::core::Pauses::View viewOf(const json& v) {
  deck::core::Pauses::View o;
  o.id = v.value("id", std::string()); o.running = v.value("running", false); o.ready = v.value("ready", false);
  o.status = v.value("status", std::string()); o.statusAt = v.contains("statusAt") && v["statusAt"].is_number() ? v["statusAt"].get<double>() : 0;
  o.hasText = v.contains("lastText") && v["lastText"].is_string(); if (o.hasText) o.lastText = v["lastText"].get<std::string>();
  o.lastAssistantAt = v.contains("lastAssistantAt") && v["lastAssistantAt"].is_number() ? v["lastAssistantAt"].get<double>() : 0;
  if (v.contains("prompt") && v["prompt"].is_object()) { o.hasPrompt = true; o.promptKind = v["prompt"].value("kind", std::string()); o.promptAt = v["prompt"]["at"].get<double>(); }
  o.sid = v.contains("sid") && v["sid"].is_string() ? v["sid"].get<std::string>() : std::string();
  return o;
}
std::string s(const json& o, const char* k) { return o.contains(k) && o[k].is_string() ? o[k].get<std::string>() : std::string(); }
}

void testPauseRules(const std::string& fixtures) {
  if (!want("pause")) return;
  using namespace deck::core;
  const json f = loadFixture(fixtures, "pause");
  check("pause kinds", json(pauseKinds()) == f["kinds"]);
  for (const json& c : f["clean"]) check("pause cleanKind " + c["k"].dump(), json(pauseCleanKind(c["k"].get<std::string>())) == c["out"]);
  for (const std::string& k : pauseKinds()) {
    const std::string p = pausePromptText(k), r = resumePromptText(k);
    const std::string wp = asEdition(f["prompts"][k]["pause"].get<std::string>()), wr = asEdition(f["prompts"][k]["resume"].get<std::string>());
    size_t dp = 0; while (dp < p.size() && dp < wp.size() && p[dp] == wp[dp]) dp++;
    size_t dr = 0; while (dr < r.size() && dr < wr.size() && r[dr] == wr[dr]) dr++;
    check("pause PAUSE text: " + k, p == wp, "differs at " + std::to_string(dp) + ": " + p.substr(dp, 60) + " | want " + wp.substr(dp, 60));
    check("pause RESUME text: " + k, r == wr, "differs at " + std::to_string(dr) + ": " + r.substr(dr, 60) + " | want " + wr.substr(dr, 60));
  }
  check("pause: no reason = the deck restart's texts", std::string(pausePromptText()) == pausePromptText("deck") && std::string(resumePromptText()) == resumePromptText("deck"));
  for (const json& run : f["runs"]) {
    Pauses ps;
    const std::string name = run["name"].get<std::string>();
    int i = 0;
    for (const json& row : run["rows"]) {
      const json& op = row["op"];
      const std::string what = op["op"].get<std::string>(), tag = "pause run '" + name + "' op " + std::to_string(i++) + " " + what;
      json res = nullptr;
      if (what == "pause") {
        const bool hasBefore = op.contains("textBefore") && op["textBefore"].is_string();
        ps.pause(s(op, "id"), op["now"].get<double>(), op.value("untilRestart", false), hasBefore, hasBefore ? op["textBefore"].get<std::string>() : std::string(), s(op, "file"), s(op, "sid"), s(op, "kind"));
      } else if (what == "resume") {
        res = ps.resume(s(op, "id"), s(op, "kind"), op["now"].get<double>(), s(op, "file"), s(op, "sid"));
      } else if (what == "load") {
        ps.load(s(op, "id"), op["saved"], op.value("resumeAll", false));
      } else if (what == "step") {
        std::vector<Pauses::View> views; for (const json& v : op["views"]) views.push_back(viewOf(v));
        const bool settled = !(op.contains("settled") && op["settled"] == false);
        bool changed = false;
        const std::vector<std::string> resume = ps.step(views, op["now"].get<double>(), [settled](const std::string&) { return settled; }, changed);
        res = { { "resume", resume }, { "changed", changed }, { "seen", ps.seen }, { "cleared", ps.cleared } };
      }
      check(tag + " answer", res == row["res"], res.dump() + "  want " + row["res"].dump());
      for (const json& idj : run["ids"]) {
        const std::string id = idj.get<std::string>();
        const json got = { { "view", ps.view(id) }, { "saved", ps.saved(id) }, { "kind", ps.kindOf(id) }, { "canResume", ps.canResume(id) }, { "talking", ps.talking(id) } };
        check(tag + " tile " + id, got == row["tiles"][id], got.dump() + "  want " + row["tiles"][id].dump());
      }
    }
  }
}
