#!/usr/bin/env python3
"""Native programs (docs/NATIVE.md), without SpriNT: tests/native/mock.c answers for it. The library is compiled as the computer's own compiler
has it, with 64 bits, and with its checks for addresses and for what C leaves open. python3 tests/run_native_tests.py [bin/spform] [bin/spcc].
Copyright (c) 2027 Francis C Bullen. MIT licence."""
import os, re, shutil, subprocess, sys, tempfile, unittest
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); SPFORM, SPCC = [os.path.abspath(a) for a in (sys.argv[1:3] + ['bin/spform', 'bin/spcc'][len(sys.argv[1:3]):])]; del sys.argv[1:3]
TMP = tempfile.mkdtemp(prefix='native'); CC = os.environ.get('CC') or 'cc'
sh = open(os.path.join(HERE, 'scripts/native.sh')).read(); SYSTEM, WITHOUT = [re.search(r'^%s="([^"]*)"' % n, sh, re.M).group(1).split() for n in ('SYSTEM', 'WITHOUT')]
FLAGS = ['-std=gnu99', '-g', '-O1', '-fsanitize=address,undefined', '-fno-sanitize=alignment', '-D__SPRINT64__', '-I' + TMP + '/inc', '-include', TMP + '/inc/native.h']
def run(*a, **k): return subprocess.run(a, capture_output=True, text=True, errors='replace', **k)
def library():
    os.makedirs(TMP + '/inc'); os.makedirs(TMP + '/o'); lib = os.path.join(HERE, 'lib'); objs = []
    for f in sorted(os.listdir(lib)):
        n, e = os.path.splitext(f)
        if e == '.h' and n not in SYSTEM: shutil.copy(os.path.join(lib, f), TMP + '/inc')
    for f in sorted(os.listdir(lib)):
        n, e = os.path.splitext(f)
        if e != '.c' or n in WITHOUT: continue
        r = run(CC, *FLAGS, '-Wall', '-Wno-misleading-indentation', '-Wno-parentheses', '-Wno-dangling-else', '-Wno-unused', '-Wno-multistatement-macros', '-Wno-char-subscripts', '-Wno-missing-braces', '-Wno-comment', '-c', os.path.join(lib, f), '-o', TMP + '/o/%s.o' % n)
        assert not r.returncode, r.stderr
        bad = [l for l in r.stderr.split('\n') if 'pointer' in l and ('cast' in l or 'different size' in l)]; assert not bad, bad
        objs.append(TMP + '/o/%s.o' % n)
    subprocess.run(['ar', 'rcs', TMP + '/l.a'] + objs, check=True)
    for f in ('mock', 'find'): r = run(CC, *(FLAGS if f == 'find' else ['-g', '-w']), '-c', os.path.join(HERE, 'tests/native', f + '.c'), '-o', TMP + '/%s.o' % f); assert not r.returncode, r.stderr
