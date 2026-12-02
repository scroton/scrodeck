// mac/Sources/ClaudeDeck/Prompts.swift — the rest of the tile menu's Prompts submenu: the auditors and their children,
// and the words of the tile's held rows (special prompts waiting on it, and a child's files from its auditor).
// The deck side is the shared core's (core/deck/auditors.hpp, deliveries, held.hpp; deck_more.cpp D::makeAuditor /
// setAuditorChild / unchildTile / unmakeAuditor / auditorSend / auditorDrop, holdAdd / holdRemove), so everything here
// is words plus a `conn.call(...)` by name. UNBUILT, UNTESTED on a Mac (written on Windows; the CI's `swift build`
// compiles it).
// JS mirrored: renderer/js/30-tiles.js auditorItems / nextAuditorString / renderHeld / heldWhen / fmtHeldTime /
// auditorMailRow; 35-groups.js openTileMenu; 88-palette.js (the flat rows).
// Windows counterpart: windows/src/app.cpp auditorItems / nextAuditorString, sidebar.cpp (the held rows).
import Foundation

enum Auditors {
  /// One row of "Set as child of…": an auditor; the tick = the tile's auditor now
  struct Sub { let label: String; let fn: String; let args: [Any]; let checked: Bool }
  /// What a row does: a deck call by name; ask for the auditor's name first (Make / Rename: then `makeAuditor [id,
  /// name]`; `initial` fills the box); or a submenu (the tile menu's "Set as child of…")
  enum Act { case call(String, [Any]); case name(tileId: String, initial: String); case sub([Sub]) }
  struct Item { let label, hint: String; let act: Act }

  /// 30-tiles.js nextAuditorString: "auditor <k>", the smallest k no auditor has (lib/auditors.js nextString)
  static func next(_ tiles: [Tile]) -> String {
    let used = Set(tiles.compactMap { $0.auditor?.str("string").lowercased() })
    var k = 1
    while used.contains("auditor \(k)") { k += 1 }
    return "auditor \(k)"
  }

  /// 30-tiles.js auditorItems: an auditor can be renamed or un-made; any other Claude session can be made an auditor
  /// (unless it is a child), set as the child of another auditor, un-childed, and sent its auditor's files waiting for
  /// Send. `flat` (the palette): one "Set as child of <auditor>" row per auditor instead of a submenu.
  static func items(_ t: Tile, _ tiles: [Tile], flat: Bool) -> [Item] {
    guard t.kind == "claude", !t.exited else { return [] }
    if let a = t.auditor {
      let n = a.arr("children").count
      return [
        Item(label: "Rename auditor\u{2026}", hint: "its children are renamed with it", act: .name(tileId: t.id, initial: a.str("string"))),
        Item(label: "Un-make auditor (\(n) \(n == 1 ? "child" : "children"))", hint: "its children end with it", act: .call("unmakeAuditor", [t.id])),
      ]
    }
    var out: [Item] = []
    let auds = tiles.filter { $0.auditor != nil && $0.id != t.id && !$0.exited }
    let parent = t.child?.str("parent") ?? ""
    if t.child == nil { out.append(Item(label: "Make auditor\u{2026}", hint: "the deck types the AUDITOR prompt into it", act: .name(tileId: t.id, initial: next(tiles)))) }
    if flat {
      for a in auds where a.id != parent {
        out.append(Item(label: "Set as child of \(a.auditor?.str("string") ?? "")", hint: "the deck tells the auditor; nothing is typed here", act: .call("setAuditorChild", [t.id, a.id])))
      }
    } else if !auds.isEmpty {
      let sub = auds.map { a in Sub(label: a.auditor?.str("string") ?? "", fn: "setAuditorChild", args: [t.id, a.id], checked: a.id == parent) }
      out.append(Item(label: "Set as child of\u{2026}", hint: "the auditors", act: .sub(sub)))
    }
    if let c = t.child {
      out.append(Item(label: "Un-child (child \(c.int("n") ?? 0) of \(c.str("auditorName")))", hint: "the auditor's files no longer reach it", act: .call("unchildTile", [t.id])))
    }
    for m in t.auditorMail where m.str("state") == "hold" {
      out.append(Item(label: "Send \(m.str("name")) from \(m.str("from"))", hint: m.str("firstLine"), act: .call("auditorSend", [m.str("id")])))
    }
    return out
  }
}

/// The tile's held rows (30-tiles.js renderHeld, style.css .held-row): a child's files from its auditor first, then the
/// special prompts waiting on it. Each row: when (blue), the first line, the state (coloured), and its buttons.
enum Held {
  enum Tone { case plain, due, sent, failed }
  enum Button { case remove(String), send(String), drop(String) }   // holdRemove [id] / auditorSend [id] / auditorDrop [id]
  struct Row { let when, whenTip, text, tip, state, stateTip: String; let tone: Tone; let buttons: [Button] }

