// core/test/deck/tilemodel_test.cpp - core/deck/tilemodel.cpp against what the REAL lib/tilemodel.js answered:
// core/test/fixtures/deck/tilemodel.json, written by core/test/deck/gen-tilemodel.js.
#include "t.hpp"
#include "../../deck/tilemodel.hpp"

void testTileModelRules(const std::string& fixtures);

void testTileModelRules(const std::string& fixtures) {
  if (!want("tilemodel")) return;
  using namespace deck::core;
  const json f = loadFixture(fixtures, "tilemodel");
  const double now = f["now"].get<double>();
  { const auto& m = tileModels(); bool ok = m.size() == f["models"].size();
    for (size_t i = 0; ok && i < m.size(); i++) ok = json(m[i].id) == f["models"][i]["id"] && json(m[i].name) == f["models"][i]["name"] && json(m[i].alias) == f["models"][i]["alias"];
    check("tilemodel MODELS", ok); }
  check("tilemodel EFFORTS", json(tileEfforts()) == f["efforts"]);
  auto word = [](Clean k, const std::string& v) { return k == Clean::Unknown ? json("unknown") : k == Clean::Default ? json() : json(v); };
  for (size_t i = 0; i < f["model"].size(); i++) { std::string o; const Clean k = cleanModel(f["model"][i]["v"], o); const json got = word(k, o);
    check("tilemodel cleanModel " + f["model"][i]["v"].dump(), got == f["model"][i]["out"], got.dump()); }
  for (size_t i = 0; i < f["effort"].size(); i++) { std::string o; const Clean k = cleanEffort(f["effort"][i]["v"], o); const json got = word(k, o);
    check("tilemodel cleanEffort " + f["effort"][i]["v"].dump(), got == f["effort"][i]["out"], got.dump()); }
  { int i = 0; for (const json& c : f["plan"]) {
      const std::string m = c["cur"].contains("model") ? c["cur"]["model"].get<std::string>() : "", e = c["cur"].contains("effort") ? c["cur"]["effort"].get<std::string>() : "";
      json got = tileModelPlan(m, e, c["change"]);
      // the JS answers null for "the default"; the C++ says ""
      if (got.contains("model")) { if (got["model"] == "") got["model"] = nullptr; if (got["effort"] == "") got["effort"] = nullptr; }
      check("tilemodel plan #" + std::to_string(i++) + " " + c["cur"].dump() + " <- " + c["change"].dump(), got == c["out"], got.dump() + "  want " + c["out"].dump()); } }
  { int i = 0; for (const json& c : f["step"]) {
      std::vector<std::string> pend; for (const json& p : c["pending"]) pend.push_back(p.get<std::string>());
      const json got = tileModelStep(pend, c["views"], c["now"].get<double>());
      check("tilemodel step #" + std::to_string(i++), got == c["out"], got.dump() + "  want " + c["out"].dump()); } }
  { int i = 0; for (const json& c : f["requests"]) {
      json got = tileModelCheckRequest(c["raw"], c["id"].get<std::string>(), c["now"].get<double>());
      if (got.contains("req") && got["req"]["change"].is_object()) {   // the JS keeps the value as asked; so does the C++
      }
      check("tilemodel checkRequest #" + std::to_string(i++) + " " + c["raw"].dump().substr(0, 70), got == c["out"], got.dump() + "  want " + c["out"].dump()); } }
  for (const json& c : f["ids"]) check("tilemodel ID_RE " + c["id"].dump(), tileModelIdOk(c["id"].get<std::string>()) == c["ok"].get<bool>());
  (void)now;
}
