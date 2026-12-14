#!/usr/bin/env python3
"""Adds the Claude Session Browser's animations to splash_animations.h.

Hermann's splash animations and the buddy in the Claude Session Browser come
from the same source (claudepix, 20x20, a palette of 10 colours, 400 cells per
frame). Ten animations therefore already exist under the same name in the
firmware -- these five are missing and are brought over from
claude_sessions.py here:

    done, think, write, allow, limit

Deliberately a script of its own and not a change by hand:
splash_animations.h is generated, and the block has to be reproducible when
the sprites in the Session Browser change. The run is idempotent -- an
existing block is removed first.

Usage:
    python tools/add_csb_anims.py [--csb PATH_TO_claude_sessions.py]
"""
import argparse
import importlib.util
import os
import re
import sys

# EVERYTHING the Session Browser knows is taken over - also names that
# already exist upstream. Both sides come from claudepix, but from different
# versions: "work coding" has 18 frames there, 23 upstream, "expression
# sleep" 5 against 24. Same name, different movement - the device then
# visibly ran something other than the desktop.
#
# What the buddy doesn't know (the DJ animations) stays untouched.
#
# The BEGIN/END markers stay as they are: the script finds the block it
# generated earlier by them.

# The Session Browser has no hold times per frame -- its buddy runs at a
# fixed rate (_FRAME_MS). The same rate here, otherwise the same animations
# run at different speeds on the desktop and the device.
FRAME_MS = 180

BEGIN = "// ==== CSB-ANIMATIONEN ANFANG (tools/add_csb_anims.py) ===="
END = "// ==== CSB-ANIMATIONEN ENDE ===="

DEFAULT_CSB = str(__import__("pathlib").Path.home() / "claude-session-browser" / "claude_sessions.py")


def rgb565(hex_color: str) -> int:
    """'#RRGGBB' -> RGB565. Same calculation as in tools/convert_to_c.js."""
    h = hex_color.lstrip("#")
    r, g, b = int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16)
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def load_anims(csb_path: str) -> dict:
    """Sprites aus clawd_sprites.py neben claude_sessions.py laden.

    Bewusst direkt aus dem Sprite-Modul statt ueber claude_sessions.BUDDY_ANIMS:
    das dortige _decode_buddy_anims() faengt jeden Fehler ab und liefert im
    Zweifel ein leeres Dict -- eine fehlende Datei saehe dann aus wie
    "keine Animationen vorhanden" statt wie ein Fehler.
    """
    import base64
    import json
    import zlib

    sprite_path = os.path.join(os.path.dirname(os.path.abspath(csb_path)),
                               "clawd_sprites.py")
    if not os.path.exists(sprite_path):
        raise SystemExit(f"clawd_sprites.py nicht gefunden neben {csb_path}")
    spec = importlib.util.spec_from_file_location("_clawd_sprites", sprite_path)
    mod = importlib.util.module_from_spec(spec)
    sys.modules["_clawd_sprites"] = mod
    spec.loader.exec_module(mod)

    arr = json.loads(zlib.decompress(base64.b64decode(mod.BLOB)).decode("utf-8"))
    return {a["n"]: {"palette": a["p"], "frames": a["f"]} for a in arr}


def c_ident(name: str) -> str:
    """Eigenes Praefix: die von convert_to_c.js erzeugten Arrays heissen
    splash_<name>_* und stehen weiter in der Datei. Gleiche Namen waeren eine
    Doppeldefinition. Die verdraengten bleiben ungenutzt liegen - der Linker
    wirft sie mit --gc-sections raus, und die generierte Datei bleibt so, wie
    ihr eigener Generator sie schreiben wuerde."""
    return "splash_csb_" + re.sub(r"[^a-z0-9]+", "_", name.lower()).strip("_")


