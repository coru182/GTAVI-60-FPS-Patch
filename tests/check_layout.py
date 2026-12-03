#!/usr/bin/env python3
"""Checks that frame generation, VI-Patch 1.9.1 and PS5 KBM Bridge's 1:1 aim never use the same bytes of GTA VI.

    python3 tests/check_layout.py [out-dir]        (after build.sh; reads the routine sizes from out/<layout>/gen)

For each layout (moved, classic):
  - every area frame generation writes or keeps data in, and every game patch site it writes (boot3, injector),
    is compared with every line of every VI-Patch tweak (tests/data/vipatch-1.9.1.json) and with KBM's areas;
  - a VI-Patch tweak that shares bytes with frame generation must be in the pack's forced-off lists
    (source/bundle/bundle_cfg.c); any other one could be on, so a shared byte is a failure;
  - every forced-off tweak must have a reason (shares bytes in that layout, or is listed with one below);
  - the areas must not overlap each other, code must be in the free .text tail, data past the game's .bss.
Exit code 1 on any failure."""
import json, os, re, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'out')
TEXT_TAIL = (0x8f692e0, 0x8f6c000)   # after the game's last import stub; the next segment starts at 0x8f6c000
GAME_BSS_END = 0xe7c54e8             # end of GTA VI 01.002.001's .data/.bss (soldsawn's ps5-gta6-rawaim section table)
DATA_END = 0xe7c8000                 # end of that segment's last page
KBM = [(0x4b97483, 13, 'KBM 1:1 aim hook'), (0x8f6a000, 184, 'KBM 1:1 aim code'), (0xe7c2100, 48, 'KBM 1:1 aim state')]
# forced off for a reason other than shared bytes
REASON = {
    'PS5 preset on PS5 Pro with PSSR': 'PS5 Pro graphics tiers; frame generation is for the base PS5',
    'PS5 preset on PS5 Pro with TAA': 'PS5 Pro graphics tiers; frame generation is for the base PS5',
    'Close game fix': "frame generation's own close fix skips the code it patches (one owner)",
}
fails = []

def fail(msg):
    fails.append(msg)
    print('FAIL', msg)

def src(path):
    return open(os.path.join(ROOT, path)).read()

def layout(name):
    out = subprocess.check_output([sys.executable, '-I', os.path.join(ROOT, 'tools/layout_env.py'),
                                   os.path.join(ROOT, 'source/shared/layout.h'), name], text=True,
                                  stderr=subprocess.DEVNULL)
    v = dict(line.split('=', 1) for line in out.split())
    return {k: (x if k == 'GKL_NAME' else int(x, 16)) for k, x in v.items()}

def sizes(name):
    gen = os.path.join(OUT, name, 'gen')
    b = open(os.path.join(gen, 'blob_bin.h')).read()
    c = open(os.path.join(gen, 'cave.h')).read()
    return (int(re.search(r'BLOB\[(\d+)\]', b).group(1)), int(re.search(r'#define BLOB2_LEN (\d+)', b).group(1)),
            int(re.search(r'CAVE_CODE\[(\d+)\]', c).group(1)), int(re.search(r'CAVE_HOOK (0x[0-9a-f]+)', c).group(1), 16))

def lists():
    s = src('source/bundle/bundle_cfg.c')
    out = {}
    for name in ('VIP_ON_FIRST', 'VIP_OFF_FIRST', 'VIP_OFF_FRAMEGEN', 'VIP_OFF_MOVED', 'VIP_OFF_CLASSIC'):
        body = re.search(r'const char \*const %s\[\] = \{(.*?)\};' % name, s, re.S).group(1)
        body = re.sub(r'/\*.*?\*/', '', body, flags=re.S)
        out[name] = re.findall(r'"([^"]+)"', body)
    return out

