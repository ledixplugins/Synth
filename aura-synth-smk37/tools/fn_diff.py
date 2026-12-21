#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Compare two builds function by function (felucca.dis of each): the same function with the same instructions
# (code addresses ignored, since new code moves everything). Lists the functions that differ and the ones that exist in one build only.
#   fn_diff.py old.dis new.dis [name-regex-of-interest]
import re, sys

def load(path):
    """felucca.dis: 'name:' then '  addr:    bytes    text' lines. The bytes and the absolute addresses are dropped
    (new code moves everything); a branch or call keeps its target as <symbol+offset>."""
    fns, cur = {}, None
    for l in open(path, errors="replace").read().splitlines():
        m = re.match(r"^([A-Za-z_.$][\w.$]*):\s*$", l)
        if m:
            cur = m.group(1); fns[cur] = []; continue
        m = re.match(r"^\s*[0-9a-f]+:\s+((?:[0-9a-f]{2} )+)\s*(.*)$", l)
        if m and cur:
            t = m.group(2)
            t = re.sub(r"(?:-?\d+|0x[0-9a-f]+) <([^ >:]+) : [0-9a-f]+ >", r"<\1>", t)   # N <sym+off : addr >
            t = re.sub(r"<([^ >:]+) : [0-9a-f]+ >", r"<\1>", t)
            fns[cur].append(re.sub(r"\s+", " ", t).strip())
    return fns

a, b = load(sys.argv[1]), load(sys.argv[2])
interest = re.compile(sys.argv[3]) if len(sys.argv) > 3 else None
same = [n for n in a if n in b and a[n] == b[n]]
diff = [n for n in a if n in b and a[n] != b[n]]
only_a = [n for n in a if n not in b]; only_b = [n for n in b if n not in a]
print(f"functions: old {len(a)}, new {len(b)}; identical {len(same)}, different {len(diff)}, only in old {len(only_a)}, only in new {len(only_b)}")
print("DIFFERENT:", " ".join(sorted(diff)))
print("ONLY OLD:", " ".join(sorted(only_a)))
print("ONLY NEW:", " ".join(sorted(only_b)))
if interest:
    bad = [n for n in diff + only_a if interest.search(n)]
    print("OF INTEREST THAT DIFFER:", bad)
