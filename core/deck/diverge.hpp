// core/deck/diverge.hpp - lib/diverge.js, ported: A MOVE REFUSED AS DIVERGED (2026-11-27).
//
// userswitch refuses to move a session when the target account already holds a copy with entries the source lacks
// ("<sid> already exists under <acct> and has DIVERGED from the source", exit 1). The tile used to stay dead on
// "exit code 1"; now it restarts on the SOURCE account and shows both copies in a strip with three buttons (Move
// anyway = the same move with --force, userswitch backs the target up; Use the target's copy = the source copy is
// backed up first, then the target's resumes as it is; Stay on the source). This file is the rules, over one seam
// (Files); the deck wires them (deck_more.cpp recoverRefusedMove / divergedChoice).
//
// The two copies are compared by their entry uuids exactly as userswitch does (every `"uuid":"<id>"`); a backup is
// <file>.superseded-<UTC stamp>, the name userswitch uses. Checked against the REAL lib/diverge.js
// (core/test/deck/gen-diverge.js -> core/test/fixtures/deck/diverge.json).
#pragma once
#include "seams.hpp"
#include <string>

namespace deck { namespace core { namespace diverge {

bool refusedAsDiverged(const std::string& text);                 // userswitch's output says DIVERGED
// the two "last active" stamps the refusal printed: { target, source }, each a string or null
json refusalLasts(const std::string& text);
std::string plain(const std::string& text);                      // without colour codes and \r
std::string findSession(Files& files, const std::string& configDir, const std::string& sid);   // projects/<slug>/<sid>.jsonl, "" = none
// { source: { file, size, last, only }, target: { ... }, shared } or null when a copy cannot be read
json compare(Files& files, const std::string& sourceFile, const std::string& targetFile);
std::string stamp(double ms);                                    // 20261127T201053Z
std::string backupName(const std::string& file, double ms);      // <file>.superseded-<stamp>
// copy next to the file under that name (a counter when the name exists); "" when the copy failed
std::string backUp(Files& files, const std::string& file, double ms);
std::string sizeWords(double n);
std::string lastWords(const json& iso);                          // "2026-11-23 17:46 UTC" | "unknown"
// the strip's data (stripView): { sid, shared, source: {...}, target: {...} }
json stripView(const std::string& sid, const std::string& srcId, const std::string& srcLabel,
               const std::string& tgtId, const std::string& tgtLabel, const json& cmp, const json& lasts);

}}}  // namespace deck::core::diverge
