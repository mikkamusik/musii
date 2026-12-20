#!/usr/bin/env python3
"""
Baut das Max-for-Live-Device "Free Sample Finder".

Erzeugt im selben Ordner:
  FreeSampleFinder.amxd    – Max Instrument (liegt auf einer MIDI-Spur)
  FreeSampleFinder.maxpat  – derselbe Patch als offene Max-Datei (Fallback)

Aufruf:  python3 build_device.py
"""
import json
import struct
from pathlib import Path

HERE = Path(__file__).resolve().parent
NAME = "FreeSampleFinder"
DEVICE_W, DEVICE_H = 600, 169

boxes, lines = [], []
_n = [0]


def box(maxclass, objtext=None, ins=1, outs=0, outtypes=None, rect=(0, 0, 100, 22), pres=None, **attrs):
    _n[0] += 1
    oid = f"obj-{_n[0]}"
    b = {
        "id": oid,
        "maxclass": maxclass,
        "numinlets": ins,
        "numoutlets": outs,
        "patching_rect": list(rect),
    }
    if outs:
        b["outlettype"] = outtypes or [""] * outs
    if objtext is not None:
        b["text"] = objtext
    if pres is not None:
        b["presentation"] = 1
        b["presentation_rect"] = list(pres)
    b.update(attrs)
    boxes.append({"box": b})
    return oid


def obj(text, ins=1, outs=1, x=0, y=0, w=None, outtypes=None, **attrs):
    return box("newobj", text, ins, outs, outtypes, (x, y, w or max(40, 7 * len(text) + 10), 22), **attrs)


def msgbox(text, x=0, y=0):
    """[t b] -> [message text]: gibt sicher genau diese Nachricht aus."""
    tb = obj("t b", x=x, y=y)
    m = box("message", text, 2, 1, [""], (x, y + 26, 7 * len(text) + 20, 22))
    wire(tb, m)
    return tb, m


def wire(src, dst, so=0, di=0):
    lines.append({"patchline": {"source": [src, so], "destination": [dst, di]}})


def param(longname, shortname, ptype, **extra):
    v = {"parameter_longname": longname, "parameter_shortname": shortname, "parameter_type": ptype}
    v.update(extra)
    return {"saved_attribute_attributes": {"valueof": v}, "varname": longname.replace(" ", "_")}


def button(label, x, y, pres, longname, mode=0, texton=None):
    attrs = dict(mode=mode, text=label, parameter_enable=1 if mode else 0)
    if texton:
        attrs["texton"] = texton
    if mode:
        attrs.update(param(longname, longname[:8], 2, parameter_enum=[label, texton or label], parameter_mmax=1))
    else:
        attrs["varname"] = longname.replace(" ", "_")
    return box("live.text", None, 1, 2, ["", ""], (x, y, 70, 20), pres, **attrs)


def menu(items, x, y, pres, longname):
    return box(
        "live.menu", None, 1, 3, ["", "", "float"], (x, y, 100, 15), pres,
        parameter_enable=1,
        **param(longname, longname[:8], 2, parameter_enum=items, parameter_mmax=len(items) - 1),
    )


# ---------------------------------------------------------------- UI ----
title = box("comment", "FREE SAMPLE FINDER  ·  freie Samples & Loops ohne Anmeldung", 1, 0,
            rect=(20, 10, 400, 20), pres=None)

query = box("textedit", None, 1, 4, ["", "int", "", ""], (20, 40, 260, 22), (8, 6, 260, 22),
            fontsize=12.0, hint="Suchbegriff eingeben und Enter drücken (z. B. techno kick 130)",
            varname="query", keymode=1, lines=1)
b_search = button("Suchen", 290, 40, (272, 6, 58, 22), "Search")
m_lic = menu(["CC0 (release-sicher)", "Kommerziell erlaubt", "Alle Lizenzen"], 370, 40, (334, 7, 120, 20), "License")
m_kind = menu(["Alles", "Loops", "One-Shots"], 480, 40, (458, 7, 80, 20), "Kind")

results = box("chooser", None, 1, 6, ["", "", "", "", "", ""], (20, 300, 446, 108), (8, 32, 446, 108),
              fontsize=10.0, varname="results", items="")

b_play = button("Vorhören", 480, 300, (458, 32, 80, 20), "Preview")
b_stop = button("Stop", 480, 325, (458, 56, 80, 20), "Stop")
t_target = button("Session", 480, 350, (458, 80, 80, 20), "Target", mode=1, texton="Arrange")
b_insert = button("EINFÜGEN", 480, 375, (458, 104, 80, 36), "Insert")
b_prev = button("<", 570, 375, (544, 104, 24, 20), "Prev Page")
b_next = button(">", 600, 375, (570, 104, 24, 20), "Next Page")

vol = box("live.dial", None, 1, 2, ["", "float"], (570, 300, 44, 48), (546, 32, 48, 48),
          parameter_enable=1,
          **param("Preview Volume", "Vol", 0, parameter_mmin=-70.0, parameter_mmax=6.0,
                  parameter_unitstyle=4, parameter_initial_enable=1, parameter_initial=[-6.0]))

status = box("comment", "Startet …", 1, 0, rect=(20, 430, 586, 18), pres=(8, 146, 586, 18),
             fontsize=10.0, varname="status")

# ------------------------------------------------------------- Logik ----
funnel = obj("deferlow", 1, 1, 20, 170, varname="fsf_in")
node = obj("node.script fsf_node.js @autostart 1 @watch 0", 1, 2, 20, 200, outtypes=["", ""], varname="fsf_node")
route = obj("route res status loaded insert ready", 2, 6, 20, 240, varname="fsf_route")

