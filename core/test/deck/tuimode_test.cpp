// core/test/deck/tuimode_test.cpp - core/deck/rules.cpp tuiFullscreen against what the REAL lib/tuimode.js answered:
// core/test/fixtures/deck/tuimode.json, written by core/test/deck/gen-tuimode.js. The launch that uses it is checked
// in deck_scenarios.cpp ("fullscreen tui").
#include "t.hpp"
#include "../../deck/rules.hpp"

void testTuiMode(const std::string& fixtures);

void testTuiMode(const std::string& fixtures) {
  if (!want("tuimode")) return;
  using namespace deck::core;
  const json f = loadFixture(fixtures, "tuimode");
  check("tuimode: the variable is lib/tuimode.js ENV", std::string(kTuiFullscreenEnv) == f["env"].get<std::string>(), kTuiFullscreenEnv);
  int i = 0;
  for (const json& r : f["rows"]) {
    const std::string text = r["text"].get<std::string>();
    const bool want = r["fullscreen"].get<bool>();
    check("tuimode #" + std::to_string(i++) + " " + json(text.substr(0, 40)).dump() + " -> " + (want ? "fullscreen" : "not"), tuiFullscreen(text) == want);
  }
}
