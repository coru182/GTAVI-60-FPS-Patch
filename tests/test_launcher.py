#!/usr/bin/env python3
"""Runs the launcher (source/auto/main.c) on a PC against a simulated console and checks what it does.

    python3 tests/test_launcher.py [fp_routine.bin]

The console side is tests/host/fake_ps5.c (files, processes, GTA VI's memory) plus, here, a fake loader on a free
port that "starts" what it receives: VI-Patch (holds its lock port; writes its first-person routine once the game
runs), boot3 (registers the third buffer and confirms 120 Hz once the game runs) and the injector (recorded).
fp_routine.bin: VI-Patch 1.9.1's real routine (tests/extract_fp_routine.py); without it a made-up one is used and
the launcher must leave it alone. Sleeps in the launcher run 10x faster."""
import os, shutil, socket, subprocess, sys, tempfile, threading, time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GSIZE = 0xE800000
CAVE_STATE, FP_CAVE, FP_JMP = 0xE7C6F80, 0x8F692E0, 0x4BBE045
MASKS = (0x42, 0x48, 0x5A, 0x60, 0x70)
GAME_PID = 4242
FLAGS = ['-DLPZ_HEADLESS', '-DLPZ_TIMING_ONLY', '-DGK_HDR_AUTO', '-DGK_EXIT_GUARD', '-DGK_ONE_SESSION',
         '-DGK_LSFG_ONLY', '-DGK_DRS40', '-DGK_FOCUS_PAUSE']
fails = []

def check(cond, what):
    print(('ok   ' if cond else 'FAIL ') + what)
    if not cond:
        fails.append(what)

def free_port(kind=socket.SOCK_STREAM):
    s = socket.socket(socket.AF_INET, kind)
    s.bind(('127.0.0.1', 0))
    p = s.getsockname()[1]
    s.close()
    return p

def build(tmp):
    fake = os.path.join(tmp, 'fake')
    os.makedirs(fake)
    paths = {}
    for name in ('boot3-moved', 'mihawk-moved', 'boot3-classic', 'mihawk-classic', 'vipatch'):
        paths[name] = os.path.join(fake, name + '.elf')
        open(paths[name], 'wb').write(b'FAKE:' + name.encode() + b'\0' * 64)
    exe = os.path.join(tmp, 'launcher')
    cmd = ['cc', '-std=gnu11', '-O1', '-g', '-Wall', '-include', os.path.join(ROOT, 'tests/host/shim.h'),
           '-I', os.path.join(ROOT, 'tests/host/include')] + FLAGS + [
           '-DBOOT3_MOVED_ELF=' + paths['boot3-moved'], '-DMIHAWK_MOVED_ELF=' + paths['mihawk-moved'],
           '-DBOOT3_CLASSIC_ELF=' + paths['boot3-classic'], '-DMIHAWK_CLASSIC_ELF=' + paths['mihawk-classic'],
           '-DVIPATCH_ELF=' + paths['vipatch'], '-DLPZ_VERSION="host-test"',
           os.path.join(ROOT, 'source/auto/main.c'), os.path.join(ROOT, 'source/bundle/bundle_cfg.c'),
           os.path.join(ROOT, 'source/bundle/fp_remap.c'), os.path.join(ROOT, 'source/bundle/sha256.c'),
           os.path.join(ROOT, 'tests/host/fake_ps5.c'), '-o', exe]
    subprocess.check_call(cmd)
    return exe

