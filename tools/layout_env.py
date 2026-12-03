#!/usr/bin/env python3
"""Prints source/shared/layout.h's GKL_* values as shell assignments, for build.sh.

    eval "$(python3 tools/layout_env.py source/shared/layout.h [classic])"

Uses the C preprocessor (clang -E -dM), so it reads exactly what the C code compiles with."""
import os, re, subprocess, sys

def values(header, classic):
    cmd = [os.environ.get('CLANG', 'clang'), '-E', '-dM', '-Wno-pragma-once-outside-header', '-x', 'c', header] + (['-DGK_LAYOUT_CLASSIC'] if classic else [])
    defs = {}
    for line in subprocess.check_output(cmd, text=True).splitlines():
        m = re.match(r'#define (GKL_\w+) (.*)$', line)
        if m:
            defs[m.group(1)] = m.group(2).strip()
    out = {}
    def ev(name, depth=0):
        if name in out:
            return out[name]
        v = defs[name]
        if v.startswith('"'):
            out[name] = v.strip('"')
            return out[name]
        expr = re.sub(r'\b(0x[0-9A-Fa-f]+|\d+)(?:ULL|UL|U|u|ull|ul)\b', r'\1', v)
        expr = re.sub(r'\b(GKL_\w+)\b', lambda m: str(ev(m.group(1), depth + 1)), expr)
        if not re.fullmatch(r'[0-9a-fA-Fx+\-*() ?:<>=]*', expr):
            raise SystemExit('layout_env: cannot evaluate %s = %s' % (name, v))
        expr = re.sub(r'(.+?)\?(.+?):(.+)', r'(\2) if (\1) else (\3)', expr)
        out[name] = eval(expr, {'__builtins__': {}})
        return out[name]
    for k in defs:
        ev(k)
    return out

if __name__ == '__main__':
    v = values(sys.argv[1], len(sys.argv) > 2 and sys.argv[2] == 'classic')
    for k in sorted(v):
        print('%s=%s' % (k, v[k] if isinstance(v[k], str) else hex(v[k])))
