#!/usr/bin/env python3
"""Runs SPTEST.REX with STREX's own interpreter (its host build) against SpIDE on the simulated Atari. This program is REXXD and
passes the commands on; what SpIDE starts runs on a second simulated Atari.    bridge.py RX   (after make and make build/emu68)
Copyright (c) 2026 Francis C Bullen. MIT licence."""
import os, re, shutil, socket, subprocess, sys, tempfile, threading
HERE = os.path.dirname(os.path.abspath(__file__)); TOP = os.path.dirname(os.path.dirname(HERE)); RX = os.path.abspath(sys.argv[1])
C = tempfile.mkdtemp(prefix='spc'); S = tempfile.mkdtemp(prefix='strex'); ports = {}
shutil.copytree(os.path.join(TOP, 'atari', 'LIB'), os.path.join(C, 'LIB')); os.mkdir(os.path.join(C, 'TEST')); os.mkdir(os.path.join(C, 'CLIPBRD'))
for f in 'SPIDE.PRG', 'SPASM.TTP', 'SPCC.TTP': shutil.copy(os.path.join(TOP, 'atari', f), C)
for f in 'WIDGET.PRJ', 'WIDGET.C', 'MAIN.FRM', 'ASK.FRM': shutil.copy(os.path.join(TOP, 'tests', 'gui', 'widgets', f), os.path.join(C, 'TEST'))
class Atari:
    def __init__(self, port, prog, cwd):
        self.fifo = os.path.join(S, port + '.in'); os.mkfifo(self.fifo); self.lock = threading.Lock()
        self.p = subprocess.Popen([os.path.join(TOP, 'build', 'emu68'), '-max', '60000', '-gem', self.fifo, prog], cwd=cwd, stdout=subprocess.PIPE, env=dict(os.environ, EMU_MULTI='1', EMU_MINT='1', EMU_REXX='1'))
        self.f = open(self.fifo, 'wb', buffering=0); self.port = port; ports[port] = self; serve(port, self.client)
    def send(self, cmd):
        with self.lock:
            try: self.f.write(b'rexxany ' + cmd + b'\n')
            except BrokenPipeError: self.gone(); return 20, b''
            out = b''
            while True:
                l = self.p.stdout.readline()
                if not l: self.gone(); return 20, b''
                m = re.search(rb'\x01RC (-?\d+) (\d+)\n$', l)
                if m: break
                r = re.search(rb'SHEL_WRITE 1 1 100 (\S+)', l)
                if r: start(r[1].decode())
            res = self.p.stdout.read(int(m[2]))
            if cmd == b'QUIT' and m[1] == b'0': self.f.close(); self.gone()
            return int(m[1]), res
    def gone(self): ports.pop(self.port, None)
    def client(self, c):
        f = c.makefile('rwb'); l = f.readline().split()
        if len(l) == 3: rc, res = self.send(f.read(int(l[2]))); f.write(b'RC %d %d\n' % (rc, len(res) if l[1] == b'1' and not rc else -1) + (res if l[1] == b'1' and not rc else b'')); f.flush()
        f.close(); c.close()
def start(path):
    p = path.replace('C:\\', '').replace('\\', '/'); name = os.path.splitext(os.path.basename(p))[0]
    if name + '.1' not in ports: Atari(name + '.1', os.path.basename(p), os.path.join(C, os.path.dirname(p)))
def serve(name, client):
    s = socket.socket(socket.AF_UNIX); s.bind(os.path.join(S, name)); s.listen(8)
    def loop():
        while True: c, _ = s.accept(); threading.Thread(target=client, args=(c,), daemon=True).start()
    threading.Thread(target=loop, daemon=True).start()
def rexxd(c): f = c.makefile('rwb'); l = f.readline().split(); f.write(b'OK\n' if l[0] == b'LOOK' and l[1].decode() in ports else b'NO\n'); f.flush(); f.close(); c.close()
serve('REXXD', rexxd); Atari('SPIDE.1', 'SPIDE.PRG', C)
r = subprocess.run([RX, os.path.join(HERE, 'SPTEST.REX'), 'C:'], cwd=C, env=dict(os.environ, STREX_DIR=S)).returncode
for a in list(ports.values()): a.p.kill()
shutil.rmtree(C, True); shutil.rmtree(S, True); sys.exit(r)
