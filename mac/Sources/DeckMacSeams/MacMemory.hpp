// mac/Sources/DeckMacSeams/MacMemory.hpp — the PURE half of the Mac memory guard's reading: lib/platform.js
// macMemoryFromLevel (Alex, from the Electron deck on his Mac, 2026-09-22). os.freemem() is useless on a Mac: the
// kernel keeps spare RAM as file cache, so "free" sits near zero on a healthy machine (99.6 % "used" on a 16 GB Mac
// while macOS itself reported 44 % free), and a guard fed by it lives in pressure mode, sleeping every idle session
// every tick. kern.memorystatus_level is the figure `memory_pressure` prints as "System-wide memory free
// percentage", the one macOS itself acts on. MacProcessList::commit (PosixSeams.cpp) reads it with sysctlbyname.
// THIS FILE IS BUILT AND TESTED ON WINDOWS (mac/Tests/bridge_test.cpp). Windows counterpart: winseams.cpp commit.
#pragma once

namespace deck { namespace mac {

// { used, limit } in bytes from the free percentage (0..100) and the RAM size; false = no reading, no guard.
inline bool macMemoryFromLevel(long long level, double total, double& used, double& limit) {
  if (!(level >= 0 && level <= 100 && total > 0)) return false;
  used = total * (1 - (double)level / 100);
  limit = total;
  return true;
}

}}  // namespace deck::mac
