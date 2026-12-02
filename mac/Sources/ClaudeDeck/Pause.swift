// mac/Sources/ClaudeDeck/Pause.swift — Pause / Resume / Pause until restart: what the tile menu, the palette and the
// tile's second line say and send. The deck side is the shared core's (core/deck/pause.hpp, deck_more.cpp
// D::pauseTile / resumeTile / pauseAll / resumeAll), so everything here is words plus a `conn.call(...)` by name.
// UNBUILT, UNTESTED on a Mac (written on Windows; the CI's `swift build` compiles it).
// JS mirrored: renderer/js/30-tiles.js PAUSE_KINDS / pauseWords / pauseTipOf / pauseItems, 88-palette.js (the deck rows).
// Windows counterpart: windows/src/app.cpp pauseKindRows / pauseItems, ui.hpp pauseWords.
//
// The four reasons (lib/pause.js KINDS, 2026-12-01): each has its own PAUSE and RESUME prompt (the core holds the texts).
// Resume is there for a tile that is NOT paused too: the deck queues the RESUME and types it when the turn ends.
import Foundation

enum Pause {
  /// label: the Pause submenu's row; resume: the Resume submenu's; why: the palette's ("Pause session: PC restart");
  /// after: the palette's Resume rows ("Resume session: after a PC restart"); forWhat: the tooltip's
  struct Kind { let kind, label, resume, why, after, forWhat: String }
  static let kinds: [Kind] = [
    Kind(kind: "deck", label: "Deck restart", resume: "After a deck restart", why: "deck restart", after: "after a deck restart", forWhat: "a deck restart"),
    Kind(kind: "pc", label: "PC restart", resume: "After a PC restart", why: "PC restart", after: "after a PC restart", forWhat: "a PC restart"),
    Kind(kind: "account", label: "Account switch", resume: "After an account switch", why: "account switch", after: "after an account switch", forWhat: "an account switch"),
    Kind(kind: "wifi", label: "Wi-Fi drop", resume: "After a Wi-Fi drop", why: "Wi-Fi drop", after: "after a Wi-Fi drop", forWhat: "a Wi-Fi drop"),
  ]
  /// "until restart" makes sense only for these two
  static var restarts: [Kind] { kinds.filter { $0.kind == "deck" || $0.kind == "pc" } }
  static func kind(_ k: String) -> Kind { kinds.first { $0.kind == k } ?? kinds[0] }

  /// One row of a submenu: the call it makes (`fn` with `args`), and the tick (Resume: what the tile was paused for)
  struct Sub { let label, palette, fn: String; let args: [Any]; let checked: Bool }
  /// Pause / Pause until restart / Resume: the tile menu shows `sub` as a submenu, the palette one row per Sub
  /// ("<palette>: <sub.palette>")
  struct Item { let label, palette, hint: String; let sub: [Sub] }

  /// 30-tiles.js pauseWords: the tile's pause as its second line says it, "" when it has none. "‖ pausing" / "‖ paused",
  /// ", resume queued" / " until restart", "resuming", or "resume queued" (Resume picked on a tile that was not paused).
  /// The mark stays until the session gets another prompt (lib/pause.js).
  static func words(_ t: Tile) -> String {
    guard !t.exited, let p = t.pause else { return "" }
    let st = p.str("state")
    if st == "resuming" { return "resuming" }
    if p.str("by") == "resume" { return "resume queued" }
    return "\u{2016} " + (p.bool("want") ? "\(st), resume queued" : p.bool("untilRestart") ? "\(st) until restart" : st)
  }
  /// 30-tiles.js pauseTipOf: what the mark means (the tile's tooltip)
  static func tip(_ t: Tile) -> String {
    guard let p = t.pause, p.str("state") != "resuming" else { return "the deck typed RESUME; plain again once that turn ends" }
    let why = kind(p.str("kind")).forWhat
    if p.str("by") == "resume" { return "Resume picked (not paused): the RESUME for \(why) goes when its turn ends" }
    return (p.str("by") == "prompt" ? "a PAUSE prompt was sent to this session" : "paused by the deck for \(why)") + "; the mark goes with the next prompt it gets (RESUME or any other)"
  }

