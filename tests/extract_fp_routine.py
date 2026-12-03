#!/usr/bin/env python3
"""Writes VI-Patch 1.9.1's first-person routine (156 bytes) out of vi-patch.elf, for tests/test_fp_remap.c only.

    extract_fp_routine.py vi-patch.elf out.bin

VI-Patch keeps each patch line as a hex string; the one whose bytes have the fingerprint fp_remap.c expects is
written. Nothing of it is stored in this repository."""
import hashlib, re, sys
WANT = '2a2fe78c39ec2ee720b7b1e2b2ec31ce22d8683e1c8b3728454ca332c08fdffc'
d = open(sys.argv[1], 'rb').read()
# fp_jump(): e9 + rel32 from 0x4bbe045 to 0x8f692e0 + 14 NOPs; VI-Patch's First person line at 0x4bbe045 must be it
jump = (b'\xe9' + ((0x8f692e0 - (0x4bbe045 + 5)) & 0xffffffff).to_bytes(4, 'little') + b'\x90' * 14).hex().encode()
if jump not in d:
    sys.exit('VI-Patch 1.9.1 first-person jump not found in ' + sys.argv[1])
for m in re.finditer(rb'[0-9a-f]{312,}', d):
    s = m.group(0)
    for k in range(0, len(s) - 311, 2):
        b = bytes.fromhex(s[k:k + 312].decode())
        if hashlib.sha256(b).hexdigest() == WANT:
            open(sys.argv[2], 'wb').write(b)
            sys.exit(0)
sys.exit('VI-Patch 1.9.1 first-person routine not found in ' + sys.argv[1])
