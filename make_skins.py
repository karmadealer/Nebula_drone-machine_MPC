"""make_skins.py - Nebula's Plugin Skins: tools/gen_ui.py output from ui.json, regrouped.

The MPC has six function keys. Nebula groups its pages on all six (key 6 = MOVE / LFO / MOD 1-4 /
MOD 5-8, Phase 5; key 3 = HARMONY / STARS, Phase 6; key 2 = ENGINE / TEXTURE / FILTER / COLOUR, 1.10) using documented sub-tabs (docs/ui-reference.md 3.5: pressing the same
function key again cycles its sub-tabs; Q-Links.json Tab = key, SubTab = sub-tab), and sets the
"Program Mode Q-Links" to the 16 performance controls instead of the first 16 parameters.

ui.json stays the source of the layout. After changing ui.json or parameters:
    python tools/build.py plugins/Nebula          (writes build/params.json)
    python plugins/Nebula/make_skins.py           (regenerates plugins/Nebula/skins/)
    python tools/build.py plugins/Nebula          (copies skins/ into the plugin folder)
"""
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import gen_ui  # noqa: E402

# Function keys and their sub-tabs, in ui.json page order.
GROUPS = [["MAIN", "PERFORM"], ["ENGINE", "TEXTURE", "FILTER", "COLOUR"], ["HARMONY", "STARS"], ["FX", "REVERB"], ["EVOLVE", "EXPRESS"],
          ["MOVE", "LFO", "MOD 1-4", "MOD 5-8"]]

# Program Mode Q-Links (knob number: parameter name), laid out like the PERFORM page:
# columns top to bottom = Q-Links 13, 9, 5, 1 / 14, 10, 6, 2 / ...
PROGRAM_QLINKS = {
    13: "Drift", 9: "Wow", 5: "Evo Speed", 1: "Evo Depth",
    14: "Osc1 Morph", 10: "Unison", 6: "Cutoff", 2: "Resonance",
    15: "Shimmer", 11: "Bloom", 7: "Space", 3: "Spread",
    16: "Dream", 12: "Memory", 8: "Variation", 4: "Master",
}


def find_objs(node, key, acc):
    """All gen_ui Obj nodes (lists of (key, value) pairs) that contain `key`."""
    if isinstance(node, gen_ui.Obj):
        if any(k == key for k, _ in node):
            acc.append(node)
        for _, v in node:
            find_objs(v, key, acc)
    elif isinstance(node, list):
        for v in node:
            find_objs(v, key, acc)
    return acc


def set_key(o, key, value):
    for i, (k, _) in enumerate(o):
        if k == key:
            o[i] = (k, value)
            return
    raise KeyError(key)


def main():
    params = gen_ui.load_params(os.path.join(HERE, "build", "params.json"))
    table = gen_ui.ParamTable(params)
    pages, style, knob_image, frames, kit = gen_ui.load_ui(os.path.join(HERE, "ui.json"), table)
    names = [p.name for p in pages]
    flat = [n for g in GROUPS for n in g]
    if names != flat:
        sys.exit("make_skins: ui.json pages %s do not match GROUPS %s" % (names, flat))
    slot = {}
    for key, g in enumerate(GROUPS):
        for sub, n in enumerate(g):
            slot[n] = (key, sub)

    out = os.path.join(HERE, "skins")
    if os.path.isdir(out):
        shutil.rmtree(out)
    os.makedirs(out)
    kit_dir, kit_assets = gen_ui.kit_dir_for(kit, os.path.join(HERE, "build"), out)
    tui = gen_ui.build_tui(pages, params, style, knob_image, frames, kit_assets)
    qlinks = gen_ui.build_qlinks(pages, params)

    for tab in find_objs(tui, "tabName", []):
        name = dict(tab)["tabName"]
        key, sub = slot[name]
        set_key(tab, "fnKeyIndex", key)
        set_key(tab, "fnKeySubIndex", sub)
    entries = find_objs(qlinks, "Bank Direction", [])
    if len(entries) != len(names):
        sys.exit("make_skins: unexpected Q-Links map")
    for e, n in zip(entries, names):
        key, sub = slot[n]
        set_key(e, "Tab", key + 1)
        set_key(e, "SubTab", sub + 1)
    by_name = {p.name: p.index for p in params}
    program = gen_ui.Obj(("Q-Link %d" % q, by_name[PROGRAM_QLINKS[q]]) for q in range(1, 17))
    set_key(qlinks, "Program Mode Q-Links", program)

    for img in sorted(gen_ui.referenced_images(tui, set())):
        src = os.path.join(kit_dir, img)
        if os.path.isfile(src):
            shutil.copy2(src, os.path.join(out, img))
    for fname, data in (("TUI.json", tui), ("Q-Links.json", qlinks)):
        with open(os.path.join(out, fname), "w", encoding="utf-8", newline="\n") as f:
            f.write(gen_ui.dump_json(data) + "\n")
    print("make_skins: wrote %s (%d pages on %d function keys)" % (out, len(names), len(GROUPS)))


if __name__ == "__main__":
    main()
