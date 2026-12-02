#!/usr/bin/env python3
"""results.py <summary.md> <results.tmpl.md> <out.md>: the close's results file from its template.

A template line `{{table: <words>}}` is replaced by the body of the one `## ` section of summary.md
whose heading starts with <words> (its tables as summ.sh printed them, blank lines trimmed at both
ends). Everything else in the template is prose and is copied as it is. A marker that matches no
section, or more than one, stops the script.
"""
import sys

summary, tmpl, out = sys.argv[1:4]
sections, name = {}, None
for line in open(summary):
    if line.startswith("## "):
        name = line[3:].strip()
        sections[name] = []
    elif name is not None:
        sections[name].append(line.rstrip("\n"))
res = []
for line in open(tmpl):
    s = line.strip()
    if s.startswith("{{table:") and s.endswith("}}"):
        want = s[len("{{table:"):-2].strip()
        hits = [k for k in sections if k.startswith(want)]
        if len(hits) != 1:
            sys.exit(f"marker '{want}' matches {len(hits)} sections")
        body = sections[hits[0]]
        while body and not body[0].strip():
            body = body[1:]
        while body and not body[-1].strip():
            body = body[:-1]
        res.extend(body)
    else:
        res.append(line.rstrip("\n"))
open(out, "w").write("\n".join(res) + "\n")
print(f"{out}: {len(res)} lines")
