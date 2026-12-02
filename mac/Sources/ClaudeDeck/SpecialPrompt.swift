// mac/Sources/ClaudeDeck/SpecialPrompt.swift — the Special prompt form: one message plus a KIND (next turn, at a time,
// recurring, triggered). The deck holds it and types it into the session when the condition is met, the way a person
// would, and only when the session is idle at its prompt (R17). The holding is the shared core's (core/deck/held.hpp,
// `holdAdd`); this is the form. UNBUILT, UNTESTED on a Mac (written on Windows; the CI's `swift build` compiles it).
// JS mirrored: renderer/js/30-tiles.js renderHoldForm (the form sits in the tile there; a Mac tile is drawn, not a view,
// so here it opens over the window like the palette and names its session). Windows counterpart: windows/src/app.cpp
// openHoldForm / holdClick, ui.hpp HoldForm.
//
// Esc closes it (DeckWindowController.areaWindowKey; the text boxes' own Esc below), Cmd+Return adds.
import AppKit

final class SpecialPromptPanel: NSObject, DeckPanel, NSTextViewDelegate, NSTextFieldDelegate, NSComboBoxDelegate {
  let view: NSView = NSView()
  private let ctx: DeckPanelContext
  let tileId: String                                          // its session (the window closes the form when it goes)
  private var kind = "next"
  private static let kinds: [(String, String)] = [("next", "Next turn"), ("timed", "At a time"), ("recurring", "Recurring"), ("triggered", "Triggered")]
  private static let notes: [String: String] = [
    "next": "Sent as soon as this session finishes its current turn and is idle at its prompt.",
    "timed": "Held on the desktop and typed in at the time you set; if the session is busy then, as soon as it is idle afterward.",
    "recurring": "While the deck is running and the time of day is in the window, sent every N minutes.",
    "triggered": "Sent when the named trigger goes true \u{2014} a Claude session can raise it with the deck-triggers skill.",
  ]
  private let tabs = NSSegmentedControl(labels: SpecialPromptPanel.kinds.map { $0.1 }, trackingMode: .selectOne, target: nil, action: nil)
  private let note = NSTextField(wrappingLabelWithString: "")
  private let textScroll = NSTextView.scrollableTextView()
  private var text: NSTextView { textScroll.documentView as! NSTextView }
  private var panes: [String: NSView] = [:]
  private let time = NSDatePicker()
  private var picks: [(label: String, ms: Double)] = []
  private let every = NSTextField(string: "30")
  private let from = NSDatePicker(), to = NSDatePicker()
  private let trig = NSComboBox()
  private let err = NSTextField(labelWithString: "")
  private var wrapping: [NSTextField] = []                   // the notes: their width is set with the panel's (a hidden pane is detached,
                                                             // so a constraint to the stack would not survive it)

