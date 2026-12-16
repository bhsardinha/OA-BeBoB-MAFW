"""Writes one library in Enigma 1.2.2's layout (user, 2026-12-15): <root>/<Vendor>.ell/<Product>.ell/definition.xml in exactly Enigma's schema
and key order (A7 E2 §1: library = name, short name, description, unique id, priority, editors, controls; control = MIDICC, name, desc,
control, Button), plus riddle.xml beside it for what that schema has no key for (library: vendor, category, provenance, sources, layout,
...; per control in the same order: role, group, learn, evidence, source). Learn entries are Off (MIDICC 255) for Enigma."""
import os, plistlib, re

def safe(s): return re.sub(r'[/:\\]', '-', s).strip()

def write_ell(root, *, vendor, name, short, description, uid, priority, controls, extra):
    """controls: [{name, desc, control (Enigma string or None for learn), role, group, learn, evidence, source}]"""
    editor = vendor + " default toggle"
    enigma = []
    for c in controls:
        ctl = c.get("control") or "midicc=255"
        enigma.append({"MIDICC": int(ctl.split()[0].split("=")[1]), "name": c["name"], "desc": c.get("desc", ""), "control": ctl, "Button": editor})
    lib = {"name": name, "short name": short[:24], "description": description, "unique id": uid, "priority": priority,
           "editors": [{"name": editor, "values": [{"name": "Toggle Value 1", "type": "unsigned7", "control": "msb:0-7"},
                                                   {"name": "Toggle Value 2", "type": "unsigned7", "control": "lsb:0-7"}]}],
           "controls": enigma}
    rid = dict(extra)
    rid["controls"] = [{k: c[k] for k in ("role", "group", "learn", "evidence", "source") if c.get(k) not in (None, "")} for c in controls]
    d = os.path.join(root, safe(vendor) + ".ell", safe(name) + ".ell")
    os.makedirs(d, exist_ok=True)
    with open(os.path.join(d, "definition.xml"), "wb") as f: plistlib.dump({"library": lib}, f, sort_keys=False)
    with open(os.path.join(d, "riddle.xml"), "wb") as f: plistlib.dump({"riddle": rid}, f, sort_keys=False)
    return d