def gk_sites():
    """Every game byte boot3 and the injector write (or check before writing), from their sources."""
    b = src('source/boot3/main.c')
    m = src('source/mihawk/main.c')
    f = src('source/boot3/force120.h')
    sites = []
    pool = re.search(r'POOL_RVAS\[10\] = \{(.*?)\};', b, re.S).group(1)
    sites += [(int(x, 16), 8, 'boot3 pool size') for x in re.findall(r'0x[0-9a-f]+', pool)]
    fps = re.search(r'g_fps_sites\[\] = \{(.*?)\n\};', b, re.S).group(1)
    for rva, n in re.findall(r'\{(0x[0-9a-f]+)u, (\d+),', fps):
        sites.append((int(rva, 16), int(n), 'boot3 timing site'))
        sites.append((int(rva, 16) - 32, 64, 'boot3 timing site context (hashed before patching)'))
    for group in ('CLOSE_FIX', 'GFX_FIX', 'LOW_REFL_MAP', 'LOW_BVH', 'WEATHER_FIX', 'MB_FIX'):
        body = re.search(r'struct fix_site %s\[\] = \{(.*?)\n\};' % group, b, re.S).group(1)
        if group in ('WEATHER_FIX', 'MB_FIX'):
            continue   # not built: -DGK_NO_WEATHER_FIX -DGK_NO_MB_FIX (build.sh)
        sites += [(int(rva, 16), int(n), 'boot3 ' + group) for rva, n in re.findall(r'\{(0x[0-9a-f]+)u, (\d+),', body)]
    rf = re.search(r'g_res_fix = \{(0x[0-9a-f]+)u, (\d+),', b)
    sites.append((int(rf.group(1), 16), int(rf.group(2)), 'boot3 render scale (TAA2U)'))
    hi = re.search(r'#define HEAP_IMM\s+\(BASE \+ (0x[0-9a-f]+)\)', b)
    sites.append((int(hi.group(1), 16), 10, 'boot3 heap size check'))
    for k in ('GOT', 'SYM', 'STATUS', 'FRAMELOCK'):
        v = int(re.search(r'#define FORCE120_%s_RVA\s+(0x[0-9a-f]+)u' % k, f).group(1), 16)
        sites.append((v, {'GOT': 8, 'SYM': 24, 'STATUS': 4, 'FRAMELOCK': 1}[k], '120 Hz ' + k.lower()))
    hook = re.search(r'#define HOOK \(BASE \+ (0x[0-9a-f]+)\)', m)
    sites.append((int(hook.group(1), 16), 5, 'injector flip hook'))
    live = re.search(r'apply_live_fps.*?\{(.*?)\n  \};', m, re.S).group(1)
    sites += [(int(rva, 16), int(n), 'injector live timing') for rva, n in re.findall(r'\{(0x[0-9a-f]+)u, (\d+),', live)]
    want = {'boot3 pool size': 10, 'boot3 timing site': 10, 'boot3 CLOSE_FIX': 1, 'boot3 GFX_FIX': 3,
            'injector live timing': 4}
    for k, n in want.items():
        if sum(1 for s in sites if s[2] == k) != n:
            fail('source parse: expected %d x %s' % (n, k))
    return sites

def overlap(a, an, b, bn):
    return a < b + bn and b < a + an

