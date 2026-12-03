#!/usr/bin/env python3
"""Lists WHERE VI-Patch writes in GTA VI (addresses and lengths only, no bytes), for tests/check_layout.py.

    python3 tools/vipatch_ranges.py <VI-Patch checkout>/src/patches.h > tests/data/vipatch-1.9.1.json

Reads the GROUPS table of VI-Patch's patches.h (ZiZc3/VI-Patch, no licence published: nothing of it is copied
here, only the RVA and length of each line, and whether its original bytes are all zero). The memory VI-Patch's
payload uses at run time is not in that table; it is listed by hand in RUNTIME below (from vipatch.c 1.9.1)."""
import json, re, sys

RUNTIME = [
    # (feature that uses it, first RVA, end RVA (exclusive), what)
    ("Custom radio", 0xE7C6000, 0xE7C6B00, "station copy RC_CLONE (size not fixed; up to the gyro state)"),
    ("Custom radio", 0xE7C6CC0, 0xE7C6E80, "radio inject state RI_ST 0xe7c6e00 + 0x80, blank 0xe7c6e78"),
    ("Custom radio", 0xE7C6F00, 0xE7C6F54, "custom radio request / guard counters"),
    ("Custom radio", 0xE7C7180, 0xE7C71C0, "capture result CAP_RES"),
    ("Custom radio", 0x8F6AE70, 0x8F6AE70 + 312, "radio icon hook RI_ICONHOOK"),
    ("Custom radio", 0x8F6AFE0, 0x8F6B000, "song line blank RI_BLANK"),
    ("Custom radio", 0x8F6B9A0, 0x8F6B9A0 + 591, "radio inject code RI_CAVE"),
    ("Gyro aim", 0xE7C6B00, 0xE7C6C00, "gyro state GY_S (settings every second)"),
    ("Unlock hidden settings", 0xE7C7C00, 0xE7C7D00, "Color filter host buffer CF_HOST_BUF (VI-PATCH tab rows)"),
    ("Unlock hidden settings", 0xE7C7D00, 0xE7C7D48, "VI-PATCH tab switch values OWNTOG_VAL_0..17"),
    ("Freecam", 0xE7C7E00, 0xE7C7E80, "freecam state FC_S"),
    ("120 Hz", 0xE7C7E80, 0xE7C7EB8, "120 Hz state HZ_S"),
    ("120 Hz", 0xA3EAA00, 0xA3EAA08, "sceVideoOutOpen GOT slot HZ_GOT"),
    ("Mandy replaces Lucia", 0xE7C7EC0, 0xE7C7ED4, "swapstream state"),
    ("Vicky replaces Lucia", 0xE7C7EC0, 0xE7C7ED4, "swapstream state"),
    ("Weather fix", 0xE7C7F00, 0xE7C7F08, "Weather fix 3.3 key WFIX_KEY"),
    ("Unlock hidden settings", 0xE7C7F20, 0xE7C7F30, "weather / time / season / cycle row requests RQ_*"),
    ("Ultrawide 21:9", 0xE7C7F40, 0xE7C7F58, "ultrawide state"),
    ("Ultrawide 32:9", 0xE7C7F40, 0xE7C7F58, "ultrawide state"),
    ("FOV", 0xE7C7F80, 0xE7C7F90, "FOV values FOV_S / FOV_SFP"),
    ("No Motion Blur", 0xC62C408, 0xC62C410, "motion blur strength floats MB_STR (zeroed while on)"),
]

def main(path):
    src = open(path).read()
    arrays = {}
    for m in re.finditer(r'static const struct pline (\w+)\[\]\s*=\s*\{(.*?)\n\};', src, re.S):
        arrays[m.group(1)] = [(int(l.group(1), 16), len(l.group(2)) // 2, set(bytes.fromhex(l.group(2))) <= {0})
                              for l in re.finditer(r'\{\s*(0x[0-9A-Fa-f]+)u?\s*,\s*[^,]+,\s*"([0-9a-fA-F]*)"\s*,\s*"[0-9a-fA-F]*"', m.group(2))]
    table = re.search(r'static const struct pgroup GROUPS\[\]\s*=\s*\{(.*?)\n\};', src, re.S).group(1)
    groups = []
    for g in re.finditer(r'\{\s*"([^"]+)"\s*,\s*(\d)\s*,\s*([^,]+?)\s*,\s*(\w+)\s*\}', table):
        lines = arrays[g.group(4)]
        groups.append({"name": g.group(1), "default": int(g.group(2)),
                       "ranges": [[rva, n] for rva, n, _ in lines], "zero_original": [z for _, _, z in lines]})
    out = {"source": "ZiZc3/VI-Patch 1.9.1 (a65de04) src/patches.h GROUPS, addresses and lengths only",
           "groups": groups,
           "runtime": [{"feature": f, "start": a, "end": b, "what": w} for f, a, b, w in RUNTIME]}
    json.dump(out, sys.stdout, indent=1)
    sys.stdout.write("\n")

if __name__ == "__main__":
    main(sys.argv[1])
