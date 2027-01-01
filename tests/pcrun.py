#!/usr/bin/env python3
"""Runs a DOS program in Doze's PC, without a screen: pcrun.py PROGRAM.EXE arguments < input. What it prints comes out, and its exit code.
DOZE: where Doze's sources are (../Doze beside this folder if not set). It is a separate program (GPL) that only the tests use."""
import os, subprocess, sys, tempfile, shutil
HERE = os.path.dirname(os.path.abspath(__file__)); DOZE = os.path.abspath(os.environ.get('DOZE', os.path.join(HERE, '..', '..', 'Doze')))
HOST = os.path.join(DOZE, 'build', 'host386'); IMG = os.path.join(DOZE, 'build', 'cc86.img')
def image():
    if os.path.exists(IMG): return
    d = tempfile.mkdtemp(); c = os.path.join(d, 'c'); shutil.copytree(os.path.join(DOZE, 'disk', 'c'), c)
    open(os.path.join(c, 'AUTOEXEC.BAT'), 'w').write('@ECHO OFF\r\nPATH C:\\FDOS;C:\\\r\nCALL GO.BAT\r\n'); open(os.path.join(c, 'GO.BAT'), 'w').write('@ECHO OFF\r\n:A\r\nCHOICE /C:Y /T:Y,1 > NUL\r\nIF NOT EXIST D:\\RUN__.BAT GOTO A\r\nD:\r\nRUN__.BAT\r\n')
    subprocess.run([sys.executable, os.path.join(DOZE, 'tools', 'mkdisk.py'), IMG + str(os.getpid()), '12', os.path.join(DOZE, 'disk/boot/mbr.bin'), os.path.join(DOZE, 'disk/boot/fat16.bin'), c], check=True, stdout=subprocess.DEVNULL); os.rename(IMG + str(os.getpid()), IMG); shutil.rmtree(d)
def run(prog, args, inp, cwd='.'):
    image()
    for n in ('DONE__', 'OUT__', 'IN__'):
        if os.path.exists(os.path.join(cwd, n)): os.remove(os.path.join(cwd, n))
    open(os.path.join(cwd, 'IN__'), 'w', encoding='latin1', newline='').write(inp.replace('\n', '\r\n'))
    line = ' '.join([os.path.splitext(os.path.basename(prog))[0]] + ['"%s"' % a if ' ' in a else a for a in args])
    open(os.path.join(cwd, 'RUN__.BAT'), 'w', newline='').write('@ECHO OFF\r\n%s < IN__ > OUT__\r\nECHO %%ERRORLEVEL%% > DONE_0\r\nREN DONE_0 DONE__\r\n' % line)
    p = subprocess.run([HOST, IMG], input='run 20\nuntil DONE__\n', capture_output=True, text=True, errors='replace', env=dict(os.environ, SHARE=os.path.abspath(cwd)))
    d = os.path.join(cwd, 'DONE__')
    if not os.path.exists(d): return (open(os.path.join(cwd, 'OUT__'), encoding='latin1').read() if os.path.exists(os.path.join(cwd, 'OUT__')) else ''), 99, p.stdout[-600:] + p.stderr[-600:]
    return open(os.path.join(cwd, 'OUT__'), encoding='latin1', newline='').read(), int(open(d).read().strip() or 0), p.stderr
if __name__ == '__main__':
    o, rc, e = run(sys.argv[1], sys.argv[2:], sys.stdin.read() if not sys.stdin.isatty() else ''); sys.stdout.reconfigure(encoding='latin1', newline=''); sys.stdout.write(o); sys.stderr.write(e); sys.exit(rc)
