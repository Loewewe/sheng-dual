#!/usr/bin/env python3
"""Dual-boot patch: ShengUfs RootLayout prefers the unixnu partition, then userdata."""
from pathlib import Path

HEADER = Path("device/drivers/ShengUfs/RootLayout.h")
START = '  static const char wanted[] = "userdata";\n'
END = "  gRootDiagnostic.first = layout->userdataFirst;\n"

REPLACEMENT = """  static const char *const wanted_names[] = {"unixnu", "userdata"};
  bool found = false;
  for (uint32_t index = 0; index < count; index++) {
    const uint8_t *entry = gScratch + index * 128;
    if (!rootEntryUsed (entry)) continue;
    uint64_t entryFirst = le64 (entry + 32), entryLast = le64 (entry + 40);
    if (entryFirst < first || entryLast < entryFirst || entryLast > last) {
      *why = "GPT partition bounds";
      return false;
    }
    for (uint32_t prior = 0; prior < index; ++prior) {
      const uint8_t *other = gScratch + prior * 128;
      if (rootEntryUsed (other) && entryFirst <= le64 (other + 40) && le64 (other + 32) <= entryLast) {
        *why = "GPT partition overlap";
        return false;
      }
    }
  }
  for (unsigned wi = 0; wi < 2 && !found; ++wi) {
    const char *wanted = wanted_names[wi];
    size_t wanted_len = 0;
    while (wanted[wanted_len]) ++wanted_len;
    for (uint32_t index = 0; index < count; ++index) {
      const uint8_t *entry = gScratch + index * 128;
      if (!rootEntryUsed (entry)) continue;
      bool match = true;
      for (unsigned c = 0; c <= wanted_len; c++) {
        if (entry[56 + 2 * c] != static_cast<uint8_t> (wanted[c]) || entry[57 + 2 * c] != 0) {
          match = false;
          break;
        }
      }
      if (match) {
        layout->userdataFirst = le64 (entry + 32);
        layout->userdataLast = le64 (entry + 40);
        found = true;
        break;
      }
    }
  }
  if (!found || layout->userdataLast < layout->userdataFirst) {
    *why = "no unixnu or userdata partition";
    return false;
  }
"""


def main():
    src = HEADER.read_text(encoding="utf-8")
    if "wanted_names" in src:
        print("dual-root patch already applied")
        return
    start = src.index(START)
    end = src.index(END, start)
    HEADER.write_text(src[:start] + REPLACEMENT + src[end:], encoding="utf-8")
    print("dual-root patch applied: ShengUfs RootLayout prefers unixnu, falls back to userdata")


if __name__ == "__main__":
    main()
