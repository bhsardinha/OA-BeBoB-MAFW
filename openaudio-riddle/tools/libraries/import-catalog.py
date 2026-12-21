#!/usr/bin/env python3
"""The 100-instrument catalog (user's vsti_cc_library_100_catalog.csv, researched per product: research/batch*.json) as Riddle libraries,
in Enigma's folder layout: app/Library/Catalog/<Vendor>.ell/<Product>.ell/definition.xml in exactly Enigma's schema and key order
(user, 2026-12-15), plus riddle.xml beside it for what that schema has no key for (role, group, learn, evidence, source per control; vendor,
category, provenance, layout, sources, notes).

    python3 tools/libraries/import-catalog.py

Rules (project: never write a guess as a fact):
  * evidence manual / community -> a fixed message ("midicc=..."), the grade and source in the entry's `desc` and `source`;
  * evidence unverified -> a learn entry; the hinted number only in `desc` ("hint: CC 21, unverified");
  * learn -> learn entry. Learn entries also carry control "midicc=255" (Off) so Enigma 1.2.2 can read the file.
  * unique ids: 21000 + (catalog id - 2300) -> 21001-21100 (the catalog's 2301-2400 collide with Enigma's own libraries).
"""
import glob, json, os, plistlib, re, shutil, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ell import write_ell

HERE = os.path.dirname(os.path.abspath(__file__))
RES = os.environ.get("RIDDLE_RESEARCH", os.path.join(HERE, "research"))
OUT = os.environ.get("RIDDLE_CATALOG_OUT", os.path.join(HERE, "..", "..", "app", "Library", "Catalog"))

def channel_of(p):
    """A parameter that responds on one MIDI channel only: research field "channel", or "(MIDI ch N)" in its name (Buchla Easel V, Absil's table)"""
    if isinstance(p.get("channel"), int): return p["channel"]
    m = re.search(r"MIDI ch(?:annel)? ?(\d{1,2})", p.get("name", "") + " " + (p.get("quote") or ""))
    return int(m.group(1)) if m and 1 <= int(m.group(1)) <= 16 and "ch" in p.get("name", "") else None

def control(p):
    c = control_(p)
    ch = channel_of(p)
    return c + " channel=%d" % ch if c and ch else c

def control_(p):
    m, n, role = p.get("message"), p.get("number"), p.get("role", "")
    if m == "cc" and isinstance(n, int) and 0 <= n <= 127:
        if role == "sustain-pedal" and n == 64: return "midicc=146 program=64"            # as the factory sustain pedal
        if role in ("sostenuto", "soft"): return "midicc=146 program=%d lsb=127 msb=0" % n
        return "midicc=%d msb=127 lsb=0" % n
    if m == "pitchbend": return "midicc=144"
    if m == "aftertouch": return "midicc=131"
    if m == "note" and isinstance(n, int): return "midicc=147 program=%d msb=127 lsb=0" % n
    if m == "program" and isinstance(n, int): return "midicc=145 program=%d" % n
    return None

def safe(s): return re.sub(r'[/:\\]', '-', s).strip()

# no ready-made preset (user, 2026-12-20): host / collection tables, whose controls drive the host app (pages, macros, snapshots) rather than
# one instrument: KORG Collection, KONTAKT Factory Library, KOMPLETE, REAKTOR 6, SampleTank 4. They stay in the drawer for single controls.
NO_PRESET = {21045, 21049, 21050, 21054, 21071}

def main():
    items = []
    for f in sorted(glob.glob(os.path.join(RES, "batch*.json"))):
        items += json.load(open(f))
    if os.path.isdir(OUT): shutil.rmtree(OUT)
    stats = {"manual": 0, "community": 0, "unverified": 0, "learn": 0}
    for it in items:
        uid = 21000 + (int(it["catalog_id"]) - 2300)
        controls, roles = [], []
        for p in it.get("parameters", []):
            name = (p.get("name") or "").strip()
            if not name: continue
            ev = p.get("evidence", "learn")
            ctl = control(p) if ev in ("manual", "community") else None
            role = (p.get("role") or name.lower()).strip()
            if p.get("message") == "pitchbend": role = "pitch-bend"          # the message decides (a research entry tagged pitch bend "modulation")
            if p.get("message") == "aftertouch": role = "aftertouch"
            src, quote = p.get("source", ""), (p.get("quote") or "").strip()
            if ctl:
                stats[ev] += 1
                desc = ("%s: %s" % (ev, quote))[:240] if quote else ev
                controls.append({"name": name, "desc": desc, "control": ctl, "role": role, "group": p.get("group", ""), "source": src, "evidence": ev})
            else:
                hint = ""
                if ev == "unverified" and p.get("number") is not None:
                    stats["unverified"] += 1
                    hint = "hint: %s %s, unverified%s" % ("CC" if p.get("message") == "cc" else p.get("message"), p.get("number"), (" (" + src + ")") if src else "")
                else:
                    stats["learn"] += 1
                controls.append({"name": name, "desc": hint or "learn", "control": None, "learn": True, "role": role,
                                 "group": p.get("group", ""), "source": src if hint else "", "evidence": "unverified" if hint else "learn"})
            roles.append(role)
        if not controls: continue
        present = set(roles)
        layout = {k: [r for r in v if r in present] for k, v in (it.get("layout") or {}).items() if isinstance(v, list)}
        layout = {k: v for k, v in layout.items() if v}
        fixed = [c for c in controls if not c.get("learn")]
        prov = "learn" if not fixed else ("manual" if all(c["evidence"] == "manual" for c in fixed) else "community")
        short = it["product"][len(it["vendor"]) + 1:] if it["product"].startswith(it["vendor"] + " ") else it["product"]
        write_ell(OUT, vendor=it["vendor"], name=it["product"], short=short, uid=uid, priority=450, controls=controls,
                  description="%s %s (%s)" % (it["vendor"], it.get("category", ""), it.get("host", "")),
                  extra={"vendor": it["vendor"], "category": it.get("category", "Collection"), "provenance": prov, "catalog id": int(it["catalog_id"]),
                         "host": it.get("host", ""), "kind": it.get("kind", ""), "notes": it.get("notes", ""), "sources": it.get("sources", []), "layout": layout,
                         **({"preset": False} if uid in NO_PRESET else {})})
    print(len(items), "products;", stats)

if __name__ == "__main__":
    main()