p_search = obj("prepend search", x=20, y=80)
t_srch = obj("t b", x=290, y=70)
p_lic = obj("prepend license", x=370, y=80)
p_kind = obj("prepend kind", x=480, y=80)
p_sel = obj("prepend select", x=20, y=420)
t_insert, m_insert = msgbox("insert", x=480, y=410)
t_prev, m_prev = msgbox("prev", x=570, y=410)
t_next, m_next = msgbox("next", x=620, y=410)
t_go, m_go = msgbox("go", x=360, y=110)
p_key = obj("prepend key", x=160, y=110)

wire(query, p_search)
wire(b_search, t_srch)
wire(t_srch, query)
wire(t_srch, t_go)
wire(query, p_key, 1)
wire(m_lic, p_lic)
wire(m_kind, p_kind)
wire(results, p_sel)
wire(b_insert, t_insert)
wire(b_prev, t_prev)
wire(b_next, t_next)
for src in (p_search, p_lic, p_kind, p_sel, m_insert, m_prev, m_next, m_go, p_key):
    wire(src, funnel)
wire(funnel, node)

wire(node, route)

# Ergebnisse -> Liste, Status -> Kommentar
wire(route, results, 0)
p_set = obj("prepend set", x=200, y=270)
wire(route, p_set, 1)
wire(p_set, status)

# Datei geladen -> stoppen, in Buffer laden, automatisch vorhören
p_repl = obj("prepend replace", x=300, y=510)
buf = obj("buffer~ ---fsf_buf", 1, 2, x=300, y=540, outtypes=["float", "bang"])
t_start, m_start = msgbox("start", x=480, y=520)
t_stop, m_stop = msgbox("stop", x=560, y=520)
wire(route, p_repl, 2)
wire(route, t_stop, 2)
wire(p_repl, buf)
wire(buf, t_start, 1)
wire(b_play, t_start)
wire(b_stop, t_stop)

# MIDI-Noten spielen das geladene Sample ab
notein = obj("notein", 1, 3, x=640, y=480, outtypes=["int", "int", "int"])
strip = obj("stripnote", 2, 2, x=640, y=510, outtypes=["int", "int"])
wire(notein, strip, 0, 0)
wire(notein, strip, 1, 1)
wire(strip, t_start, 0)

# Audio
play = obj("play~ ---fsf_buf 2", 2, 3, x=480, y=580, outtypes=["signal", "signal", "bang"])
wire(m_start, play)
wire(m_stop, play)
dbtoa = obj("dbtoa", x=620, y=580)
gl = obj("*~ 0.5", 2, 1, x=480, y=620, outtypes=["signal"])
gr = obj("*~ 0.5", 2, 1, x=540, y=620, outtypes=["signal"])
plug = obj("plugout~", 2, 2, x=480, y=660, outtypes=["signal", "signal"])
wire(vol, dbtoa)
wire(dbtoa, gl, 0, 1)
wire(dbtoa, gr, 0, 1)
wire(play, gl, 0, 0)
wire(play, gr, 1, 0)
wire(gl, plug, 0, 0)
wire(gr, plug, 0, 1)

# Einfügen in Live
defer = obj("deferlow", x=20, y=480)
p_ins = obj("prepend insert", x=20, y=510)
p_tgt = obj("prepend target_mode", x=150, y=510)
js = obj("js fsf_live.js", 1, 1, x=20, y=550)
wire(route, defer, 3)
wire(defer, p_ins)
wire(p_ins, js)
wire(t_target, p_tgt)
wire(p_tgt, js)
wire(js, status)
t_ready, m_ready = msgbox("node_ready", x=150, y=440)
wire(route, t_ready, 4)
wire(m_ready, js)

patcher = {
    "patcher": {
        "fileversion": 1,
        "appversion": {"major": 8, "minor": 6, "revision": 0, "architecture": "x64", "modernui": 1},
        "classnamespace": "box",
        "rect": [100.0, 100.0, 760.0, 720.0],
        "openrect": [0.0, 0.0, float(DEVICE_W), float(DEVICE_H)],
        "openinpresentation": 1,
        "devicewidth": float(DEVICE_W),
        "default_fontsize": 10.0,
        "default_fontname": "Arial Bold",
        "gridsize": [8.0, 8.0],
        "description": "Freie Samples & Loops suchen (Openverse/Freesound, archive.org) und direkt in Live einfügen.",
        "boxes": boxes,
        "lines": lines,
        "dependency_cache": [
            {"name": "fsf_node.js", "bootpath": ".", "type": "TEXT", "implicit": 1},
            {"name": "fsf_live.js", "bootpath": ".", "type": "TEXT", "implicit": 1},
        ],
        "autosave": 0,
    }
}


def write_amxd(path: Path, data: dict, kind: bytes = b"iiii"):
    """Max-for-Live-Container: ampf-Header, Gerätetyp (iiii = Instrument), meta, ptch(JSON)."""
    payload = json.dumps(data, indent=1, ensure_ascii=False).encode("utf-8") + b"\n\x00"
    blob = (
        b"ampf" + struct.pack("<I", 4) + kind
        + b"meta" + struct.pack("<I", 4) + struct.pack("<I", 0)
        + b"ptch" + struct.pack("<I", len(payload)) + payload
    )
    path.write_bytes(blob)


if __name__ == "__main__":
    (HERE / f"{NAME}.maxpat").write_text(json.dumps(patcher, indent=1, ensure_ascii=False), encoding="utf-8")
    write_amxd(HERE / f"{NAME}.amxd", patcher)
    print(f"OK: {NAME}.amxd + {NAME}.maxpat ({len(boxes)} Objekte, {len(lines)} Verbindungen)")
