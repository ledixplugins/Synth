#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Compare two builds function by function (felucca.dis of each): the same function with the same instructions
# (code addresses ignored, since new code moves everything). Lists the functions that differ and the ones that exist in one build only.
#   fn_diff.py old.dis new.dis [name-regex-of-interest]
import re, sys

def load(path):
    fns, cur, names = {}, None, []
    text = open(path, errors="replace").read()
    starts = [int(m.group(1), 16) for m in re.finditer(r"^([0-9a-f]+) <[^>]+>:", text, re.M)]
    lo, hi = (min(starts), max(starts) + 0x10000) if starts else (0, 0)
    def norm(line):
        line = re.sub(r"^\s*[0-9a-f]+:\s*", "", line)             # leading instruction address
        def sub(m):
            v = int(m.group(0).replace("0x", ""), 16)
            return "@" if lo <= v <= hi else m.group(0)         # code addresses move: ignore
        line = re.sub(r"<[^>]*>", "", line)                      # symbol annotations carry offsets
        return re.sub(r"(?<![0-9a-zA-Z_])(?:0x)?[0-9a-f]{4,8}(?![0-9a-zA-Z_])", sub, line).strip()
    for l in text.splitlines():
        m = re.match(r"^([0-9a-f]+) <([^>]+)>:", l)
        if m:
            cur = m.group(2); fns[cur] = []; names.append(cur); continue
        if cur and re.match(r"^\s*[0-9a-f]+:", l):
            fns[cur].append(norm(l))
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
