#!/usr/bin/env python3
"""Checks the libraries and functions the built payloads import.

    python3 tests/check_imports.py [out-dir]

The SDK's start-up code loads every needed library and resolves every import before main; if one fails, the payload
stops silently (only a kernel-log line). So the payloads may only need libraries that payloads known to run on the
user's firmware 11.60 also need (PS5 KBM Bridge: libkernel_web, libSceLibcInternal, libSceNet, libSceSystemService),
and firmware-specific functions must be weak imports with a fallback."""
import os, subprocess, sys

OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'out')
ALLOWED = {'libkernel_web.sprx', 'libSceLibcInternal.sprx', 'libSceNet.sprx', 'libSceSystemService.sprx'}
MUST_BE_WEAK = ('sceLncUtil',)                  # only measured on FW 13.60 (gk-lzp-lsfg)
FORBIDDEN = ('sceNotificationSend',)            # libSceNotification: not loaded by the payloads known to work on 11.60
fails = 0
for rel in ('gtavi-60fps-patch.elf', 'moved/lpz_boot3.elf', 'moved/lpz_mihawk.elf', 'classic/lpz_boot3.elf', 'classic/lpz_mihawk.elf'):
    path = os.path.join(OUT, rel)
    dyn = subprocess.check_output(['llvm-readelf', '-d', path], text=True)
    needed = {l.split('[')[1].split(']')[0] for l in dyn.splitlines() if '(NEEDED)' in l}
    syms = subprocess.check_output(['llvm-readelf', '--dyn-syms', '-W', path], text=True).splitlines()
    und = {}
    for l in syms:
        f = l.split()
        if len(f) >= 8 and f[6] == 'UND' and f[7:]:
            und[f[7].split('@')[0]] = f[4]          # binding: GLOBAL / WEAK
    bad = sorted(needed - ALLOWED)
    forbidden = sorted(s for s in und if s.startswith(FORBIDDEN))
    strong = sorted(s for s, b in und.items() if s.startswith(MUST_BE_WEAK) and b != 'WEAK')
    ok = not bad and not forbidden and not strong
    fails += not ok
    print('%-4s %-28s needs %s%s%s%s' % ('ok' if ok else 'FAIL', rel, ', '.join(sorted(needed)),
          ('; NOT ALLOWED: ' + ', '.join(bad)) if bad else '', ('; FORBIDDEN: ' + ', '.join(forbidden)) if forbidden else '',
          ('; must be weak: ' + ', '.join(strong)) if strong else ''))
print('check_imports: ' + ('ok' if not fails else '%d failure(s)' % fails))
sys.exit(1 if fails else 0)