class Console:
    """One simulated console: /data, processes, GTA VI's memory, the loader."""
    def __init__(self, tmp, name, routine, pack=True):
        self.root = os.path.join(tmp, name)
        os.makedirs(os.path.join(self.root, 'data/lpz'))
        if pack:
            open(os.path.join(self.root, 'data/lpz/lossless.pack'), 'wb').write(b'LPZPACK1' + (2).to_bytes(4, 'little'))
        with open(os.path.join(self.root, 'game.mem'), 'wb') as f:
            f.truncate(GSIZE)
        self.procs([])
        self.routine = routine
        self.got, self.lock = [], None
        self.elfldr = free_port()
        self.vip_port = free_port(socket.SOCK_DGRAM)
        self.srv = socket.socket()
        self.srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.srv.bind(('127.0.0.1', self.elfldr))
        self.srv.listen(8)
        threading.Thread(target=self.loader, daemon=True).start()

    def path(self, p):
        return os.path.join(self.root, p.lstrip('/'))

    def procs(self, items):
        open(os.path.join(self.root, 'procs'), 'w').write(''.join('%d %s %s\n' % x for x in items))

    def game(self, on):
        self.procs([(GAME_PID, 'eboot.bin', 'PPSA38500')] if on else [])

    def game_running(self):
        return 'eboot.bin' in open(os.path.join(self.root, 'procs')).read()

    def mem(self, rva, n=None, data=None):
        with open(os.path.join(self.root, 'game.mem'), 'r+b') as f:
            f.seek(rva)
            if data is not None:
                f.write(data)
            else:
                return f.read(n)

    def loader(self):
        while True:
            try:
                c, _ = self.srv.accept()
            except OSError:
                return
            data = b''
            while True:
                b = c.recv(65536)
                if not b:
                    break
                data += b
            c.close()
            name = data[5:data.index(b'\0')].decode() if data.startswith(b'FAKE:') else '?'
            self.got.append(name)
            if name == 'vipatch':
                self.hold_lock()
                threading.Thread(target=self.vipatch, daemon=True).start()
            elif name.startswith('boot3'):
                threading.Thread(target=self.boot3, daemon=True).start()

    def hold_lock(self):
        if not self.lock:
            self.lock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            self.lock.bind(('127.0.0.1', self.vip_port))

    def wait_game(self):
        while not self.game_running():
            time.sleep(0.05)

    def vipatch(self):   # VI-Patch: once the game runs, its routine first, the jump last
        while True:
            self.wait_game()
            time.sleep(0.3)
            if not self.mem(FP_JMP, 1)[0]:
                self.mem(FP_CAVE, data=self.routine)
                time.sleep(0.05)
                rel = (FP_CAVE - (FP_JMP + 5)) & 0xffffffff
                self.mem(FP_JMP, data=b'\xe9' + rel.to_bytes(4, 'little') + b'\x90' * 14)
            while self.game_running():
                time.sleep(0.05)

    def boot3(self):     # boot3: the record must be free; then third buffer registered, 120 Hz confirmed
        self.wait_game()
        time.sleep(0.2)
        self.boot3_record_free = self.mem(CAVE_STATE, 0x80) == b'\0' * 0x80
        self.mem(CAVE_STATE, data=(2).to_bytes(4, 'little'))
        self.mem(CAVE_STATE + 0x28, data=(0x12001200).to_bytes(4, 'little'))

    def notes(self):
        p = os.path.join(self.root, 'notify.log')
        return open(p).read() if os.path.exists(p) else ''

    def log(self):
        p = self.path('/data/lpz/auto.txt')
        return open(p).read() if os.path.exists(p) else ''

    def run(self, exe):
        env = dict(os.environ, HOST_ROOT=self.root, ELFLDR_PORT=str(self.elfldr), VIP_LOCK_PORT=str(self.vip_port))
        self.proc = subprocess.Popen([exe], env=env)
        return self

    def until(self, cond, secs, what):
        end = time.time() + secs
        while time.time() < end:
            if cond():
                check(True, what)
                return True
            time.sleep(0.05)
        check(False, what + ' (timed out)')
        return False

    def stop(self):
        if self.proc.poll() is None:
            self.proc.kill()
        self.proc.wait()
        self.srv.close()
        if self.lock:
            self.lock.close()

def kv(text, key):
    v = None
    for line in text.splitlines():
        if '=' in line and not line.lstrip().startswith('#'):
            k, x = line.split('=', 1)
            if k.strip().lower() == key.lower():
                v = x.strip()
    return v

def masks(c):
    cave = c.mem(FP_CAVE, 156)
    return [cave[o] for o in MASKS]

