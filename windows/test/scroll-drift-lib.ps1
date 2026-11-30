# windows/test/scroll-drift-lib.ps1 — shared by shell.ps1 (local mode) and remote-view.ps1 (a remote of the fake deck):
# the script that checks a view scrolled back keeps the SAME lines on screen while output arrives (xterm.js keeps its
# viewport still; the C++ view drifted down one line per line of output - 2026-11-25), and what
# the checks are. Both modes feed one TermView path (App::feedPane -> TermView::feed), so one script serves both.
#   New-ScrollDriftScript <how the pane is selected>   the script text (one step list per line, for --do-file / -Script)
#   Get-ScrollDriftChecks <log lines>                  @( @{ what = ...; ok = $true/$false; detail = ... }, ... )
function New-ScrollDriftScript([string]$select) {
  $nl = '\r\n'
  function Lines([string]$p, [int]$from, [int]$to, [int]$width = 3) { 'feed ' + ((($from..$to) | ForEach-Object { "$p" + ([string]$_).PadLeft($width, '0') + " text$nl" }) -join '') }
  $big = (1..11 | ForEach-Object { (Lines 'F' (($_ - 1) * 1000 + 1) ($_ * 1000) 5) + '; wait 20' }) -join "; "
  $steps = @(
    ("$select; feed \e[2J\e[H; " + (Lines 'A' 1 120) + '; wait 200; dump screen'),                               # view 1: at the bottom
    ('wheel 700 400 1200; wait 150; dump screen'),                                                                 # 2: scrolled back
    ((Lines 'B' 1 30) + '; wait 200; dump screen'),                                                                # 3: 30 lines arrived
    ('down 400 200; move 600 200; up 600 200; wait 100; dump selection; dump screen'),                             # 4: a selection made while scrolled up
    ((Lines 'C' 1 20) + '; wait 200; dump selection; dump screen'),                                                # 5: 20 more
    ('wheel 700 400 -60000; wait 150; dump screen'),                                                               # 6: back at the bottom
    ((Lines 'E' 1 5) + '; wait 200; dump screen'),                                                                 # 7: at the bottom the view follows
    ("$big; wait 300; dump screen"),                                                                               # 8: at the cap (10,000 lines)
    ('wheel 700 400 1200; wait 150; dump screen'),                                                                 # 9: scrolled back at the cap
    ((Lines 'G' 1 60) + '; wait 300; dump screen'),                                                                # 10: 60 pushed, 60 trimmed
    ('wheel 700 400 600000; wait 300; dump screen'),                                                                      # 11: at the oldest line
    ((Lines 'H' 1 50) + '; wait 300; dump screen'),                                                                # 12: the oldest line is trimmed under it
    ((Lines 'J' 1 100) + '; wait 150; wheel 700 400 1200; wait 150; feed \e[3J; wait 200; dump screen'),          # 13: scrollback cleared while scrolled back
    ((Lines 'K' 1 100) + '; wait 150; wheel 700 400 1200; wait 150; feed \ec; wait 200; dump screen'),            # 14: a reset while scrolled back
    'wait 100')
  $steps -join ";`r`n"
}
function Get-ScrollDriftChecks([string[]]$log) {
  $v = @($log | ForEach-Object { if ($_ -match "^view scrollOff (\d+) topLine (\d+) top '(.*)' sel (\d) (-?\d+),(-?\d+)") { , @([int]$Matches[1], [int]$Matches[2], $Matches[3], [int]$Matches[4]) } })
  $sb = @($log | ForEach-Object { if ($_ -match '^screen \S+ \d+x\d+ cursor \d+,\d+ scrollback (\d+)') { [int]$Matches[1] } })
  $sel = @($log | ForEach-Object { if ($_ -match "^selection (\d+),(\d+) - (\d+),(\d+) \(top line (\d+)\) '(.*)'") { , @([int]$Matches[2], $Matches[6]) } })
  $r = @(); $add = { param($w, $ok, $d = '') $script:__r += , @{ what = $w; ok = [bool]$ok; detail = $d } }; $script:__r = @()
  & $add 'fourteen views and a scrollback size for each were dumped' ($v.Count -eq 14 -and $sb.Count -eq 14) "views $($v.Count) sb $($sb.Count)"
  if ($v.Count -eq 14 -and $sb.Count -eq 14) {
    & $add 'at the bottom: scrollOff 0' ($v[0][0] -eq 0)
    & $add 'scrolled back: scrollOff above 0, top line text differs from the bottom view' ($v[1][0] -gt 0 -and $v[1][2] -ne '' -and $v[1][1] -lt $sb[1])
    & $add 'scrolled back + 30 new lines: the SAME top line text' ($v[2][2] -ceq $v[1][2]) "was '$($v[1][2])', now '$($v[2][2])'"
    & $add 'scrolled back + 30 new lines: scrollOff grew by 30 (the fake deck''s ticks add a line or two)' ($v[2][0] -ge $v[1][0] + 30 -and $v[2][0] -le $v[1][0] + 36) "was $($v[1][0]), now $($v[2][0])"
    & $add 'a selection made scrolled back + 20 new lines: still the same top line' ($v[4][2] -ceq $v[2][2]) "was '$($v[2][2])', now '$($v[4][2])'"
    & $add 'the selection stays on the same text and the same absolute lines while output arrives' ($sel.Count -eq 2 -and $sel[0][1] -ne '' -and $sel[0][1] -ceq $sel[1][1] -and $sel[0][0] -eq $sel[1][0]) "$($sel | ForEach-Object { "[$($_[0]) '$($_[1])']" })"
    & $add 'back at the bottom: scrollOff 0' ($v[5][0] -eq 0)
    & $add 'at the bottom the view still follows output (scrollOff 0, the new line on screen)' ($v[6][0] -eq 0 -and $v[6][1] -gt $v[5][1])
    & $add 'at the cap the scrollback is full (10000)' ($sb[7] -eq 10000) "sb $($sb[7])"
    & $add 'at the cap, scrolled back: the SAME top line text after 60 lines pushed (the size does not grow)' ($sb[9] -eq 10000 -and $v[9][2] -ceq $v[8][2]) "was '$($v[8][2])', now '$($v[9][2])' sb $($sb[9])"
    & $add 'at the cap, scrolled back: scrollOff grew by 60 (and a tick or two)' ($v[9][0] -ge $v[8][0] + 60 -and $v[9][0] -le $v[8][0] + 66) "was $($v[8][0]), now $($v[9][0])"
    & $add 'at the oldest line: scrollOff is the whole scrollback' ($v[10][0] -eq $sb[10] -and $v[10][1] -eq 0)
    & $add 'the oldest line trimmed under the view: clamped to the oldest line (scrollOff <= scrollback, top line 0)' ($v[11][0] -le $sb[11] -and $v[11][1] -eq 0 -and $v[11][0] -eq $sb[11]) "scrollOff $($v[11][0]) top $($v[11][1]) sb $($sb[11])"
    & $add 'scrollback cleared (ESC[3J) while scrolled back: clamped, nothing beyond the scrollback' ($v[12][0] -le $sb[12] -and $v[12][1] -ge 0 -and $sb[12] -eq 0) "scrollOff $($v[12][0]) sb $($sb[12])"
    & $add 'a reset while scrolled back: clamped to the new, empty scrollback' ($v[13][0] -le $sb[13] -and $sb[13] -eq 0) "scrollOff $($v[13][0]) sb $($sb[13])"
  }
  $script:__r
}