  static func rows(_ t: Tile, now: Date = Date()) -> [Row] {
    var out: [Row] = []
    for m in t.auditorMail { out.append(mailRow(m, now: now)) }
    for i in t.held {
      let kind = i.str("kind"), st = i.str("state"), note = i.str("note"), text = i.str("text")
      let standing = kind == "recurring" || kind == "triggered"        // these never end: "on" while idle-waiting
      let word = st == "sending" ? "typing" : st == "due" ? "waiting" : st == "sent" ? (note.isEmpty ? "sent" : "typed?") : st == "failed" ? "failed" : standing ? "on" : "held"
      let tone: Tone = st == "due" ? .due : st == "sent" ? .sent : st == "failed" ? .failed : .plain
      var whenTip = "\(kind) prompt"
      if kind == "timed" { whenTip = i.double("at").map(Held.full(ms:)) ?? "" }
      out.append(Row(when: when(i, now: now), whenTip: whenTip, text: String((text.split(separator: "\n", omittingEmptySubsequences: false).first ?? "").prefix(120)),
                     tip: text, state: word, stateTip: note, tone: tone, buttons: [.remove(i.str("id"))]))
    }
    return out
  }

  /// 30-tiles.js auditorMailRow: "from auditor 1, 15:02", its first line, sent / waits for Send / when idle; one waiting
  /// for Send (settings auditorAutoSend off) has Send and a drop cross
  private static func mailRow(_ m: JSONObject, now: Date) -> Row {
    let st = m.str("state"), sentAt = m.double("sentAt")
    let w = sentAt.map { "from \(m.str("from")), \(hhmm(Date(timeIntervalSince1970: $0 / 1000)))" } ?? "from \(m.str("from"))"
    let typed = sentAt.map { ", typed " + Held.full(ms: $0) } ?? ""
    let tip = m.str("name") + typed + ": the deck types it as your own message"
    let first = m.str("firstLine").isEmpty ? m.str("name") : m.str("firstLine")
    let word = st == "sent" ? "sent" : st == "hold" ? "waits for Send" : "when idle"
    return Row(when: w, whenTip: tip, text: first, tip: first, state: word, stateTip: "", tone: st == "sent" ? .sent : .due,
               buttons: st == "hold" ? [.send(m.str("id")), .drop(m.str("id"))] : [])
  }

  /// 30-tiles.js heldWhen: "next turn", "every 30m 09:00–17:00", "⚑ build_ok", or the time (fmtHeldTime)
  static func when(_ i: JSONObject, now: Date) -> String {
    switch i.str("kind") {
    case "next": return "next turn"
    case "recurring":
      let s = i.int("startMin") ?? 0, e = i.int("endMin") ?? 0
      return "every \(i.int("everyMin") ?? 0)m" + (s != e ? " \(clock(s))\u{2013}\(clock(e))" : "")
    case "triggered": return "\u{2691} \(i.str("trigger"))"
    default: return i.double("at").map { time(ms: $0, now: now) } ?? ""
    }
  }
  /// 30-tiles.js fmtHeldTime: "06:30" today, "tomorrow 06:30", "tue 06:30" further out
  static func time(ms: Double, now: Date = Date()) -> String {
    let d = Date(timeIntervalSince1970: ms / 1000), cal = Calendar.current
    if cal.isDate(d, inSameDayAs: now) { return hhmm(d) }
    if let tm = cal.date(byAdding: .day, value: 1, to: now), cal.isDate(d, inSameDayAs: tm) { return "tomorrow \(hhmm(d))" }
    return "\(["sun", "mon", "tue", "wed", "thu", "fri", "sat"][cal.component(.weekday, from: d) - 1]) \(hhmm(d))"
  }
  static func hhmm(_ d: Date) -> String {
    let c = Calendar.current.dateComponents([.hour, .minute], from: d)
    return String(format: "%02d:%02d", c.hour ?? 0, c.minute ?? 0)
  }
  /// minutes of the day -> "HH:MM" (30-tiles.js HHMM)
  static func clock(_ m: Int) -> String { String(format: "%02d:%02d", (m / 60) % 24, m % 60) }
  private static let fullFormat: DateFormatter = { let f = DateFormatter(); f.dateStyle = .short; f.timeStyle = .short; return f }()
  /// the whole local date and time (the JS's toLocaleString in a title)
  static func full(ms: Double) -> String { fullFormat.string(from: Date(timeIntervalSince1970: ms / 1000)) }
}