def emit(name: str, anim: dict, category: str = "Session Browser") -> tuple[str, str]:
    """(Definitionen, Tabellenzeile) fuer eine Animation."""
    ident = c_ident(name)
    pal = [rgb565(c) for c in anim["palette"]]
    pal += [0] * (10 - len(pal))
    frames = anim["frames"]
    for i, f in enumerate(frames):
        if len(f) != 400:
            raise ValueError(f"{name}: Frame {i} hat {len(f)} statt 400 Zellen")
        if max(f) > 9 or min(f) < 0:
            raise ValueError(f"{name}: Frame {i} hat Werte ausserhalb 0..9")

    out = [f"static const uint16_t {ident}_palette[10] = {{"
           + ",".join(f"0x{v:04X}" for v in pal[:10]) + "};"]
    out.append(f"static const uint8_t {ident}_frames[{len(frames)}][400] = {{")
    for f in frames:
        out.append("    {" + ",".join(str(v) for v in f) + "},")
    out.append("};")
    out.append(f"static const uint16_t {ident}_holds[{len(frames)}] = {{"
               + ",".join([str(FRAME_MS)] * len(frames)) + "};")
    row = (f'    {{"{name}", "{category}", {len(frames)}, '
           f"{ident}_palette, {ident}_frames, {ident}_holds}},")
    return "\n".join(out), row


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--csb", default=DEFAULT_CSB,
                    help="Pfad zu claude_sessions.py")
    ap.add_argument("--out", default=os.path.join(
        os.path.dirname(__file__), "..", "firmware", "src",
        "splash_animations.h"))
    args = ap.parse_args()

    anims = load_anims(args.csb)
    if not anims:
        print("FEHLER: der Session Browser liefert keine Animationen")
        return 1

    path = os.path.abspath(args.out)
    with open(path, encoding="utf-8") as fh:
        src = fh.read()

    # Remove the earlier block so repeated runs don't pile up.
    src = re.sub(re.escape(BEGIN) + r".*?" + re.escape(END) + r"\n?",
                 "", src, flags=re.S)

    m = re.search(r"#define SPLASH_ANIM_COUNT (\d+)\n"
                  r"static const splash_anim_def_t splash_anims\[SPLASH_ANIM_COUNT\] = \{\n"
                  r"(.*?)\n\};", src, re.S)
    if not m:
        print("FEHLER: Animationstabelle nicht gefunden - Format geaendert?")
        return 1
    rows = m.group(2)

    # Drop our own rows (category "Session Browser"): on another run changed
    # sprites should be taken over, not skipped. Only the upstream rows
    # remain.
    upstream = [ln for ln in rows.splitlines()
                if ln.strip() and '"Session Browser"' not in ln]

    # Remember the category per name - a replaced animation should stay in
    # the same section, not suddenly show up under "Session Browser".
    cats = dict(re.findall(r'\{"([^"]+)",\s*"([^"]+)"', "\n".join(upstream)))

    # Names the buddy knows now come from it. The upstream row goes,
    # otherwise the name would be in the table twice.
    todo = [n for n in anims if n in cats]           # replaced
    todo += [n for n in anims if n not in cats]      # new
    replaced = [n for n in todo if n in cats]
    keep = [ln for ln in upstream
            if re.match(r'\s*\{"([^"]+)"', ln)
            and re.match(r'\s*\{"([^"]+)"', ln).group(1) not in anims]
    base_count = len(keep)
    if replaced:
        print(f"aus dem Session Browser ersetzt: {replaced}")

    defs, new_rows = [], []
    for name in todo:
        d, r = emit(name, anims[name], cats.get(name, "Session Browser"))
        defs.append(d)
        new_rows.append(r)

    block = (BEGIN + "\n"
             + "// Generated from claude_sessions.py (BUDDY_ANIMS). Do not edit by\n"
             + "// hand - run tools/add_csb_anims.py again instead.\n"
             + "\n".join(defs) + "\n" + END)

    total = base_count + len(todo)
    table = ("#define SPLASH_ANIM_COUNT " + str(total) + "\n"
             "static const splash_anim_def_t splash_anims[SPLASH_ANIM_COUNT] = {\n"
             + "\n".join(keep) + "\n" + "\n".join(new_rows) + "\n};")
    src = src[:m.start()] + block + "\n" + table + src[m.end():]

    with open(path, "w", encoding="utf-8", newline="\n") as fh:
        fh.write(src)

    frames = sum(len(anims[n]["frames"]) for n in todo)
    print(f"{len(todo)} Animationen aus dem Session Browser ({frames} Frames, "
          f"{frames * 400 / 1024:.1f} KB), davon {len(replaced)} ersetzt. "
          f"Dazu {base_count} von upstream -> SPLASH_ANIM_COUNT {total}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