def main():
    vip = json.load(open(os.path.join(ROOT, 'tests/data/vipatch-1.9.1.json')))
    groups = {g['name']: g for g in vip['groups']}
    vranges = [(g['name'], r[0], r[1], 'patch line') for g in vip['groups'] for r in g['ranges']]
    vranges += [(r['feature'], r['start'], r['end'] - r['start'], r['what']) for r in vip['runtime']]
    L = lists()
    for k, names in L.items():
        for n in names:
            if n not in groups:
                fail('%s: "%s" is not a VI-Patch 1.9.1 tweak' % (k, n))
    sites = gk_sites()
    fp = groups['First person']['ranges']
    if sorted(map(tuple, fp)) != sorted([(0x8f692e0, 156), (0x4bbe045, 19)]):
        fail('VI-Patch First person lines moved: %s (fp_remap.h expects 0x8f692e0+156, 0x4bbe045+19)' % fp)
    launcher_cave = int(re.search(r'#define CAVE_STATE_RVA (0x[0-9A-Fa-f]+)', src('source/auto/main.c')).group(1), 16)
    for name in ('moved', 'classic'):
        lay = layout(name)
        b1, b2, cave, hook = sizes(name)
        if lay['GKL_CAVE_STATE_RVA'] != launcher_cave:
            fail('%s: third-buffer record %#x, the launcher reads %#x' % (name, lay['GKL_CAVE_STATE_RVA'], launcher_cave))
        code = [(lay['GKL_BLOB1_RVA'], b1, 'in-game routine part 1'), (lay['GKL_CAVE3_RVA'], cave, 'third-buffer routine'),
                (lay['GKL_FORCE120_RVA'], 111, '120 Hz wrapper')]
        if b2:
            code.append((lay['GKL_BLOB2_RVA'], b2, 'in-game routine part 2'))
        data = [(lay['GKL_STATE_RVA'], lay['GKL_STATE_SPAN'], 'routine state (checked span)'),
                (lay['GKL_CAVE_STATE_RVA'], 0x80, 'third-buffer record (+ render scale in moved)')]
        caps = {'in-game routine part 1': lay['GKL_BLOB1_MAX'], 'in-game routine part 2': lay['GKL_BLOB2_MAX'],
                'third-buffer routine': lay['GKL_CAVE3_MAX'], '120 Hz wrapper': lay['GKL_FORCE120_MAX']}
        for a, n, what in code:
            if n > caps[what]:
                fail('%s: %s is %d bytes, room for %d' % (name, what, n, caps[what]))
            if not (TEXT_TAIL[0] <= a and a + n <= TEXT_TAIL[1]):
                fail('%s: %s %#x+%d outside the free .text tail' % (name, what, a, n))
        for a, n, what in data:
            if not (GAME_BSS_END <= a and a + n <= DATA_END):
                if name == 'moved':
                    fail('%s: %s %#x+%#x not past the game .bss end %#x' % (name, what, a, n, GAME_BSS_END))
        areas = code + data
        for i, (a, an, x) in enumerate(areas):
            for b, bn, y in areas[i + 1:]:
                if overlap(a, an, b, bn):
                    fail('%s: %s and %s overlap' % (name, x, y))
        ours = areas + sites + [(hook - 0x400000, 5, 'third-buffer call (boot3)')]
        off = set(L['VIP_OFF_FRAMEGEN']) | set(L['VIP_OFF_CLASSIC' if name == 'classic' else 'VIP_OFF_MOVED'])
        off |= {'No clothing', 'Weather fix Classic'}   # R3 + D-pad Down first person; Weather fix on
        shared = {}
        for a, an, what in ours:
            for g, b, bn, w in vranges:
                if overlap(a, an, b, bn):
                    shared.setdefault(g, []).append('%s %#x+%d / %s %#x+%d' % (what, a, an, w, b, bn))
                    if g not in off:
                        fail('%s: VI-Patch "%s" (%s %#x+%d) shares bytes with %s %#x+%d and can be on' % (name, g, w, b, bn, what, a, an))
            for b, bn, w in KBM:
                if overlap(a, an, b, bn):
                    fail('%s: %s %#x+%d shares bytes with %s' % (name, what, a, an, w))
        forced = set(L['VIP_OFF_FRAMEGEN']) | set(L['VIP_OFF_CLASSIC' if name == 'classic' else 'VIP_OFF_MOVED'])
        for g in sorted(forced):
            if g not in shared and g not in REASON:
                fail('%s: "%s" is forced off without a reason' % (name, g))
        lost = [g for g in L['VIP_ON_FIRST'] if g in forced]
        print('== %s: routine %#x+%d%s, third buffer %#x+%d, 120 Hz %#x, state %#x+%#x, record %#x' % (
            name, lay['GKL_BLOB1_RVA'], b1, (' + %#x+%d' % (lay['GKL_BLOB2_RVA'], b2)) if b2 else '',
            lay['GKL_CAVE3_RVA'], cave, lay['GKL_FORCE120_RVA'], lay['GKL_STATE_RVA'], lay['GKL_STATE_SPAN'],
            lay['GKL_CAVE_STATE_RVA']))
        for g in sorted(shared):
            print('   %-32s off: %s' % (g, '; '.join(shared[g][:2]) + (' ...' if len(shared[g]) > 2 else '')))
        for g in sorted(forced - set(shared)):
            print('   %-32s off: %s' % (g, REASON.get(g, '?')))
        print('   asked-for tweaks lost in this layout: %s' % (', '.join(lost) or 'none'))
    print('OK' if not fails else '%d failure(s)' % len(fails))
    return 1 if fails else 0

if __name__ == '__main__':
    sys.exit(main())