class Native(unittest.TestCase):
    @classmethod
    def setUpClass(c): library()
    @classmethod
    def tearDownClass(c): shutil.rmtree(TMP)
    def program(self, files, events='quit\n', name='T'):
        d = tempfile.mkdtemp(dir=TMP)
        for n, t in files.items(): open(os.path.join(d, n), 'wb').write(t if isinstance(t, bytes) else t.encode('latin1'))
        r = run(SPFORM, '-L' + os.path.join(HERE, 'lib'), '-native', os.path.join(d, name + '.PRJ')); self.assertEqual(r.returncode, 0, r.stderr)
        src = [os.path.join(d, l) for l in open(os.path.join(d, 'NATIVE.TXT')).read().split('\n')[1:] if l]; open(os.path.join(d, 'n.c'), 'w').write('const char _prog_name[] = "T";\n')
        r = run(CC, *FLAGS, '-w', '-I' + d, '-include', TMP + '/inc/gem.h', '-o', os.path.join(d, 'prog'), '-x', 'c', *src, os.path.join(d, 'n.c'), '-x', 'none', TMP + '/find.o', TMP + '/mock.o', TMP + '/l.a', '-lm'); self.assertEqual(r.returncode, 0, r.stderr)
        open(os.path.join(d, 'events'), 'w').write(events); r = run(os.path.join(d, 'prog'), cwd=d, env=dict(os.environ, MOCK='events', ASAN_OPTIONS='detect_leaks=0'), timeout=60)
        self.assertEqual(r.returncode, 0, r.stderr); self.assertNotIn('runtime error', r.stderr); return r.stdout.split('\n')
    def example(self, name, events):
        d = os.path.join(HERE, 'examples', name); return self.program({f: open(os.path.join(d, f), 'rb').read() for f in os.listdir(d) if f.rsplit('.', 1)[-1] in ('C', 'H', 'FRM', 'PRJ', 'IMG') and f not in ('FORMS.H', 'FORMS.C')}, events, name.upper())
    def test_calculator(self): self.assertIn('936', ' '.join(self.example('calc', 'click 24 92\nclick 64 92\nclick 144 92\nclick 24 156\nclick 64 156\nclick 104 188\nquit\n')))
    def test_calendar(self): o = self.example('calendar', 'click 100 100\nkey 0x5000\nclick 200 120\nquit\n'); self.assertTrue(any('January 2027' in l for l in o), o); self.assertTrue(any(l.startswith('362,') and l.endswith(' 1') for l in o), o)
    def test_other_examples(self):
        for n in ('clock', 'primes', 'desktop'):
            with self.subTest(n): self.example(n, 'click 60 50\nclick 100 100\nkey 0x5000\nquit\n')
    def test_parts(self):
        main = r'''#include <stdio.h>
#include <string.h>
#include "FORMS.H"
#include <formlow.h>
#include <icon.h>
#include <image.h>
#include <date.h>
#include <sound.h>
#include <text.h>
#include <tos.h>
IMAGE *_picture(const PICTURE_ *t);
void go(FORM *f, CONTROL *c)
{
    IMAGE *im; int i; char b[60]; SOUND *s; DTA d; Text t; unsigned long sum = 0;
    app_colours = 16; im = _picture((const PICTURE_ *)&pic_folder); for (i = 0; i < im->h * im->words * 2; i++) sum = sum * 31 + ((unsigned char *)im->bits[0])[i] & 0xffffff;
    printf("picture %d %d %d %lx\n", im->w, im->h, im->n, sum); printf("own %s\n", main_pic.text); im = _image_of(&main_pic); printf("%d %d\n", im->w, im->h);
    printf("%ld %s\n", date_parse("24.12.2026"), date_format(date_parse("2026-12-24"), "%A, %d %B %y, week %W", b, 60)); printf("%d\n", date_parse("x") == DATE_NONE);
    s = sound_new(1000, 22050, 16, 2); for (i = 0; i < 1000; i++) { sound_set(s, i, 0, i * 30); sound_set(s, i, 1, -i * 30); } sound_save(s, "T.WAV"); sound_free(s); s = sound_load("T.WAV");
    printf("%ld %ld %d %d\n", s->frames, s->rate, sound_get(s, 999, 0), sound_get(s, 999, 1)); printf("%d %d\n", (int)sizeof d, (int)((char *)&d.d_length - (char *)&d)); fflush(stdout);
    (void)t; (void)f; (void)c;
}
'''
        img = bytes([0, 1, 0, 8, 0, 1, 0, 1, 1, 116, 1, 116, 0, 16, 0, 2]) + bytes([0x80, 2, 0xff, 0x01, 0x80, 2, 0x80, 0xff])
        o = self.program({'M.C': main, 'X.IMG': img, 'MAIN.FRM': '; SpIDE form\nform main "Test" window 168 208\nimage pic 8 48 32 24 "X.IMG"\n', 'T.PRJ': 'project "T"\nversion "1.0"\ntype c\nforms 1\ninit go\nfile "M.C"\nfile "MAIN.FRM"\n'})
        self.assertEqual(o[1:7], ['own X.IMG', '16 2', '20811 Thursday, 24 December 2026, week 52', '1', '1000 22050 29970 -29970', '44 26'], o); self.assertTrue(o[0].startswith('picture 32 32 1 '), o)
    def test_warning(self):
        d = tempfile.mkdtemp(dir=TMP); p = os.path.join(d, 'a.c'); open(p, 'w').write('#include <stdint.h>\nlong a; int b; intptr_t c;\nint main(int n, char **v)\n{\n a = (long)v;\n b = (int)v;\n c = (intptr_t)v;\n a = (long)c;\n b = (int)(v + 1 - v);\n return !(uintptr_t)v;\n}\n')
        r = run(SPCC, '-quiet', '-w64', '-L' + os.path.join(HERE, 'lib'), '-o', os.path.join(d, 'a.s'), p); self.assertEqual(re.findall(r'line (\d+) .*a pointer is stored', r.stderr), ['5', '6'], r.stderr); self.assertEqual(r.returncode, 0)
        self.assertEqual(run(SPCC, '-quiet', '-L' + os.path.join(HERE, 'lib'), '-o', os.path.join(d, 'a.s'), p).stderr, '')
if __name__ == '__main__': unittest.main()