def main():
    routine = open(sys.argv[1], 'rb').read() if len(sys.argv) > 1 else None
    real = routine is not None
    if not real:   # made-up routine with the five masks: not VI-Patch's fingerprint, must be left alone
        routine = bytearray((0x90 + i * 7) & 0xff for i in range(156))
        for o in MASKS:
            routine[o - 1:o + 3] = b'\x00\x24\x00\x00'
        routine = bytes(routine)
    tmp = tempfile.mkdtemp(prefix='gtavi-launcher-')
    try:
        exe = build(tmp)

        print('-- first run, moved layout')
        c = Console(tmp, 'first', routine).run(exe)
        c.until(lambda: c.got[:2] == ['vipatch', 'boot3-moved'], 10, 'VI-Patch sent first, then boot3 (moved)')
        st = open(c.path('/data/gtavi-60fps/settings.txt')).read()
        check('layout=moved' in st and 'first_person_keys=down' in st, 'settings.txt written with the defaults')
        vip = open(c.path('/data/vi-patch/vipatch.txt')).read()
        check(all(kv(vip, k) == '1' for k in ('Weather fix', 'Uncensored', 'First person', 'Skip intro logos',
              'Unlock hidden settings', 'FOV', 'Gyro aim', 'No Vignette', 'No Dark Edges', 'No Motion Blur',
              'No depth of field', 'No lens flare', 'No Camera Shake')), 'vipatch.txt: the 13 tweaks on')
        check(all(kv(vip, k) == '0' for k in ('60 FPS', '40 FPS', '120 Hz', '1080p', '720p', 'Close game fix',
              'No clothing', 'Freecam', 'Custom radio', 'Mandy replaces Lucia', 'Vicky replaces Lucia',
              'Weather fix Classic')), 'vipatch.txt: what would fight frame generation off')
        check(kv(open(c.path('/data/vi-patch/fov.txt')).read(), 'fov') == '120', 'fov.txt written (fov=120)')
        check('ready. Start GTA VI' in c.notes(), 'ready notification')
        time.sleep(0.5)
        check(c.got == ['vipatch', 'boot3-moved'], 'nothing else sent before the game starts')
        c.game(True)
        c.until(lambda: 'mihawk-moved' in c.got, 15, 'injector (moved) sent once the third buffer and 120 Hz are confirmed')
        check(getattr(c, 'boot3_record_free', False), 'third-buffer record untouched before boot3')
        if real:
            c.until(lambda: masks(c) == [0x44] * 5, 10, 'first person moved to R3 + D-pad Down (0x44 x5)')
            rest = bytearray(c.mem(FP_CAVE, 156))
            for o in MASKS:
                rest[o] = 0x24
            check(bytes(rest) == routine, 'nothing else in VI-Patch\'s routine changed')
            check('First person: R3 + D-pad Down' in c.notes(), 'first person notification')
        else:
            c.until(lambda: 'left alone' in c.log(), 10, 'a routine that is not VI-Patch 1.9.1\'s is left alone')
            check(masks(c) == [0x24] * 5, 'made-up routine unchanged')
        c.game(False)
        c.until(lambda: 'restart the console' in c.notes(), 10, 'one session: asks for a restart after the game closes')
        time.sleep(1.5)
        check(c.got.count('boot3-moved') == 1, 'no second boot3 in the same boot')
        if real:   # a second game session without a restart: VI-Patch patches it again, first person is moved again
            c.mem(FP_CAVE, data=b'\0' * 156); c.mem(FP_JMP, data=b'\0' * 19)
            c.game(True)
            c.until(lambda: masks(c) == [0x44] * 5, 10, 'next game session: first person moved again')
            check('mihawk-moved' == c.got[-1] and c.got.count('mihawk-moved') == 1, 'no frame generation in the second session')
            c.game(False)
        check(c.proc.poll() is None, 'launcher still running (heartbeat)')
        c.stop()

        print('-- classic layout, VI-Patch already running, game already open')
        c = Console(tmp, 'classic', routine)
        os.makedirs(c.path('/data/gtavi-60fps')); os.makedirs(c.path('/data/vi-patch'))
        open(c.path('/data/gtavi-60fps/settings.txt'), 'w').write('framegen=1\nlayout=classic\nfirst_person_keys=down\n')
        open(c.path('/data/vi-patch/vipatch.txt'), 'w').write('No Vignette=0\nGyro aim=1\nUnlock hidden settings=1\n60 FPS=1\nFOV=1\n')
        open(c.path('/data/vi-patch/fov.txt'), 'w').write('fov=150\n')
        c.hold_lock()
        c.game(True)
        c.run(exe)
        c.until(lambda: 'close GTA VI and start it again' in c.notes(), 10, 'asks to restart a game that was already open')
        time.sleep(0.5)
        check(c.got == [], 'nothing sent while that game runs (VI-Patch already running)')
        vip = open(c.path('/data/vi-patch/vipatch.txt')).read()
        check(kv(vip, 'Gyro aim') == '0' and kv(vip, 'Unlock hidden settings') == '0' and kv(vip, '60 FPS') == '0',
              'classic: Gyro aim, Unlock hidden settings and 60 FPS off')
        check(kv(vip, 'No Vignette') == '0' and kv(vip, 'Weather fix') is None, 'not a first run: your own choices kept')
        check(open(c.path('/data/vi-patch/fov.txt')).read() == 'fov=150\n', 'existing fov.txt kept')
        c.game(False)
        c.until(lambda: c.got == ['boot3-classic'], 10, 'boot3 (classic) once that game closed')
        c.game(True)
        c.until(lambda: 'mihawk-classic' in c.got, 15, 'injector (classic) sent')
        c.stop()

        print('-- settings.txt left by the 1.x bundle')
        c = Console(tmp, 'v1', routine)
        os.makedirs(c.path('/data/gtavi-60fps')); os.makedirs(c.path('/data/vi-patch'))
        old = '# GTAVI 60 FPS Patch 1.0: bundle settings.\nvipatch=1\nfps_unlocker=1\nkbm=1\nfirst_person_keys=auto\n'
        open(c.path('/data/gtavi-60fps/settings.txt'), 'w').write(old)
        open(c.path('/data/vi-patch/vipatch.txt'), 'w').write('First person=1\nGyro aim=0\n60 FPS=1\n')
        c.run(exe)
        c.until(lambda: c.got[:2] == ['vipatch', 'boot3-moved'], 10, 'started as a first run')
        check(open(c.path('/data/gtavi-60fps/settings-1.x.txt')).read() == old, 'old settings kept as settings-1.x.txt')
        check('layout=moved' in open(c.path('/data/gtavi-60fps/settings.txt')).read(), 'new settings.txt written')
        vip = open(c.path('/data/vi-patch/vipatch.txt')).read()
        check(kv(vip, 'Gyro aim') == '1' and kv(vip, '60 FPS') == '0', 'the 13 tweaks put in again')
        c.stop()

        print('-- no lossless.pack')
        c = Console(tmp, 'nopack', routine, pack=False).run(exe)
        c.until(lambda: 'copy your lossless.pack' in c.notes(), 10, 'tells you the pack is missing')
        c.until(lambda: 'VI-Patch tweaks only' in c.notes(), 10, 'VI-Patch tweaks only')
        check(c.got == ['vipatch'], 'VI-Patch sent, no boot3')
        if real:
            c.game(True)
            c.until(lambda: masks(c) == [0x44] * 5, 10, 'first person still moved without frame generation')
        c.stop()

        print('-- another launcher running')
        c = Console(tmp, 'twice', routine)
        open(c.path('/data/lpz/auto.pid'), 'w').write('999 1000 %d\n' % int(time.time()))
        c.run(exe)
        check(c.proc.wait(10) == 1, 'second launcher exits')
        check(c.got == [] and 'already running' in c.notes(), 'nothing sent, says why')
        check(not os.path.exists(c.path('/data/vi-patch/vipatch.txt')), 'VI-Patch settings untouched')
        c.stop()
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    print('test_launcher: ' + ('ok' if not fails else '%d failure(s)' % len(fails)))
    return 1 if fails else 0

if __name__ == '__main__':
    sys.exit(main())
