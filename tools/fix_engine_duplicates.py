#!/usr/bin/env python3
"""fix_engine_duplicates.py -- remove the bidirectional-search section from ac_engine.hpp.

Why: the search code now lives in src/bidir_raw.hpp. If your ac_engine.hpp still contains the section you pasted
into it, every symbol (ac00399, trivial2, state_key, rank2_ac_moves, BiSearchOptions/Node/Side/Result, init_side,
expand_layer, reconstruct_forward, bidirectional_ac_search, format_moves) is defined twice and the compiler reports
redefinitions inside bidir_raw.hpp.

It cuts from the start of that section (the comment banner if present, otherwise the comment block right above
`inline Presentation ac00399()`) up to the closing `}  // namespace ac`. Run it only on ac_engine.hpp.

usage:  python3 tools/fix_engine_duplicates.py src/ac_engine.hpp
Keeps a backup next to the file (ac_engine.hpp.bak). Safe to run twice."""
import re, shutil, sys

path = sys.argv[1] if len(sys.argv) > 1 else "src/ac_engine.hpp"
text = open(path, encoding="utf-8").read()
lines = text.split("\n")

anchor = next((i for i, l in enumerate(lines) if l.startswith("inline Presentation ac00399()")), None)
if anchor is None:
    print(f"{path}: no definition of ac00399() found, nothing to remove.")
    sys.exit(0)

start = anchor
while start > 0 and (lines[start - 1].startswith("//") or lines[start - 1].strip() == ""):
    start -= 1                                   # include the comment block / blank lines right above it
end = max(i for i, l in enumerate(lines) if l.startswith("}  // namespace ac"))
if end < anchor:
    sys.exit("could not find the closing '}  // namespace ac' after the section; edit by hand")

shutil.copyfile(path, path + ".bak")
new = "\n".join(lines[:start]).rstrip() + "\n\n\n" + "\n".join(lines[end:])
open(path, "w", encoding="utf-8").write(new)
print(f"removed lines {start + 1}..{end} from {path} (backup: {path}.bak)")
