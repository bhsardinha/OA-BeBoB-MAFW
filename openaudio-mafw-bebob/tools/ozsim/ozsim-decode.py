#!/usr/bin/env python3
"""Merge a slpanel.py `seq` log with an ozsim.log (both wall-clock ms) into one action -> setProperties listing.

Usage: ozsim-decode.py seq.log ozsim.log > decoded.txt      (Ozonic phase 0, 2026-12-14)
Each panel action (click/drag) is followed by the SETPROPS / SETPROP lines the panel sent before the next action;
the XML plist bodies are reduced to key = value pairs.
"""
import re, sys

def kv(xml):
    """'<plist><dict><key>K</key><integer>1</integer>...' -> 'K = 1, ...' (arrays as [a, b])."""
    body = re.sub(r'^.*?<dict>|</dict></plist>$', '', xml)
    out, pos = [], 0
    for m in re.finditer(r'<key>([^<]+)</key>(<array>.*?</array>|<array/>|<(\w+)>([^<]*)</\3>|<(true|false)/>)', body):
        k, v = m.group(1), m.group(2)
        if v.startswith('<array'):
            v = '[' + ', '.join(re.findall(r'<\w+>([^<]*)</\w+>', v)) + ']'
        elif m.group(5):
            v = m.group(5)
        else:
            v = m.group(4)
        out.append(f'{k} = {v}')
    return ', '.join(out) if out else xml

seq = []
for line in open(sys.argv[1]):
    m = re.match(r'(\d{13}) (click|drag) (\S+)', line)
    if m:
        seq.append((int(m.group(1)), m.group(3)))
props = []
for line in open(sys.argv[2]):
    m = re.match(r'(\d{13}) (SETPROPS|SETPROP) (\S+) (.*) \(sim\)$', line.rstrip())
    if m:
        props.append((int(m.group(1)), m.group(4)))
for i, (t, label) in enumerate(seq):
    t_next = seq[i + 1][0] if i + 1 < len(seq) else 1 << 62
    sent = [p for (tp, p) in props if t <= tp < t_next]
    print(f'{label}:')
    for p in sent:
        print('    ' + kv(p) if p.startswith('<plist') else '    ' + p)
    if not sent:
        print('    (nothing sent)')
