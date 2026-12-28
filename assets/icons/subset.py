#!/usr/bin/env python3
"""Rebuilds lucide-subset.ttf with the icons listed in src/ui/style/icons.hpp.

Needs fonttools. lucide.ttf is in the font/ folder of the lucide-static npm package.
Usage: assets/icons/subset.py path/to/lucide.ttf
"""
import re
import sys
from pathlib import Path

from fontTools.subset import Options, Subsetter
from fontTools.ttLib import TTFont

here = Path(__file__).resolve().parent
header = (here / "../../src/ui/style/icons.hpp").read_text()
codepoints = [int(code, 16) for code in re.findall(r'"\\u([0-9A-Fa-f]{4})"', header)]

font = TTFont(sys.argv[1])
# Ligatures are not used, and fontTools cannot parse those of Lucide.
for table in ("GSUB", "GPOS"):
    if table in font:
        del font[table]

missing = [f"{code:04X}" for code in codepoints if code not in font.getBestCmap()]
if missing:
    sys.exit(f"not in the font: {', '.join(missing)}")

subsetter = Subsetter(Options())
subsetter.populate(unicodes=codepoints)
subsetter.subset(font)
font.save(here / "lucide-subset.ttf")
print(f"{len(codepoints)} icons")