  private static func awake(_ t: Tile) -> Bool { t.status != "asleep" && t.status != "off" && !t.asleep }

  /// 30-tiles.js pauseItems: Pause and Pause until restart on a running session that is not paused; Resume on any Claude
  /// session (paused or not) unless a RESUME is already on its way
  static func items(_ t: Tile) -> [Item] {
    guard t.kind == "claude", !t.exited else { return [] }
    var out: [Item] = []
    let p = t.pause, ps = p?.str("state") ?? ""
    if awake(t) && (p == nil || ps == "resuming") {
      out.append(Item(label: "Pause", palette: "Pause session", hint: "Esc, then the PAUSE prompt",
        sub: kinds.map { k in Sub(label: k.label, palette: k.why, fn: "pauseTile", args: [t.id, ["kind": k.kind]], checked: false) }))
      out.append(Item(label: "Pause until restart", palette: "Pause session until restart", hint: "resumed by itself at the next deck start",
        sub: restarts.map { k in Sub(label: k.label, palette: k.why, fn: "pauseTile", args: [t.id, ["untilRestart": true, "kind": k.kind] as [String: Any]], checked: false) }))
    }
    let paused = p != nil && (ps == "pausing" || ps == "paused") && p?.str("by") != "resume"
    let onItsWay = p != nil && (ps == "resuming" || (p?.bool("want") ?? false))
    if !onItsWay {
      let was = kind(p?.str("kind") ?? "").kind
      out.append(Item(label: "Resume", palette: "Resume session", hint: paused ? "when its turn ends" : "not paused: the RESUME prompt when its turn ends",
        sub: kinds.map { k in Sub(label: k.resume, palette: k.after, fn: "resumeTile", args: [t.id, ["kind": k.kind]], checked: paused && was == k.kind) }))
    }
    return out
  }

  /// One row of the palette's Deck section (88-palette.js): Pause every session (per reason), Pause every session until
  /// restart (the two restarts), Resume every paused session (each its own reason), Resume every session (paused or
  /// not; an asleep one is left asleep)
  struct DeckRow { let title, hint, fn: String; let args: [Any] }
  static func deckRows(_ tiles: [Tile]) -> [DeckRow] {
    var canPause = false, canResumeAny = false, paused = 0
    for t in tiles where t.kind == "claude" && !t.exited {
      let p = t.pause, ps = p?.str("state") ?? "", want = p?.bool("want") ?? false
      if awake(t) && (p == nil || ps == "resuming") { canPause = true }
      if (ps == "pausing" || ps == "paused") && !want { paused += 1 }
      if awake(t) && !(ps == "resuming" || want) { canResumeAny = true }
    }
    var rows: [DeckRow] = []
    if canPause {
      for k in kinds { rows.append(DeckRow(title: "Pause every session: \(k.why)", hint: "Esc, then the PAUSE prompt, in each", fn: "pauseAll", args: [["kind": k.kind]])) }
      for k in restarts { rows.append(DeckRow(title: "Pause every session until restart: \(k.why)", hint: "each resumed by itself at the next deck start", fn: "pauseAll", args: [["untilRestart": true, "kind": k.kind] as [String: Any]])) }
    }
    if paused > 0 { rows.append(DeckRow(title: "Resume every paused session (\(paused))", hint: "each when its turn ends, for what it was paused for", fn: "resumeAll", args: [[String: Any]()])) }
    if canResumeAny {
      for k in kinds { rows.append(DeckRow(title: "Resume every session: \(k.after)", hint: "each running session, paused or not, when its turn ends", fn: "resumeAll", args: [["all": true, "kind": k.kind] as [String: Any]])) }
    }
    return rows
  }
}