  init(context: DeckPanelContext, tile: Tile) {
    ctx = context; tileId = tile.id
    super.init()
    view.wantsLayer = true
    view.layer?.backgroundColor = Theme.menuBg.cgColor; view.layer?.borderColor = Theme.menuBorder.cgColor; view.layer?.borderWidth = 1
    view.shadow = { let s = NSShadow(); s.shadowColor = NSColor.black.withAlphaComponent(0.66); s.shadowBlurRadius = 24; s.shadowOffset = NSSize(width: 0, height: -8); return s }()

    let head = NSTextField(labelWithString: "Special prompt for \(tile.displayTitle)")
    head.font = NSFont.systemFont(ofSize: 13, weight: .semibold); head.textColor = Theme.fg; head.lineBreakMode = .byTruncatingTail
    tabs.target = self; tabs.action = #selector(kindPicked); tabs.selectedSegment = 0
    note.font = Theme.subFont; note.textColor = Theme.fgDim

    text.isRichText = false; text.font = NSFont.systemFont(ofSize: 13); text.textColor = Theme.fg; text.backgroundColor = Theme.box
    text.insertionPointColor = Theme.fg; text.isContinuousSpellCheckingEnabled = false; text.isAutomaticQuoteSubstitutionEnabled = false
    text.isAutomaticDashSubstitutionEnabled = false; text.isAutomaticTextReplacementEnabled = false; text.allowsUndo = true; text.delegate = self
    textScroll.borderType = .bezelBorder; textScroll.hasVerticalScroller = true
    textScroll.heightAnchor.constraint(equalToConstant: 64).isActive = true    // rows = 3

    // At a time: a date and time, with the account's reset times + 5 minutes and "in 1 h" as picks
    let now = Date().timeIntervalSince1970 * 1000, after = 5.0 * 60 * 1000
    let u = context.meta.usage.obj(tile.account)
    func addPick(_ label: String, _ v: Any?) { if let ms = SpecialPromptPanel.ms(v), ms > now { picks.append((label, ms + after)) } }
    addPick("session reset +5m", u.obj("session")["resetsAt"])
    addPick("week reset +5m", u.obj("week")["resetsAt"])
    for sc in u.arr("scoped").compactMap({ $0 as? JSONObject }) { addPick("\(sc.str("model").isEmpty ? "model" : sc.str("model")) reset +5m", sc["resetsAt"]) }
    picks.append(("in 1 h", now + 3600 * 1000))
    time.datePickerStyle = .textFieldAndStepper; time.datePickerElements = [.yearMonthDay, .hourMinute]
    time.dateValue = SpecialPromptPanel.minute(picks[0].ms)
    var timed: [NSView] = [time]
    var line: [NSView] = []
    for (i, pk) in picks.enumerated() {                                        // two picks a line
      let b = NSButton(title: "\(pk.label) \(Held.time(ms: pk.ms))", target: self, action: #selector(pickTime(_:))); b.tag = i; b.controlSize = .small; b.bezelStyle = .rounded
      line.append(b)
      if line.count == 2 || i == picks.count - 1 { timed.append(SpecialPromptPanel.row(line)); line = [] }
    }
    panes["timed"] = SpecialPromptPanel.column(timed)

    // Recurring: every N minutes between two times of day
    every.alignment = .right; every.widthAnchor.constraint(equalToConstant: 52).isActive = true; every.delegate = self
    for (p, hm) in [(from, 9 * 60), (to, 17 * 60)] {
      p.datePickerStyle = .textFieldAndStepper; p.datePickerElements = [.hourMinute]
      p.dateValue = Calendar.current.date(bySettingHour: hm / 60, minute: hm % 60, second: 0, of: Date()) ?? Date()
    }
    panes["recurring"] = SpecialPromptPanel.row([SpecialPromptPanel.label("every"), every, SpecialPromptPanel.label("min, between"), from, SpecialPromptPanel.label("and"), to])

    // Triggered: a trigger's name; the ones the deck knows are listed, a new name is created (off)
    trig.placeholderString = "trigger name"; trig.completes = true; trig.delegate = self
    trig.addItems(withObjectValues: context.meta.triggers.map { $0.str("name") }.filter { !$0.isEmpty })
    trig.widthAnchor.constraint(equalToConstant: 240).isActive = true
    let trigHint = NSTextField(wrappingLabelWithString: "Sent when this trigger turns on. Adding the prompt does not turn it on: a Claude session does, with the deck-triggers skill. Pick one the deck knows, or type a new name (the deck creates it, off).")
    trigHint.font = Theme.subFont; trigHint.textColor = Theme.fgDim
    panes["triggered"] = SpecialPromptPanel.column([SpecialPromptPanel.row([SpecialPromptPanel.label("trigger"), trig]), trigHint])
    wrapping = [note, trigHint]

    let add = NSButton(title: "add", target: self, action: #selector(addPrompt)); add.bezelStyle = .rounded   // Cmd+Return: handleKey
    let cancel = NSButton(title: "cancel", target: self, action: #selector(cancelForm)); cancel.bezelStyle = .rounded
    err.font = Theme.subFont; err.textColor = Theme.danger; err.lineBreakMode = .byTruncatingTail
    err.setContentCompressionResistancePriority(.defaultLow, for: .horizontal)

    var parts: [NSView] = [head, tabs, note, textScroll]
    for (k, _) in SpecialPromptPanel.kinds { if let p = panes[k] { parts.append(p) } }
    let stack = SpecialPromptPanel.column(parts, spacing: 8)
    let buttons = SpecialPromptPanel.row([add, cancel, err])
    for v in [stack, buttons] { v.translatesAutoresizingMaskIntoConstraints = false; view.addSubview(v) }
    NSLayoutConstraint.activate([
      stack.topAnchor.constraint(equalTo: view.topAnchor, constant: 10), stack.leadingAnchor.constraint(equalTo: view.leadingAnchor, constant: 10),
      stack.trailingAnchor.constraint(equalTo: view.trailingAnchor, constant: -10),
      textScroll.widthAnchor.constraint(equalTo: stack.widthAnchor),
      buttons.leadingAnchor.constraint(equalTo: view.leadingAnchor, constant: 10), buttons.trailingAnchor.constraint(lessThanOrEqualTo: view.trailingAnchor, constant: -10),
      buttons.bottomAnchor.constraint(equalTo: view.bottomAnchor, constant: -10),
      buttons.topAnchor.constraint(greaterThanOrEqualTo: stack.bottomAnchor, constant: 8),
    ])
    select("next")
  }

  // ---- DeckPanel
  func preferredFrame(in b: CGRect) -> CGRect {            // the palette's place; tall enough for the "At a time" picks
    let w = min(560, b.width - 40), h = min(CGFloat(330 + 28 * ((picks.count + 1) / 2)), b.height - 80)
    for l in wrapping { l.preferredMaxLayoutWidth = w - 20 }
    return CGRect(x: (b.width - w) / 2, y: b.height - h - 60, width: w, height: h)
  }
  func opened(in window: NSWindow) { window.makeFirstResponder(text) }
  /// Cmd+Return adds (the app's key monitor hands the window's Cmd keys here first); Esc is the window's
  func handleKey(_ event: NSEvent) -> Bool {
    if event.modifierFlags.contains(.command), event.keyCode == 36 || event.keyCode == 76 { addPrompt(); return true }
    return false
  }

  // ---- the form
  private func select(_ k: String) {
    kind = k
    for (key, p) in panes { p.isHidden = key != k }
    note.stringValue = SpecialPromptPanel.notes[k] ?? ""
    if let i = SpecialPromptPanel.kinds.firstIndex(where: { $0.0 == k }) { tabs.selectedSegment = i }
  }
  @objc private func kindPicked() { let i = tabs.selectedSegment; if i >= 0 && i < SpecialPromptPanel.kinds.count { select(SpecialPromptPanel.kinds[i].0) } }
  @objc private func pickTime(_ b: NSButton) { if b.tag >= 0 && b.tag < picks.count { time.dateValue = SpecialPromptPanel.minute(picks[b.tag].ms) } }
  @objc private func cancelForm() { ctx.controller?.closePanel() }
  @objc private func addPrompt() {
    err.stringValue = ""
    let body = text.string
    if body.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty { err.stringValue = "nothing to send"; return }
    var spec: [String: Any] = ["kind": kind, "text": body]
    switch kind {
    case "timed":                                             // to the minute, as the <input type="datetime-local"> holds it
      let at = (time.dateValue.timeIntervalSince1970 / 60).rounded(.down) * 60 * 1000
      if !(at > Date().timeIntervalSince1970 * 1000) { err.stringValue = "that time has passed"; return }
      spec["at"] = Int64(at)
    case "recurring":                                         // `+every.value`: not a number is 0, and the deck says why
      let n = Double(every.stringValue.trimmingCharacters(in: .whitespaces)) ?? 0
      spec["everyMin"] = n == n.rounded() && abs(n) < 1e15 ? Int64(n) as Any : n as Any
      spec["startMin"] = SpecialPromptPanel.minutes(from.dateValue); spec["endMin"] = SpecialPromptPanel.minutes(to.dateValue)
    case "triggered":
      let name = trig.stringValue.trimmingCharacters(in: .whitespacesAndNewlines)
      if name.isEmpty { err.stringValue = "name a trigger"; return }
      spec["trigger"] = name
    default: break
    }
    ctx.conn.call("holdAdd", [tileId, spec]) { [weak self] r in
      switch r {
      case .success: self?.ctx.controller?.closePanel()
      case .failure(let e): self?.err.stringValue = e.message      // the deck's words ("too long (...)", "only a Claude session ...")
      }
    }
  }

  // Esc in a text box closes the form (an NSTextView's own Esc would open the completion list)
  func textView(_ textView: NSTextView, doCommandBy selector: Selector) -> Bool {
    if selector == #selector(NSResponder.cancelOperation(_:)) { cancelForm(); return true }
    return false
  }
  func control(_ control: NSControl, textView: NSTextView, doCommandBy selector: Selector) -> Bool {
    if selector == #selector(NSResponder.cancelOperation(_:)) { cancelForm(); return true }
    return false
  }

  // ---- helpers
  private static func label(_ s: String) -> NSTextField { let l = NSTextField(labelWithString: s); l.font = Theme.subFont; l.textColor = Theme.fgDim; return l }
  private static func row(_ views: [NSView]) -> NSStackView {
    let s = NSStackView(views: views); s.orientation = .horizontal; s.alignment = .centerY; s.spacing = 6; s.detachesHiddenViews = true; return s
  }
  private static func column(_ views: [NSView], spacing: CGFloat = 6) -> NSStackView {
    let s = NSStackView(views: views); s.orientation = .vertical; s.alignment = .leading; s.spacing = spacing; s.detachesHiddenViews = true; return s
  }
  /// a reset time from the usage block: an ISO string (Date.parse) — a number is taken as ms
  private static func ms(_ v: Any?) -> Double? {
    if let n = v as? NSNumber { return n.doubleValue }
    guard let s = v as? String, !s.isEmpty else { return nil }
    let f = ISO8601DateFormatter()
    f.formatOptions = [.withInternetDateTime, .withFractionalSeconds]
    if let d = f.date(from: s) { return d.timeIntervalSince1970 * 1000 }
    f.formatOptions = [.withInternetDateTime]
    return f.date(from: s).map { $0.timeIntervalSince1970 * 1000 }
  }
  private static func minute(_ ms: Double) -> Date { Date(timeIntervalSince1970: (ms / 60000).rounded(.down) * 60) }
  /// 30-tiles.js minutesOf: the time of day in minutes
  private static func minutes(_ d: Date) -> Int { let c = Calendar.current.dateComponents([.hour, .minute], from: d); return (c.hour ?? 0) * 60 + (c.minute ?? 0) }
}
