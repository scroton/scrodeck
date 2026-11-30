// core/test/deck/diverge_test.cpp - core/deck/diverge.cpp against what the REAL lib/diverge.js answered:
// core/test/fixtures/deck/diverge.json, written by core/test/deck/gen-diverge.js. The two session files of each
// compare row are loaded into fake::MemFiles.
#include "t.hpp"
#include "fakes.hpp"
#include "../../deck/diverge.hpp"

void testDiverge(const std::string& fixtures);

void testDiverge(const std::string& fixtures) {
  if (!want("diverge")) return;
  namespace dv = deck::core::diverge;
  const json f = loadFixture(fixtures, "diverge");
  const std::string sid = f["sid"].get<std::string>();

  { int i = 0;
    for (const json& c : f["refusals"]) {
      const std::string text = c["text"].get<std::string>();
      const std::string tag = "diverge refusal #" + std::to_string(i++);
      check(tag + " diverged?", dv::refusedAsDiverged(text) == c["diverged"].get<bool>());
      const json got = dv::refusalLasts(text);
      check(tag + " last-active stamps", got == c["lasts"], got.dump() + "  want " + c["lasts"].dump());
    } }

  for (const json& c : f["compares"]) {
    fake::MemFiles files;
    const std::string sf = "C:\\s\\projects\\C--x\\" + sid + ".jsonl", tf = "C:\\t\\projects\\C--x\\" + sid + ".jsonl";
    files.put(sf, c["srcText"].get<std::string>()); files.put(tf, c["tgtText"].get<std::string>());
    check("diverge findSession: " + str(c["name"]), dv::findSession(files, "C:\\s", sid) == sf && dv::findSession(files, "C:\\none", sid).empty());
    const json got = dv::compare(files, sf, tf);
    json trimmed = got;
    for (const char* w : { "source", "target" }) trimmed[w].erase("file");
    check("diverge compare: " + str(c["name"]), trimmed == c["out"], trimmed.dump() + "  want " + c["out"].dump());
  }
  { fake::MemFiles files; files.put("C:\\s\\a.jsonl", "{}");
    check("diverge compare: an unreadable copy is null", dv::compare(files, "C:\\s\\a.jsonl", "C:\\s\\missing.jsonl").is_null()); }

  for (const json& c : f["stamps"]) {
    const double ms = c["ms"].get<double>();
    check("diverge stamp " + c["stamp"].get<std::string>(), dv::stamp(ms) == c["stamp"].get<std::string>(), dv::stamp(ms));
    const std::string file = "C:\\a\\b\\" + sid + ".jsonl";
    check("diverge backupName " + c["stamp"].get<std::string>(), dv::backupName(file, ms) == c["name"].get<std::string>(), dv::backupName(file, ms));
  }
  { fake::MemFiles files; const std::string file = "C:\\a\\x.jsonl"; files.put(file, "data");
    const std::string b1 = dv::backUp(files, file, 1795810253000.0), b2 = dv::backUp(files, file, 1795810253000.0);
    check("diverge backUp: a copy next to the file, named <file>.superseded-<stamp>", b1 == file + ".superseded-20261127T201053Z" && files.get(b1) == "data" && files.has(file), b1);
    check("diverge backUp: a second backup in the same second does not overwrite the first", b2 == b1 + "-1" && files.has(b1) && files.has(b2), b2);
    check("diverge backUp: a missing file gives \"\"", dv::backUp(files, "C:\\a\\none.jsonl", 0).empty()); }

  for (const json& c : f["sizes"]) check("diverge sizeWords " + c["n"].dump(), dv::sizeWords(c["n"].get<double>()) == c["out"].get<std::string>(), dv::sizeWords(c["n"].get<double>()));
  for (const json& c : f["lasts"]) check("diverge lastWords " + c["v"].dump(), dv::lastWords(c["v"]) == c["out"].get<std::string>(), dv::lastWords(c["v"]));

  for (const json& c : f["strips"]) {
    json cmp = c["cmp"];
    if (cmp.is_object()) for (const char* w : { "source", "target" }) cmp[w]["file"] = "x";
    const json& o = c["out"];
    const json got = dv::stripView(sid, o["source"]["account"].get<std::string>(), o["source"]["label"].get<std::string>() == o["source"]["account"].get<std::string>() ? "" : o["source"]["label"].get<std::string>(),
                                    o["target"]["account"].get<std::string>(), o["target"]["label"].get<std::string>(), cmp, c["lasts"]);
    check("diverge stripView: " + str(c["name"]), got == o, got.dump() + "\n  want " + o.dump());
  }
}
