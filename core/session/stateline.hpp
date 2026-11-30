// core/session/stateline.hpp — lib/stateline.js, ported: the one line under a sidebar tile's name that says where the
// conversation stands (Alex's, from the Mac branch; 2026-11-30 into all three decks, behind settings.stateLine).
// Read off the last answer, in this order:
//   1. a DECIDE: section that asks something      -> "needs you"
//   2. a WAITING: section                          -> what the session is waiting on
//   3. Claude Code's recap (system away_summary)   -> the summary it writes when you step away
//   4. the last paragraph of the last answer       -> mid-turn, what the session is doing now
// Strings are UTF-8 with the JavaScript's meaning (its emoji patterns carry the u flag: code points, never halves).
// Tested against the JS's own answers: core/test/session/gen-stateline.js -> core/test/fixtures/session/stateline.json.
#pragma once
#include "../third_party/nlohmann/json.hpp"
#include <map>
#include <optional>
#include <string>

namespace deck { namespace session {

// plain(s): no markdown links, bold, code ticks or leading list marks, no house-format emoji; one line, trimmed
std::string statePlain(const std::string& s);
// sections(text): { DONE, WAITING, DECIDE } with whatever was found (the last non-empty occurrence of each), plain
std::map<std::string, std::string> stateSections(const std::string& text);
// stateLine(lastText, recap): { text, needsYou, from } or null (from: decide | waiting | recap | latest)
nlohmann::json stateLine(const std::optional<std::string>& lastText, const std::optional<std::string>& recap);

}}  // namespace deck::session
