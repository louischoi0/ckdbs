#!/usr/bin/env python3
"""s1_results.py <template> <summary.md> <out>: the results file from its template, each
`{{table: <heading>}}` line replaced by the body under that heading of summary.md (to the next
heading), so no table of the results file is typed by hand."""
import re, sys

tmpl, summ, out = sys.argv[1:4]
sec, cur = {}, None
for line in open(summ).read().split("\n"):
    m = re.match(r"^#{2,3} (.*)$", line)
    if m:
        cur = m.group(1).strip()
        sec[cur] = []
    elif cur is not None:
        sec[cur].append(line)


def body(name):
    hits = [k for k in sec if k.startswith(name)]
    assert len(hits) == 1, (name, hits)
    return "\n".join(sec[hits[0]]).strip("\n")


text = open(tmpl).read()
text = re.sub(r"^\{\{table: (.*?)\}\}$", lambda m: body(m.group(1)), text, flags=re.M)
assert "{{" not in text
open(out, "w").write(text)
print(out, len(text.split("\n")), "lines")
