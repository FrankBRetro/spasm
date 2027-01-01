#!/usr/bin/env python3
"""Tests for the form library, the debugger and SpIDE: everything is built from the sources, then run on the simulated
Atari in tests/emu, driven by the scripts in tests/gui.   run_gui_tests.py SPASM SPCC SPFORM EMU68"""
import glob, os, re, shutil, subprocess, sys, tempfile, unittest
HERE = os.path.dirname(os.path.abspath(__file__)); TOP = os.path.dirname(HERE); LIB = os.path.join(TOP, 'lib')
SPASM, SPCC, SPFORM, EMU = [os.path.abspath(a) for a in sys.argv[1:5]]
WORK = tempfile.mkdtemp(prefix='spide')
def run(cmd, cwd, **env): return subprocess.run([str(c) for c in cmd], cwd=cwd, env=dict(os.environ, **env), stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=600)
def must(cmd, cwd):
    r = run(cmd, cwd)
    if r.returncode: sys.exit('%s\n%s' % (' '.join(map(str, cmd)), r.stdout.decode('latin-1')))
def tool(out, src, *opts): must([SPCC, '-quiet', '-L' + LIB, '-o', out + '.s'] + sorted(glob.glob(os.path.join(TOP, src, '*.c'))), WORK); must([SPASM, '-quiet', '-nosym', '-DSTACK=49152', '-Ftos', '-tos-flags=7', '-o', out, out + '.s'], WORK)
def project(where, prj, out, *opts): must([SPFORM, '-L' + LIB, prj], where); must([SPCC, '@BUILD.RSP'], where); must([SPASM, '-quiet', '-align', '-Ftos', *opts, '-o', out, 'BUILD.S'], where)
def upper(src, dst):
    os.makedirs(dst, exist_ok=True)
    for f in glob.glob(src): shutil.copy(f, os.path.join(dst, re.sub(r'^(.*)\.c$', lambda m: m[0].upper(), os.path.basename(f))))      # names in SPIDE.PRJ are the Atari's

def write(d, f, s, how='w'):
    with open(os.path.join(d, f), how) as h: h.write(s)

class Gui(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tool('SPCC.TTP', 'cc'); tool('SPASM.TTP', 'src')
        upper(os.path.join(TOP, 'ide', '*'), os.path.join(WORK, 'ide')); project(os.path.join(WORK, 'ide'), 'SPIDE.PRJ', 'SPIDE.PRG', '-nosym', '-DSTACK=24576', '-tos-flags=7')
    def ide(self, script, files=(), choice='', folder='P', tools=2, code='', mode='', args=(), **env):
        d = tempfile.mkdtemp(dir=WORK); p = os.path.join(d, 'P'); os.mkdir(p); os.mkdir(os.path.join(d, 'CLIPBRD'))
        shutil.copytree(LIB, os.path.join(d, 'LIB')); os.mkdir(os.path.join(d, 'My own projects'))
        for f in ('SPCC.TTP', 'SPASM.TTP', 'ide/SPIDE.PRG'): shutil.copy(os.path.join(WORK, f), d)
        if script == 'pc.txt':                  # the PC's tools and library, and the folder that Doze shows as drive D:
            for f, src, more in ('SPCC86.TTP', ('cc/cc.c', 'cc/pp.c', 'cc/parse.c', 'cc/bas.c', 'cc/fp.c', 'cc86/*.c'), ('-DSPCC86', '-Icc', '-Icc86')), ('SPASM86.TTP', ('src86/asm86.c',), ()):
                if not os.path.exists(os.path.join(WORK, f)): must([SPCC, '-quiet', '-Llib', *more, '-o', os.path.join(WORK, 't.s'), *sum((sorted(glob.glob(os.path.join(TOP, g))) for g in src), [])], TOP); must([SPASM, '-quiet', '-align', '-nosym', '-DSTACK=49152', '-Ftos', '-o', os.path.join(WORK, f), os.path.join(WORK, 't.s')], TOP)
                shutil.copy(os.path.join(WORK, f), d)
            upper(os.path.join(TOP, 'libpc', '*'), os.path.join(d, 'LIBPC')); os.makedirs(os.path.join(d, 'DOZE', 'DRIVE_D'))
        if script == 'image.txt': p = os.path.join(p, 'PIC'); os.mkdir(p)
        for f in files: shutil.copy(os.path.join(HERE, 'gui', 'ide', f), p)
        with open(os.path.join(HERE, 'gui', 'ide', script)) as h: write(d, 'script', re.sub(r'(?m)^at (\d+) (\d+)$', lambda m: 'near %d %s Select' % (int(m[1]) + 10 * tools, m[2]), h.read()).replace('clicktext CHOICE', 'key Down\n' * (1 if choice == '68030' else 5) + 'key Return' if choice in ('68030', 'PC GEM, 386') else 'clicktext CHOICE').replace('CHOICE', choice).replace('CODE', code).replace('clicktext MODE\n', 'clicktext %s\n' % mode if mode else ''))
        r = run([EMU, '-max', 60000, '-gem', 'script', 'SPIDE.PRG', *args], d, **env)
        self.assertEqual(r.returncode, 0, r.stdout.decode('latin-1')); self.assertNotIn(b'left open', r.stdout)
        p = os.path.normpath(os.path.join(d, folder)); own = [q for q in os.listdir(p) if os.path.exists(os.path.join(p, q, q + '.PRJ'))]          # a new project has made its own folder
        if own: p = os.path.join(p, own[0])
        self.where = p; return lambda f: open(os.path.join(p, f), 'rb').read().decode('latin-1').replace('\r\n', '\n')
    def demo(self, **env):
        d = os.path.join(WORK, 'demo'); shutil.rmtree(d, True); shutil.copytree(os.path.join(HERE, 'gui'), d, ignore=shutil.ignore_patterns('ide')); project(d, 'DEMO.PRJ', 'DEMO.PRG')
        r = run([EMU, '-gem', 'demo.txt', 'DEMO.PRG'], d, **env); self.assertEqual(r.returncode, 0, r.stdout.decode('latin-1'))
    def widgets(self, scripts, debug=False, font=None, **env):
        d = tempfile.mkdtemp(dir=WORK); shutil.copytree(os.path.join(HERE, 'gui', 'widgets'), d, dirs_exist_ok=True); os.makedirs(os.path.join(d, 'FILES', 'SUB'))
        for f in ('ONE.TXT', 'TWO.DOC', 'SUB/THREE.TXT'): write(d, 'FILES/' + f, '')
        must([SPFORM, *(['-g'] if debug else []), '-L' + LIB, 'WIDGET.PRJ'], d); must([SPCC, '@BUILD.RSP'], d); must([SPASM, '-quiet', '-align', '-Ftos', *(['-dbg=BUILD.DBG'] if debug else []), '-o', 'WIDGET.PRG', 'BUILD.S'], d)
        if debug: write(d, 'BUILD.DBG', 'B 7 WIDGET.C\n', 'a')
        text = ''
        for f in scripts:
            with open(os.path.join(d, f)) as h: text += h.read()
        write(d, 'script', '\n'.join(l for l in text.split('\n') if not l.startswith('shot'))); r = run([EMU, '-max', 4000, '-gem', 'script', 'WIDGET.PRG'], d, **({'EMU_FONT': font} if font else {}), **env)
        self.assertEqual(r.returncode, 0, r.stdout.decode('latin-1')); self.assertNotIn(b'left open', r.stdout)
    def built(self, folder, prj, change=lambda s: s):
        d = tempfile.mkdtemp(dir=WORK); shutil.copytree(os.path.join(HERE, 'gui', folder), d, dirs_exist_ok=True)
        with open(os.path.join(d, prj)) as h: s = change(h.read())
        write(d, prj, s); project(d, prj, 'X.PRG'); return d
    def script(self, d, text, **env): write(d, 'script', text); r = run([EMU, '-max', 4000, '-gem', 'script', 'X.PRG'], d, **env); self.assertEqual(r.returncode, 0, r.stdout.decode('latin-1')); self.assertNotIn(b'left open', r.stdout); return r.stdout.decode('latin-1')
    # documents: scrolling moves what is there and draws the rest; it must look like a new drawing
    def test_scrolling(self):
        d = self.built('draw', 'DRAW.PRJ'); steps = ['key Down\nkey Down\nkey Right\nkey Down\nkey Left\nkey ShiftDown\nkey Down\nkey ShiftUp\nkey Up', 'clicktext Go', 'key Up\nkey Right', 'drag 300 49 340 60\nkey Down\nkey Right\ndrag 610 380 560 300\nkey Down\nkey ShiftDown\nkey ShiftRight', 'click 560 80\nkey ShiftLeft', 'drag 560 150 560 200']
        for env in {}, {'EMU_MONO': '1'}, {'EMU_FONT': '10x20'}, {'EMU_FONT': '8x8'}, {'EMU_FONT': 'prop'}:
            self.script(d, 'expect Row 0\n' + ''.join('%s\nshot %da.ppm\nkey ^R\nshot %db.ppm\n' % (s, i, i) for i, s in enumerate(steps) if not env.get('EMU_FONT') or i < 3) + 'close\n', EMU_MULTI='1', **env)
            for i in range(len(steps)):
                a, b = [open(os.path.join(d, '%d%s.ppm' % (i, c)), 'rb').read() for c in 'ab']; self.assertEqual(a, b, (env, i))
    def test_documents(self):
        d = self.built('docs', 'DOCS.PRJ'); write(d, 'F.TXT', ''.join('Line %d of the file\r\n' % i for i in range(1, 501)), 'w')
        for env in {'EMU_MULTI': '1'}, {'EMU_MULTI': '1', 'EMU_FONT': '10x20'}:
            self.script(d, 'expect Untitled\ntype Hello there\nexpect *Untitled\nkey ^O\ntype F.TXT\nkey Return\nexpect F.TXT\nexpect Line 1 of\nkey Down\nabsent Line 1 of\nexpect Line 2 of\nkey ShiftHome\nexpect Line 500 of\nkey Home\nexpect Line 1 of\nmenu File|Save as\nkey Esc\ntype N.TXT\nkey Return\nexpect N.TXT\nkey ^U\nexpect Hello there\nkey ^Q\nexpect Save the changes\nclicktext Cancel\nexpect Hello\nkey ^Q\nclicktext Discard\n', **env)
            with open(os.path.join(d, 'F.TXT'), 'rb') as a, open(os.path.join(d, 'N.TXT'), 'rb') as b: self.assertEqual(a.read(), b.read())
            os.remove(os.path.join(d, 'N.TXT'))
    def start(self, d, script, *args):          # started with file names, as when they are dropped on its icon
        write(d, 'script', script); r = run([EMU, '-max', 4000, '-gem', 'script', 'X.PRG', *args], d, EMU_MULTI='1'); self.assertEqual(r.returncode, 0, r.stdout.decode('latin-1'))
    def test_files_given_at_start(self):
        with open(os.path.join(LIB, 'newdocb.txt')) as h: basic = h.read()
        form = 'form main "Notes" document 480 256 open=main_open key=main_key draw=main_draw load=main_load save=main_save\n'
        for kind in 'documents', 'document':
            for start in '', 'init begin\n':     # the project's own start routine shows the form: the same
                d = tempfile.mkdtemp(dir=WORK); write(d, 'MAIN.FRM', form); write(d, 'N.BAS', basic + ('PROCEDURE begin\n  main.show\nRETURN\n' if start else '')); os.mkdir(os.path.join(d, 'SUB'))
                write(d, 'N.PRJ', 'project "N"\ntype basic\nforms 1\nkind %s\nmultitask 1\n%sfile "N.BAS"\nfile "MAIN.FRM"\nmenu "File"\n item "New\\t^N" click=doc_menu_new\n item "Quit\\t^Q" click=app_quit\n' % (kind, start)); project(d, 'N.PRJ', 'X.PRG')
                write(d, 'A.TXT', 'Alpha\r\n'); write(d, 'SUB/B.TXT', 'Beta\r\n')
                with self.subTest((kind, start)):
                    self.start(d, 'expect Untitled\nkey ^Q\n'); self.start(d, 'expect A.TXT\nexpect Alpha\nabsent Untitled\nkey ^Q\n', 'A.TXT')
                    self.start(d, 'expect B.TXT\nexpect Beta\nabsent Untitled\nkey ^Q\n', 'C:\\SUB\\B.TXT')
                    self.start(d, 'expect cannot be opened\nkey Return\nexpect Untitled\nkey ^Q\n', 'NONE.TXT')
                    if kind == 'documents': self.start(d, 'expect A.TXT\nexpect B.TXT\nexpect Beta\nabsent Untitled\nkey ^N\nexpect Untitled\nkey ^Q\n', 'A.TXT', '\\SUB\\B.TXT')
                    else: self.start(d, 'expect A.TXT\nabsent B.TXT\nkey ^Q\n', 'A.TXT', '\\SUB\\B.TXT')
    def test_shortcut_without_window(self):     # the last window is gone, the program still runs: its menu's keys must work
        d = self.built('docs', 'DOCS.PRJ')
        for env in {}, {'EMU_MULTI': '1'}: self.script(d, 'expect Untitled\nclose\nabsent Untitled\nkey ^N\nexpect Untitled\nclose\nabsent Untitled\nkey ^Q\n', **env)
    def test_single_document(self):
        d = self.built('docs', 'DOCS.PRJ', lambda s: s.replace('kind documents', 'kind document')); write(d, 'F.TXT', 'One\r\nTwo')
        self.script(d, 'type abc\nkey ^O\ntype F.TXT\nkey Return\nexpect Save the changes\nclicktext Cancel\nexpect *Untitled\nabsent F.TXT\nkey ^O\ntype F.TXT\nkey Return\nclicktext Discard\nexpect F.TXT\nabsent Untitled\nkey ^O\ntype NONE.TXT\nkey Return\nexpect be read\nclicktext OK\nexpect Two\ntype !\nclose\nexpect Save the changes\nclicktext Save\n', EMU_MULTI='1')
        with open(os.path.join(d, 'F.TXT'), 'rb') as a: self.assertEqual(a.read(), b'One\r\nTwo!')
    # the same scripts as for C, with the programs written in BASIC
    def test_basic_documents(self):
        d = self.built('basic', 'DOCS.PRJ'); write(d, 'F.TXT', ''.join('Line %d of the file\r\n' % i for i in range(1, 501)))
        self.script(d, 'expect Untitled\ntype Hello there\nexpect *Untitled\nkey ^O\ntype F.TXT\nkey Return\nexpect F.TXT\nexpect Line 1 of\nkey ShiftHome\nexpect Line 500 of\ntype !\nmenu File|Save as\nkey Esc\ntype N.TXT\nkey Return\nexpect N.TXT\nkey ^U\nexpect Hello there\ntype , too\nexpect Hello there, too\nkey ^Q\nclicktext Discard\n', EMU_MULTI='1')
        with open(os.path.join(d, 'F.TXT'), 'rb') as a, open(os.path.join(d, 'N.TXT'), 'rb') as b: self.assertEqual(a.read()[:-2] + b'!\r\n', b.read())
        r = self.build_error(d, 'DOCS.BAS', lambda s: s.replace('PROCEDURE main_save', 'PROCEDURE main_sve')); self.assertIn('there is no PROCEDURE main_save', r)
    def build_error(self, d, f, change): s = open(os.path.join(d, f)).read(); write(d, f, change(s)); r = run([SPCC, '@BUILD.RSP'], d); write(d, f, s); self.assertNotEqual(r.returncode, 0); return r.stdout.decode('latin-1')
    def test_basic_form(self):
        d = self.built('basform', 'DEMO.PRJ'); t = open(os.path.join(d, 'demo.txt')).read().replace('menu Options|Sound', 'menu Options|Sound\nalert 2')
        for env in {}, {'EMU_MONO': '1'}: self.script(d, t, **env)
        d = self.built('basform', 'DEMO.PRJ', lambda s: s.replace('forms 1', 'forms 1\nmultitask 1')); write(d, 'script', 'menu Options|Sound\nexpect folded\nclicktext Yes\nexpect the index 4\nclicktext Stop\n'); r = run([EMU, '-max', 500, '-gem', 'script', 'X.PRG'], d, EMU_MULTI='1'); self.assertEqual(r.returncode, 1, r.stdout); self.assertNotIn(b'left open', r.stdout)
        for bad, line, text in ('PRINT "x"', 6, 'text screen'), ('main_inof.text$="x"', 6, 'no form or object main_inof'), ('main_info=5', 6, 'main_info.text$'), ('DOCSIZE 5,5', 6, 'documents'), ('main_info.text$=5', 6, 'text is needed'): r = self.build_error(d, 'DEMO.BAS', lambda s: s.replace('main_info.text$="Opened"', bad)); self.assertIn('line %d of' % line, r); self.assertIn(text, r)
    def test_mixed_languages(self):             # callbacks of one window in BASIC, C and assembler, calling each other
        d = self.built('mixed', 'DEMO.PRJ'); self.script(d, 'expect Opened\ntype  ST\nexpect Atari ST\nclicktext Big letters\nexpect 42 C is great, 2.5\nclicktext Green\nexpect Green\nclicktext Half\nexpect Half is 50\n', EMU_MULTI='1')
        r = self.build_error(d, 'PART.C', lambda s: s + 'void half_click(FORM *f, CONTROL *c) { }\n'); self.assertIn('half_click is in "DEMO.BAS" too', r)
    def test_easy(self):
        d = self.built('easy', 'EASY.PRJ'); a = 'clicktext Ask\nexpect Which computer?\ntype  ST\nkey Return\nexpect It is Atari ST\nclicktext Yes\nexpect folded\nclicktext No\nabsent folded\nexpect No\nnear 0 3 Ask\nexpect Work area 320 160\n'
        self.script(d, 'expect Run 1\n' + a + 'clicktext Every\nidle 5\nexpect Tick 3\ndrag 300 110 200 50\nshot a.ppm\nkey ^Q\n', EMU_MULTI='1'); self.script(d, 'expect Run 2\nshot b.ppm\nclicktext Other\nexpect Second\nmenu File|Tile\nexpect Run 2\nkey ^Q\n', EMU_MULTI='1')
        with open(os.path.join(d, 'EASY.INF'), 'rb') as f: self.assertEqual(f.read()[:8], b'runs=2\r\n')
        d = self.built('easybas', 'EASY.PRJ'); self.script(d, 'expect Run 1\n' + a + 'clicktext OK\nclicktext Every\nidle 5\nexpect Tick 3\nkey ^Q\n', EMU_MULTI='1'); self.script(d, 'expect Run 2\nkey ^Q\n', EMU_MULTI='1')
    def test_braces(self):
        s = self.ide('braces.txt')('BRA.C'); self.assertIn('''
/* Click of main_button1 (button): when it is pressed
   f: the form it belongs to
   c: the button, here &main_button1 */
void main_button1_click(FORM *f, CONTROL *c)
{
    int x0=0, y0=0, x1=1, y1=1;
    /* Draws a line.
       x0,y0: where it starts
       x1,y1: where it ends */
    draw_line(x0, y0, x1, y1);
    if (f->x > 5)
    {
        draw_box(1, 2, 3, 4);
    }
}
''', s)
    def test_language_of_each_event(self):      # BASIC, then assembler in its place, and C for another event
        f = self.ide('langs.txt'); self.assertIn('PROCEDURE main_button1_click_old\n  SAY "Basic"', f('MORE.BAS')); self.assertIn('_main_button1_click:\n\tbsr hello', f('ROUTINES.S')); self.assertIn('void main_opened(FORM *f, CONTROL *c)', f('LAN.C')); self.assertIn('type mixed', f('LAN.PRJ'))
    def test_pictures_and_layout(self):         # both kinds of palette look the same; objects follow the size of the window; which is remembered
        for env in {}, {'EMU_MONO': '1'}, {'EMU_FONT': '10x20'}:
            d = self.built('image', 'PIC.PRJ'); self.script(d, 'expect Name:\nshot a.ppm\ntype Hello\nclick 180 150\nexpect Hello\nshot b.ppm\ndrag %s\nexpect Corner\nshot c.ppm\nclicktext Middle\nabsent At right\nshot f.ppm\ntype !\nexpect Hello!\nclicktext Middle\nshot g.ppm\nkey ^Q\n' % ('575 332 625 390' if 'EMU_FONT' in env else '525 308 600 380'), EMU_MULTI='1', **env); self.script(d, 'expect Corner\nshot d.ppm\nclicktext Corner\nshot e.ppm\nkey ^Q\n', EMU_MULTI='1', **env)
    def test_pictures_in_the_designer(self):    # an Image from the toolbox, its events and layout, two pictures, in BASIC; and the program
        f = self.ide('image.txt', ('../image/SUN.IMG', '../image/MONO.IMG')); m = f('MAIN.FRM'); self.assertIn('sizable', m); self.assertIn('image image1 16 8 64 48 "SUN.IMG\\nMONO.IMG" tag=7 across=right down=middle click=main_image1_click', m)
    def test_project_folders(self):             # each new project gets one, beside the last
        self.ide('folders.txt', folder='.', EMU_MULTI='1', EMU_MINT='1'); d = os.path.dirname(self.where); self.assertTrue(all(os.path.exists(os.path.join(d, n, n + '.PRJ')) for n in ('ONE', 'TWO')), os.listdir(d)); self.assertFalse(os.path.exists(os.path.join(d, 'ONE', 'TWO')))
    def test_containers_and_scrolling(self):
        d = self.built('views', 'V.PRJ')
        self.script(d, 'expect At the top\nkey Tab\nabsent At the top\ntype !\nexpect last!\nshot w0.ppm\nclick 487 371\nexpect At the end\nkey Tab\nexpect first\nclose\nexpect 136 136 144\ndrag 490 299 591 349\nexpect 181 181 192\nshot w1.ppm\nclicktext Hide\nabsent Three\nabsent Two\nclicktext Hide\nexpect Three\nshot w2.ppm\n', EMU_MULTI='1')
    def test_window_events(self):
        d = self.built('winev', 'EV.PRJ')
        for env in {'EMU_MULTI': '1'}, {}: self.script(d, 'expect Other 200 x 80\nexpect Other front 1\ndrag 345 175 420 60\nclick 220 250\nexpect Front 1\nexpect Other front 0\nexpect 240 x 128\ndrag 270 135 240 235\nexpect Moves 1\ndrag 420 384 440 394\nexpect 260 x 138, 2\nshot v0.ppm\n' + ('message 34 10 300 72 72\nmessage 35 100 200 330 180\nexpect Icons 2, now 0\nexpect , 3\nshot v1.ppm\n' if env else ''), **env)
    def test_long_names(self):                  # as under a MiNT with the new AES; D: has 8.3 names
        d = self.built('docs', 'DOCS.PRJ'); L = {'EMU_MULTI': '1', 'EMU_MINT': '1', 'EMU_LONG': '1'}; write(d, 'My first long file name.txt', 'Hello\r\nthere\r\n'); os.mkdir(os.path.join(d, 'A folder of mine'))
        self.script(d, 'key ^O\nexpect A folder of mine\nclicktext My first long file name.txt\nshot l0.ppm\nkey Return\nexpect My first long file name.txt\nexpect Hello\ntype X\nkey ^S\nmenu File|Save as\nkey Esc\ntype Another long name.page\nkey Return\nexpect Another long name.page\nmenu File|Save as\nkey Esc\nclicktext ..\nclicktext D:\nkey Esc\ntype My report v1.2.text\nkey Return\nexpect Myreport.tex\nshot l1.ppm\nkey ^Q\n', **L)
        for n in 'My first long file name.txt', 'Another long name.page', 'Myreport.tex': self.assertEqual(open(os.path.join(d, n)).read(), 'Hello\nthere\nX', n)
        f = self.ide('long.txt', folder='My own projects', EMU_LONG='1', EMU_MINT='1'); self.assertTrue(self.where.endswith('A long project name')); self.assertTrue(os.path.exists(os.path.join(self.where, 'Alongpro.PRG')), os.listdir(self.where)); self.assertIn('file "Some more code.c"', f('A long project name.PRJ'))
    def test_command_line(self):                # words from ARGV, a plain command line with quotes, and folders read with and without long names
        d = tempfile.mkdtemp(dir=WORK); os.makedirs(os.path.join(d, 'DD', 'Some folder')); write(d, 'DD/My first long file name.txt', 'x'); write(d, 'DD/page.html', 'x'); write(d, 'DD/A.TXT', 'x')
        write(d, 'A.C', '#include <stdio.h>\nint main(int c, char **v) { int i; for (i = 1; i < c; i++) printf("[%s]", v[i]); printf("\\n"); return 0; }\n')
        write(d, 'B.C', '''#include <tos.h>
#include <folder.h>
#include <stdio.h>
#include <string.h>
static const char env[] = "ARGV=\\0A.TOS\\0My first file.txt\\0two\\0\\0";
static void fit(const char *s) { char b[140]; strcpy(b, s); file_name_fit(b); puts(b); }
int main(void) { FILEINFO *v; int i, n; Pexec(0, "A.TOS", "\\x7f", env); Pexec(0, "A.TOS", "\\x0eone \\"t w o\\" xy", 0); n = folder_read("C:\\\\DD\\\\*.*", &v); for (i = 0; i < n; i++) printf("%s;", v[i].name); puts(""); fit("D:\\\\My report v1.2.text"); fit("C:\\\\My report v1.2.text"); fit("D:\\\\A.TXT"); return 0; }
''')
        for n in 'A', 'B': must([SPCC, '-quiet', '-L' + LIB, '-o', n + '.S', n + '.C'], d); must([SPASM, '-quiet', '-Ftos', '-o', n + '.TOS', n + '.S'], d)
        for env, names, last in ({'EMU_LONG': '1'}, 'Some folder;A.TXT;My first long file name.txt;page.html;', 'My report v1.2.text'), ({}, 'A.TXT;', 'Myreport.tex'):
            r = run([EMU, '-max', 4000, 'B.TOS'], d, **env); self.assertEqual(r.stdout.decode('latin-1').replace('\r', '').split('\n')[:6], ['[My first file.txt][two]', '[one][t w o][xy]', names, 'D:\\Myreport.tex', 'C:\\' + last, 'D:\\A.TXT'])
    def test_window_and_background(self):
        for lang in 'Kind of program', 'BASIC', 'Assembler', 'Mixed': f = self.ide('back.txt', choice=lang, EMU_KB='2600'); self.assertIn('background 640 368\nicon icon1', f('BACK.FRM')); self.assertIn('kind background', f('BAK.PRJ'))
    def test_picture(self):                     # an icon is drawn, saved, opened again from the disk, and shown in a form
        self.ide('picture.txt'); d = open(os.path.join(os.path.dirname(self.where), 'ICON.IMG'), 'rb').read(); self.assertEqual(d[:16], bytes((0, 1, 0, 59, 0, 4, 0, 1, 1, 116, 1, 116, 0, 16, 0, 16)))
    def test_grid(self):                        # cells, their keys and the mouse, a picture on a button; a drawing goes into a file and comes back
        for env in {}, {'EMU_MONO': '1'}, {'EMU_FONT': '8x8'}, {'EMU_FONT': '10x20'}:
            d = self.built('grid', 'GRID.PRJ'); self.script(d, 'type one\nexpect one\nkey Tab\nexpect 0,1 to 0,1\ntype 25\nkey Return\nexpect 1,1 to 1,1\ntype ?\nkey Return\nexpect 1,1 to 1,1 ?\nkey Esc\nkey Up\nkey F2\nkey Backspace\ntype 7\nkey Return\nexpect 27\nshot g1.ppm\n'
                + 'near 0 3 27\nnear 0 2 27\nmenu File|Drawing\nexpect Drawn\nshot g2.ppm\n' + 'key Down\n' * 14 + 'absent one\nshot g3.ppm\nkey ^Q\n', EMU_MULTI='1', **env)
            g = open(os.path.join(d, 'CLIPBRD', 'SCRAP.GEM'), 'rb').read(); self.assertTrue(g.startswith(b'\xff\xff\0\x18') and g.endswith(b'\xff\xff')); self.assertIn(''.join('\0' + c for c in 'Drawn').encode(), g)
    def test_theme(self):                       # EdWord's colours and other looks; what is chosen is kept for all programs, and those that run are told
        d = self.built('theme', 'THEME.PRJ'); inf = os.path.join(d, 'THEME.INF')
        for env in {'EMU_COLOURS': '256'}, {}, {'EMU_MONO': '1'}, {'EMU_FONT': '8x8'}:
            for i, look in enumerate(('Dune 1', 'Pine 2', 'Lavender 3')):
                write(d, 'THEME.INF', look + '\r\n'); out = self.script(d, 'expect Go\nidle\nshot h%d.ppm\nclicktext That\nclicktext Check me\nclicktext Go\nkey ^Q\n' % i, EMU_MULTI='1', **env); self.assertEqual('COLOUR 250' in out, 'EMU_COLOURS' in env)
        write(d, 'THEME.INF', 'Atari 0\r\n')
        out = self.script(d, 'expect Go\nmenu File|Theme\nexpect Colours\nkey Undo\nrexx 0 THEME\nresult =Atari\nrexx 0 THEME Lagoon 2\nrexx 0 THEME\nresult =Lagoon\nrexx 10 THEME Pink\nkey ^Q\n', EMU_MULTI='1', EMU_FONT='10x20', EMU_REXX='1', EMU_COLOURS='256')
        self.assertEqual(open(inf).read().split(), ['Lagoon', '2']); self.assertIn('SHEL_WRITE 7', out); self.assertIn('COLOUR 250 = 690 815 815', out)
        self.script(d, 'expect Go\nmessage %d 0\nidle\nkey ^Q\n' % 0x5448, EMU_MULTI='1', EMU_COLOURS='256')
    NAMES = 'Haiku', 'Windows 95', 'Amiga 1.3', 'Amiga 3', 'Macintosh', 'Platinum', 'Aqua', 'NeXTSTEP', 'RISC OS', 'MagiC', 'PC GEM'
    def test_hints_and_keys(self):              # what an object is for; Tab, Space, the cursor keys, underlined letters and the menus
        d = self.built('looks', 'LOOKS.PRJ')
        for env in {}, {'EMU_MONO': '1'}, {'EMU_FONT': '8x8'}, {'EMU_FONT': '10x20'}, {'EMU_FONT': 'prop'}:
            self.script(d, 'expect Clair de lune\nabsent What the piece\nover 3 0 Clair de lune\nidle 9\nexpect What the piece\nkey a\nidle\nabsent What the piece\nkey Backspace\nkey Help\nexpect What the piece\nkey Tab\nabsent What the piece\nkey Down\nexpect Jazz\n'
                + 'key Space\nkey r\nkey Return\nexpect Rock\nkey AltK\nkey Up\nexpect Jazz\nkey Tab\nkey Down\nkey Tab\nkey Space\nkey Tab\nkey Tab\nkey Up\nkey Up\nkey Tab\nkey ShiftUp\nkey Tab\nkey Down\nkey Alt2\nkey Tab\nkey Right\nabsent Piano\nkey Left\nexpect Piano\nkey ShiftTab\nkey Tab\nkey Tab\nkey Home\n'
                + 'shot k1.ppm\nkey F10\nexpect Show hints\nkey Down\nkey Down\nkey Down\nkey Return\nover 3 0 Clair de lune\nidle 12\nabsent What the piece\nkey F10\nkey Left\nexpect About\nkey Esc\nkey AltP\nexpect Played\nmenu File|Show hints\nkey ^Q\n', EMU_MULTI='1', EMU_COLOURS='16', **env)
        self.script(d, 'expect Clair de lune\nkey Tab\nkey Tab\nkey Tab\nkey Tab\nkey Tab\nkey Tab\nkey Tab\nkey Down\nkey Undo\nabsent Clair de lune\n', EMU_MULTI='1')         # a table lets Undo through
        self.assertIn('hints 1', open(os.path.join(d, 'LOOK.INF')).read().replace('=', ' ').lower())
    def test_looks(self):                       # each on every kind of screen, and its file window with the mouse and the keyboard
        d = self.built('looks', 'LOOKS.PRJ'); os.makedirs(os.path.join(d, 'DEMO', 'LETTERS')); write(d, 'DEMO/ONE.TXT', ''); write(d, 'DEMO/LETTERS/TWO.TXT', '')
        for look in self.NAMES:
            write(d, 'THEME.INF', look + ' 0\r\n')
            for env in {'EMU_COLOURS': '256'}, {}, {'EMU_MONO': '1'}, {'EMU_FONT': '8x8', 'EMU_COLOURS': '256'}:
                with self.subTest(look=look, **env):
                    out = self.script(d, 'expect Clair de lune\nclicktext Better\nclicktext Loop\nclicktext Violin\nclicktext Cover\nidle\nexpect On page 2\nshot l.ppm\nkey ^Q\n', EMU_MULTI='1', **env); self.assertEqual('COLOUR 249' in out, 'EMU_COLOURS' in env)
            both = look in ('Aqua', 'NeXTSTEP')
            self.script(d, 'menu File|Open\nexpect ONE.TXT\nclicktext LETTERS%s\nexpect TWO.TXT\nclicktext TWO.TXT 2\nexpect LETTERS\\TWO.TXT\nkey Return\nmenu File|Open\nexpect TWO.TXT\nkey ShiftTab\nkey Home\nkey Down\nkey Return\nexpect LETTERS\\TWO.TXT\nkey Return\nmenu File|Open\nkey ShiftTab\nkey Home\nkey Return\nexpect ONE.TXT\nkey Undo\nkey ^Q\n' % ('' if both else ' 2'), EMU_MULTI='1', EMU_COLOURS='256')
    def test_shapes(self):                      # with all pixels of the Mac's display: every look, also with small letters; what changes and changes back leaves nothing behind
        d = self.built('looks', 'LOOKS.PRJ'); write(d, 'THEME.INF', 'Aqua 0\r\n'); self.assertNotIn('SHAPES', self.script(d, 'expect Clair de lune\nkey ^Q\n', EMU_MULTI='1', EMU_COLOURS='256', EMU_SHAPES='2'))          # for the 68000: not in it
        d = self.built('looks', 'LOOKS.PRJ', lambda s: s.replace('type c\n', 'type c\ncpu 68030\n')); mac = dict(EMU_CPU='68030', EMU_MULTI='1', EMU_COLOURS='256', EMU_SHAPES='2'); pic = lambda n: open(os.path.join(d, n), 'rb').read()
        twice = 'clicktext Loop\nclicktext Better\nclicktext Cover\nidle\nexpect On page 2\nshot b.ppm\nclicktext Loop\nclicktext Good\nclicktext Notes\nidle\nexpect Cello\nshot c.ppm\nkey ^Q\n'
        for look in self.NAMES:
            write(d, 'THEME.INF', look + ' 0\r\n')
            for env in {}, {'EMU_FONT': '8x8'}:
                with self.subTest(look=look, **env):
                    out = self.script(d, 'expect Clair de lune\nclicktext Good\nidle\nshot a.ppm\n' + twice, **mac, **env); self.assertIn('SHAPES', out); self.assertNotEqual(pic('a.ppm'), pic('b.ppm')); self.assertEqual(pic('a.ppm'), pic('c.ppm'))
        write(d, 'THEME.INF', 'Atari 0\r\n'); self.assertNotIn('SHAPES', self.script(d, 'expect Clair de lune\nkey ^Q\n', **mac))          # the Atari's own is made of boxes
        # SVG beside the pictures: only if the project wants it, and only where there are shapes
        write(d, 'NEW.SVG', '<svg viewBox="0 0 16 16"><circle cx="8" cy="8" r="7"/></svg>'); write(d, 'THEME.INF', 'Haiku 0\r\n'); self.assertNotIn('SVG', self.script(d, 'expect Clair de lune\nkey ^Q\n', **mac))
        must([SPFORM, '-L' + LIB, '-with=svg', 'LOOKS.PRJ'], d); must([SPCC, '@BUILD.RSP'], d); must([SPASM, '-quiet', '-align', '-Ftos', '-o', 'X.PRG', 'BUILD.S'], d)
        self.assertRegex(self.script(d, 'expect Clair de lune\nshot a.ppm\nkey ^Q\n', **mac), r'SVG \d\d \d\d %d 1\n' % os.path.getsize(os.path.join(d, 'NEW.SVG'))); self.assertNotIn('SVG', self.script(d, 'expect Clair de lune\nkey ^Q\n', EMU_MULTI='1', EMU_COLOURS='256', EMU_CPU='68030'))
        self.assertIn('SVG', self.script(d, 'expect Clair de lune\nkey ^Q\n', EMU_MULTI='1', EMU_COLOURS='256', EMU_SHAPES='1', EMU_CPU='68030'))
    def test_parts_on_the_atari(self):         # SpIDE itself builds a program with all of them, and it is the same one as from the command line
        L = ['../looks/' + f for f in os.listdir(os.path.join(HERE, 'gui', 'looks'))]
        self.ide('parts.txt', L, args=('P\\LOOKS.PRJ',), EMU_KB=os.environ.get('KB', '4096')); d = tempfile.mkdtemp(dir=WORK); shutil.copy(os.path.join(self.where, 'LOOKS.PRG'), os.path.join(d, 'X.PRG'))
        write(d, 'THEME.INF', 'Aqua 0\r\nglass 70 1\r\n'); out = self.script(d, 'expect Clair de lune\nkey Tab\nkey Down\nexpect Jazz\nover 3 0 Clair de lune\nidle 9\nexpect What the piece\nmenu File|Open\nexpect From:\nkey Undo\nkey ^Q\n', EMU_MULTI='1', EMU_COLOURS='256'); self.assertIn('COLOUR 249', out); self.assertIn('GLASS 70 1 232 232 232', out)
    def test_parts(self):                       # what a program gets of the library, from the project and from the command line
        d = self.built('looks', 'LOOKS.PRJ'); size = lambda: os.path.getsize(os.path.join(d, 'X.PRG')); full = size()
        def again(*o): must([SPFORM, '-L' + LIB, *o, 'LOOKS.PRJ'], d); must([SPCC, '@BUILD.RSP'], d); must([SPASM, '-quiet', '-align', '-Ftos', '-o', 'X.PRG', 'BUILD.S'], d); return size()
        self.assertLess(again('-without=looks') + 9000, full); self.script(d, 'menu File|Theme\nexpect Colours\nkey Undo\nkey ^Q\n', EMU_MULTI='1')
        self.assertLess(again('-without=themes,hints,keyboard') + 25000, full); s = open(os.path.join(d, 'FORMS.S')).read(); self.assertNotIn('theme_choose', s); self.assertNotIn('hints_menu', s); self.assertIn('_keys_hook:\tdc.l\t0', s)
        self.script(d, 'expect Clair de lune\nkey Tab\nmenu File|Quit\n', EMU_MULTI='1')
    def test_glass(self):                       # what the program tells SpriNTtoMac, what has the see-through colour, and the user's choice in THEME.INF
        d = self.built('looks', 'LOOKS.PRJ'); m = open(os.path.join(d, 'MAIN.FRM')).read(); told = lambda o: re.findall(r'GLASS (\d+) (\d) (\d+) (\d+) (\d+)', o)
        go = 'expect Clair de lune\nidle\nshot g.ppm\nkey ^Q\n'; env = dict(EMU_MULTI='1', EMU_COLOURS='256'); write(d, 'THEME.INF', 'Haiku 0\r\nglass 75 1\r\n')
        def again(text, *o): write(d, 'MAIN.FRM', text); must([SPFORM, '-L' + LIB, *o, 'LOOKS.PRJ'], d); must([SPCC, '@BUILD.RSP'], d); must([SPASM, '-quiet', '-align', '-Ftos', '-o', 'X.PRG', 'BUILD.S'], d)
        def seen():                             # how many pixels have the see-through colour
            t = told(self.script(d, go, **env))[-1]; self.assertEqual(t[:2], ('75', '1')); s = open(os.path.join(d, 'g.ppm'), 'rb').read(); c = bytes(map(int, t[2:])); s = s[len(s) - len(s) // 3 * 3:]
            return sum(max(abs(s[i + k] - c[k]) for k in (0, 1, 2)) <= 2 for i in range(0, len(s), 3))
        self.assertEqual(told(self.script(d, go, **env)), []); again(m, '-with=glass'); usual = seen(); self.assertGreater(usual, 30000)
        tag = lambda line, how: re.sub(r'(?m)^(%s .*)$' % line, r'\1 glass=' + how, m)
        again(tag('table words', 'yes'), '-with=glass'); self.assertGreater(seen(), usual + 5000); again(tag('label l2', 'no'), '-with=glass'); self.assertLess(seen(), usual - 300)
        again(tag('form main', 'no'), '-with=glass'); self.assertEqual({t[0] for t in told(self.script(d, go, **env))}, {'100'})
        again(m, '-with=glass'); write(d, 'THEME.INF', 'Haiku 0\r\n'); self.assertEqual({t[0] for t in told(self.script(d, go, **env))}, {'100'}); self.assertEqual({t[0] for t in told(self.script(d, go, EMU_MULTI='1'))}, {'100'})
        out = self.script(d, 'menu File|Theme\nexpect Solid:\nkey Tab\nkey Tab\nshot h.ppm\nkey Left\nkey Left\nkey Left\nkey Left\nkey Return\nidle\nkey ^Q\n', **env); self.assertEqual(told(out)[-1][:2], ('80', '1')); self.assertIn('glass 80 1', open(os.path.join(d, 'THEME.INF')).read())
        out = self.script(d, 'menu File|Theme\nexpect Solid:\nkey Tab\nkey Tab\nkey Left\nidle\nkey Undo\nidle\nkey ^Q\n', **env); self.assertEqual(told(out)[-1][0], '80')
        p = tag('list li', '40'); m, keep = p, m; p = tag('edit name', '50'); m = p; p = tag('button go', '30'); m = keep; again(p, '-with=glass'); write(d, 'THEME.INF', 'Aqua 0\r\nglass 70 1\r\n')        # degrees of their own
        out = self.script(d, 'expect Clair de lune\nclicktext Violin\nidle\nclicktext Cover\nidle\nclicktext Notes\nidle\nkey ^Q\n', **env); parts = [x.split() for x in out.split('\n') if x.startswith('PART')]
        self.assertEqual([x[1] for x in parts if x[0] == 'PARTS'], ['3', '2', '3']); self.assertEqual([x[5:] for x in parts[1:4]], [['50', '1', '255', '-1'], ['40', '1', '251', str((251 << 8 | 251) - 65536)], ['30', '1', '232', str((232 << 8 | 232) - 65536)]])      # the list is on the first page
        again(tag('form main', '55'), '-with=glass'); self.assertEqual(told(self.script(d, go, **env))[-1][0], '55')
        again(m, '-with=glass'); write(d, 'THEME.INF', 'Haiku 0\r\n'); live = dict(env, EMU_GLASS='85'); say = lambda t: self.script(d, t, **live); inf = lambda: open(os.path.join(d, 'THEME.INF')).read()     # as SpriNTtoMac says, also when it changes
        self.assertEqual(told(say(go))[-1][:2], ('85', '1')); self.assertEqual([t[0] for t in told(say('expect Clair de lune\nglass 60\nidle\nglass 100\nidle\nkey ^Q\n'))][-2:], ['60', '100'])
        say('menu File|Theme\nexpect As SpriNTtoMac\nshot h.ppm\nkey Tab\nkey Tab\nkey Left\nkey Return\nidle\nkey ^Q\n'); self.assertIn('glass 80 1', inf()); self.assertEqual({t[0] for t in told(say('expect Clair de lune\nglass 60\nidle\nkey ^Q\n'))}, {'80'})          # his own choice stays
        out = say('menu File|Theme\nexpect As SpriNTtoMac\nclicktext As SpriNTtoMac\nkey Return\nidle\nkey ^Q\n'); self.assertEqual(told(out)[-1][:2], ('85', '1')); self.assertNotIn('glass', inf()); write(d, 'THEME.INF', 'Haiku 0\r\nglass 80 1\r\n')
        again(m); self.script(d, 'menu File|Theme\nexpect Colours\nkey Tab\nkey Down\nkey Return\nidle\nkey ^Q\n', **env); self.assertIn('glass 80 1', open(os.path.join(d, 'THEME.INF')).read())     # one without the option keeps the line
        with open(os.path.join(d, 'MAIN.FRM'), 'w') as f: f.write(tag('list li', 'maybe'))
        self.assertIn('glass= is yes, no or 10 to 99', subprocess.run([SPFORM, '-L' + LIB, 'LOOKS.PRJ'], cwd=d, capture_output=True, text=True).stderr)
    def test_system_theme(self):                # the theme of SpriNTtoMac's title bars, and a title bar that goes with a theme of the program's own
        d = self.built('looks', 'LOOKS.PRJ'); mac = dict(EMU_MULTI='1', EMU_COLOURS='256', EMU_GLASS='100', EMU_THEME='2'); inf = os.path.join(d, 'THEME.INF'); pic = lambda n: open(os.path.join(d, n), 'rb').read()
        tabs = lambda o: re.findall(r'TAB (\S+) (\S+) (\S+)', o); go = lambda n: 'expect Clair de lune\nidle\nshot %s\nkey ^Q\n' % n
        if os.path.exists(inf): os.remove(inf)
        out = self.script(d, 'expect Clair de lune\nidle\nshot a.ppm\ntheme 7\nidle\nshot b.ppm\ntheme 0\nidle\nshot c.ppm\nkey ^Q\n', **mac); self.assertEqual(set(tabs(out)), {('0', '0', '0')}); self.assertFalse(os.path.exists(inf))       # nobody has chosen: as the system
        for name, was in ('Windows 95', 'a.ppm'), ('Aqua', 'b.ppm'), ('Atari', 'c.ppm'):
            write(d, 'THEME.INF', name + ' 0\r\n'); out = self.script(d, go('d.ppm'), **mac); self.assertEqual(pic('d.ppm'), pic(was), name); self.assertEqual(tabs(out)[-1], ({'Windows 95': '300', 'Aqua': '800', 'Atari': '0'}[name], '0', '0'))
        write(d, 'THEME.INF', 'Dune 0\r\n'); self.assertEqual(tabs(self.script(d, go('d.ppm'), **mac))[-1], ('0', '1be', 'b29c')); self.assertEqual(tabs(self.script(d, go('d.ppm'), EMU_MULTI='1', EMU_COLOURS='256')), [])
        self.script(d, 'menu File|Theme\nexpect Colours\nkey Tab\n' + 'key Down\n' * 22 + 'expect As SpriNTtoMac\nkey Return\nidle\nkey ^Q\n', **mac); self.assertEqual(open(inf).read().split('\n')[0].strip(), 'As SpriNTtoMac 0'); self.script(d, go('d.ppm'), **mac); self.assertEqual(pic('d.ppm'), pic('a.ppm'))
        self.script(d, go('d.ppm'), EMU_MULTI='1', EMU_COLOURS='256'); os.remove(inf); self.script(d, go('e.ppm'), EMU_MULTI='1', EMU_COLOURS='256'); self.assertEqual(pic('d.ppm'), pic('e.ppm'))         # elsewhere: as usual
    def test_port(self):                        # an old source for gemlib and MiNTLib, untouched, in a program with forms
        d = self.built('port', 'PORT.PRJ'); write(d, 'FILE.TXT', 'abc'); self.script(d, 'clicktext Go\nexpect Shall the old\nshot a.ppm\nclicktext Yes\nidle\nexpect extent 32;3 12 34 blue;3;1;3;101;11100;TOS\nkey ^Q\n', EMU_MULTI='1')
    def test_chart(self):                       # charts whose sums are beyond 32 bits, and coloured boxes in a table that is sorted by money
        d = self.built('chart', 'CHART.PRJ')
        for i, env in enumerate(({}, {'EMU_MONO': '1'}, {'EMU_FONT': '8x8'})):
            self.script(d, 'expect 1500 M\nexpect 75%%\nexpect Goal\nexpect Q3\nshot q%d.ppm\nclicktext 20%%\nidle\nshot r%d.ppm\nexpect Slice: Food\nkey ^Q\n' % (i, i), EMU_MULTI='1', **env)
        self.script(d, 'clicktext 1,234.50\nidle\nexpect Row 3: Rent, by 1 0\nkey ^Q\n', EMU_MULTI='1')
    def test_ask(self):                         # another program answers through its port
        d = self.built('theme', 'THEME.PRJ'); write(d, 'PEER.TXT', 'ADDRESS Ann\t0\t1 High Street\n')
        out = self.script(d, 'menu File|Ask\nidle\nexpect 1 High Street\nkey ^Q\n', EMU_MULTI='1', EMU_REXX='1', EMU_PEER='FRIEND', EMU_MINT='1'); self.assertIn('ASKED ADDRESS Ann', out)
        write(d, 'PEER.TXT', ''); self.script(d, 'menu File|Ask\nidle\nexpect nobody\nkey ^Q\n', EMU_MULTI='1', EMU_REXX='1', EMU_PEER='FRIEND', EMU_MINT='1')
        self.script(d, 'menu File|Ask\nidle\nexpect nobody\nkey ^Q\n', EMU_MULTI='1', EMU_REXX='1', EMU_MINT='1')
    def test_actions(self):
        for lang in 'Kind of program', 'BASIC':
            f = self.ide('actions.txt', choice=lang, code='key Help\ntype form_show\nexpect &frm_back\nshot t9.ppm\nkey Return\nexpect form_show(f);\nkey Undo' if lang[0] == 'K' else 'key Help\nclicktext Close'); t = f('ACT.C' if lang[0] == 'K' else 'ACT.BAS')
            for x in ('form_show(&frm_main);', '    if (app_yes("Really?"))\n    {\n        \n    }', '#include <draw.h>', '    draw_line(10, 10, 100, 60);') if lang[0] == 'K' else ('  main.show', '  IF YES("Really?")\n    \n  ENDIF', '  LINE 10,10,100,60'): self.assertIn(x, t)
    def test_no_frame(self): self.assertRegex(self.ide('noframe.txt')('MAIN.FRM'), r'canvas .* small')
    def test_secret(self):                      # a field for a password: stars on the screen, the text for the program
        d = tempfile.mkdtemp(dir=WORK); write(d, 'S.PRJ', 'project "S"\ntype c\nforms 1\nfile "S.C"\nfile "MAIN.FRM"\n')
        write(d, 'MAIN.FRM', 'form main "S" window 300 100\nedit word 8 8 200 16 "" max=20 secret\nlabel out 8 40 200 16 ""\nbutton go 8 64 80 24 "Go" click=go\n'); write(d, 'S.C', '#include "FORMS.H"\nvoid go(FORM *f, CONTROL *c)\n{\n    ctl_set_text(&main_out, ctl_text(&main_word));\n}\n'); project(d, 'S.PRJ', 'X.PRG')
        self.script(d, 'type abxd\nkey Left\nkey Backspace\ntype c\nexpect ****\nabsent abcd\nclicktext Go\nexpect abcd\nkey Esc\ntype Zz\nclicktext Go\nexpect Zz\nabsent abcd\nclose\n')
    def test_inspector(self):
        f = self.ide('inspect.txt'); m = f('MAIN.FRM'); self.assertIn('sizable resize=main_resize frame=title,close,full,size,icon,right', m); self.assertRegex(m, r'files right .* hidden across=share glass=yes'); self.assertIn('glass', f('INS.PRJ')); self.assertIn('void main_resize(', f('INS.C'))
    def test_tutorial(self):                    # docs/TUTORIAL.md, step by step
        for i in range(1, 9):
            with self.subTest(i):
                self.ide('tut%d.txt' % i)
                for n, keys, out in (1, b'7\n', b'10 times 7 is 70'), (7, b'', b'Hello Atari, twice 21 is 42.'):         # text programs: what they write
                    if n == i: self.assertIn(out, subprocess.run([EMU, [f for f in os.listdir(self.where) if f.endswith('.TOS')][0]], cwd=self.where, input=keys, stdout=subprocess.PIPE, timeout=60).stdout)
    def test_number_fields(self):               # and a dialog that is opened again starts in its first field
        f = self.ide('checks.txt'); m = f('MAIN.FRM'); self.assertRegex(m, r'label title 16 40 120 16 "Label1" tag=7\n'); self.assertRegex(m, r'form main "NUM" window 304 \d\d')
    def files(self, script, **env):             # with some files in P to open
        t = {'UNIX.C': 'int a;\nint a2;\n', 'DOS.C': 'int b;\r\nint b2;\r\n', 'ASM.S': '\tnop\n', 'SUB/IN.C': 'int c;\n'}; keep = shutil.copytree
        def copy(a, b, **k):
            r = keep(a, b, **k); p = os.path.join(os.path.dirname(b), 'P'); os.makedirs(os.path.join(p, 'SUB'), exist_ok=True)
            for n in t: write(p, n, t[n].encode(), 'wb')
            return r
        shutil.copytree = copy
        try: return self.ide(script, **env)
        finally: shutil.copytree = keep
    def test_line_ends(self):                   # a file keeps its own
        self.files('lines.txt'); r = lambda n: open(os.path.join(self.where, n), 'rb').read(); self.assertEqual(r('UNIX.C'), b'/* x */int a;\nint a2;\n'); self.assertEqual(r('DOS.C'), b'/* x */int b;\r\nint b2;\r\n')
    def test_started_with_files(self):
        for env in {}, {'EMU_MULTI': '1', 'EMU_MINT': '1'}: self.files('given.txt', args=('P\\UNIX.C', 'C:\\P\\DOS.C'), **env)
    def test_case_indent(self):
        f = self.ide('cases.txt'); self.assertEqual(f('SW.C'), "int f(int n)\n{\n    switch (n)\n    {\n        case 0:\n            n++;\n            break;\n        case ':':\n            if (n)\n            {\n                n = 1 ? 2 : 3;\n            }\n            break;\n        case 5: n = 4; break;\n        default:\n            n = 0;\n    }\n    return n;\n}")
    def test_typed_path(self):                  # in the file selector that is a window
        for env in {}, {'EMU_FONT': '8x8'}: self.files('path.txt', EMU_MULTI='1', EMU_MINT='1', **env)
    def test_every_action(self):                # LIB/ACTIONS.TXT: all of it has to compile, for every kind of object that it is offered for
        kinds = 'button check radio label edit box list canvas combo spin slider progress tabs image icon table files toolbar date grid pages'.split(); acts = []
        with open(os.path.join(LIB, 'actions.txt')) as f:
            for l in f.read().split('\n'):
                if l[:1] == '*': acts.append({'title': l[1:], '@': '', '#': [], 'C': [], 'B': [], 'A': []})
                elif l[:1] == '@': acts[-1]['@'] = l[1:]
                elif l[:1] == '#': acts[-1]['#'].append(l[1:])
                elif l[1:2] == ':': acts[-1][l[0]].append(l[2:])
                elif l and l[0] not in ';?!': self.fail(l)
        c, b, a, inc = '', '', '\tsection\ttext\n', set(); n = 0; self.assertGreater(len(acts), 35)
        for x in acts:
            ks = x['@'].split(',') if x['@'] else ['']; self.assertLess(len(x['title']), 36, x['title']); self.assertTrue(x['C'], x['title']); inc |= set(x['#'])
            for k in kinds if ks == ['any'] else ks:
                name = {'': '', 'form': 'other', 'dialog': 'ask', 'window': 'other'}.get(k, 'main_' + k); n += 1; fill = lambda ls: '\n'.join(q.replace('%s', name).replace('%w', 'main').replace('~', '') for q in ls); self.assertTrue(k in ('', 'form', 'dialog', 'window') or k in kinds, k)
                c += 'void c%d(FORM *f, CONTROL *c)\n{\n%s\n}\n' % (n, fill(x['C'])); b += 'PROCEDURE b%d\n%s\nRETURN\n' % (n, fill(x['B'])) if x['B'] else ''; a += '_a%d:\n%s\n\trts\n' % (n, fill(x['A'])) if x['A'] else ''
        d = tempfile.mkdtemp(dir=WORK); write(d, 'T.C', '#include "FORMS.H"\n' + ''.join('#include <%s>\n' % i for i in sorted(inc)) + c + 'void main_open(FORM *f, CONTROL *c)\n{\n' + ''.join('c%d(f, c);\n' % (i + 1) for i in range(n)) + '}\n'); write(d, 'T.BAS', b); write(d, 'T.S', a)
        write(d, 'MAIN.FRM', 'form main "Main" window 400 300 open=main_open\n' + ''.join('%s %s 0 %d 100 16 "%s"\n' % (k, k, 16 * i, 'A' if k not in ('spin', 'slider', 'progress', 'image', 'icon', 'files', 'date', 'canvas') else 'A\\n*file' if k == 'icon' else '*file' if k == 'image' else '') for i, k in enumerate(kinds)))
        write(d, 'OTHER.FRM', 'form other "Other" window 100 100\n'); write(d, 'ASK.FRM', 'form ask "Ask" dialog 100 100\nbutton ok 8 8 80 16 "OK" default close\n'); write(d, 'T.PRJ', 'project "T"\ntype mixed\nforms 1\n' + ''.join('file "%s"\n' % i for i in ('T.C', 'T.BAS', 'T.S', 'MAIN.FRM', 'OTHER.FRM', 'ASK.FRM')))
        project(d, 'T.PRJ', 'T.PRG')
    def test_desktop(self):                     # examples/desktop
        d = self.built('../../examples/desktop', 'DESKTOP.PRJ'); os.mkdir(os.path.join(d, 'CLIPBRD')); os.mkdir(os.path.join(d, 'LIB')); os.mkdir(os.path.join(d, 'P'))
        with open(os.path.join(HERE, 'gui', 'desktop.txt')) as h: self.script(d, h.read())
        self.assertEqual(os.listdir(os.path.join(d, 'OLD')), ['NEW'])
        for env in {}, {'EMU_MONO': '1'}:       # on its own: a second window, a file copied by dropping it onto an icon on the background, moved icons
            shutil.rmtree(os.path.join(d, 'OLD')); os.mkdir(os.path.join(d, 'OLD')); write(d, 'A.TXT', 'text'); self.script(d, 'click 44 44 2\nexpect A.TXT\nshot e0.ppm\nclicktext OLD\ndrag 160 196 60 200\nshot e1.ppm\nclick 44 44 2\nshot e2.ppm\ndrag 180 243 96 216\nshot e3.ppm\nkey ^Q\n', EMU_MULTI='1', EMU_MINT='1', **env); self.assertEqual(os.listdir(os.path.join(d, 'OLD')), ['A.TXT'])
    def test_long_names_in_lists(self):         # two lines below an icon, dots where a name is cut, letters that jump, and other fonts
        d = self.built('../../examples/desktop', 'DESKTOP.PRJ')
        for n in 'My very long shopping list for Christmas.txt', 'Another file.text', 'Zoo.txt': write(d, n, 'x' * len(n))
        for env in {}, {'EMU_FONT': '8x8'}, {'EMU_FONT': '10x20'}:
            self.script(d, 'click 44 44 2\ntype M\nexpect My very long shop\nabsent for Christmas\ntype Z\nexpect Zoo.txt\nclicktext Icons\ntype M\nexpect long shop\nshot n.ppm\nmenu File|Quit\n', EMU_MULTI='1', EMU_MINT='1', EMU_LONG='1', **env)
    def test_new_objects_in_the_designer(self):
        f = self.ide('objects.txt'); m = f('MAIN.FRM'); self.assertIn('table table1 16 80 240 112 "Name:14\\nSize:8>" page=1', m); self.assertIn('toolbar1 0 0 320 24 "New\\nOpen\\n-\\nBold!\\nStyle:Plain;Big" across=stretch', m); self.assertIn('remember tool', f('PENS.FRM')); self.assertIn('background 640 368 draw=back_draw', f('BACK.FRM')); self.assertIn('void back_draw(FORM *f, CONTROL *c)', f('OBS.C'))
    def test_calculator(self):
        d = self.built('../../examples/calc', 'CALC.PRJ'); keys = lambda t: ''.join('key %s\n' % {'\r': 'Return'}.get(c, c) for c in t)
        s = 'expect 0\nshot a0.ppm\n'
        for t, r in ('789*2\r', '1578'), ('1/3\r', '0.3333333333'), ('2+3*4\r', '20'), ('200+10%\r', '220'), ('1.5-+4\r', '5.5'), ('7/0\r', 'Error'), ('12+30\r', '42'): s += 'type %s\n' % t.replace('\r', '') + 'key Return\nexpect %s\n' % r
        s += 'clicktext C\nclicktext 7\nclicktext *\nclicktext 6\nshot a1.ppm\nclicktext =\nexpect 42\nkey ^Q\n'
        for env in {}, {'EMU_FONT': '10x20'}: self.script(d, s, EMU_MULTI='1', **env)
    def test_clock(self):
        d = self.built('../../examples/clock', 'CLOCK.PRJ')
        for env in {}, {'EMU_MONO': '1', 'EMU_TIME': '%d' % (10 << 11 | 9 << 5 | 18)}: self.script(d, 'idle 3\nexpect Wed 23 December\nshot b0.ppm\ndrag 418 318 560 380\nidle 2\nmenu File|Seconds\nidle 2\nshot b1.ppm\nkey ^Q\n', EMU_MULTI='1', **env)
    def test_bricks(self):                      # examples/bricks: a picture made in memory, a window and the whole screen
        d = self.built('../../examples/bricks', 'BRICKS.PRJ')
        for env in {}, {'EMU_MONO': '1'}, {'EMU_FONT': '8x8'}, {'EMU_COLOURS': '256', 'EMU_DEPTH': '32'}:
            out = self.script(d, 'expect Balls 3\nclick 300 300\nidle 60\nexpect 10 \nkey p\nexpect Pause\nkey f\nexpect Pause\nshot g.ppm\nkey p\nidle 60\nexpect Balls 2\nkey Esc\nshot h.ppm\nclose\n', EMU_MULTI='1', **env)
    def test_meteors(self):                     # examples/meteors: a screen of its own, and everything as it was afterwards
        d = self.built('../../examples/meteors', 'METEORS.PRJ'); full = '20 key 48\n60 key C8 39\n110 shot a.ppm\n160 key FF 88\n260 key FF 80\n300 away 500\nidle key 10 90\n430 key 19 99\n433 shot d.ppm\nidle key 39\n500 key F8 01 01 2A\n'
        script = 'expect Best so far: 0\nkey Return\nexpect Best so far: 3\nkey ^Q\n'
        for env in {}, {'EMU_MINT': '1'}, {'EMU_MINT': '1', 'EMU_SPRINT': '1'}, {'EMU_MINT': '1', 'EMU_SPRINT': '1', 'EMU_CPU': '68030', 'EMU_BLIT': '1'}, {'EMU_MINT': '1', 'EMU_SPRINT': '2'}:         # 2: SpriNT with an AES that gives no workspace
            for end in ('700 key 01\n', '700 term\n') if 'EMU_MINT' in env else ('700 key 01\n',):
                with self.subTest((env, end)):
                    if os.path.exists(os.path.join(d, 'METEORS.INF')): os.remove(os.path.join(d, 'METEORS.INF'))
                    for f in glob.glob(os.path.join(d, '*.INF')): os.remove(f)
                    write(d, 'full', full + end); out = self.script(d, script, EMU_FULL='full', EMU_MULTI='1', **env)
                    self.assertRegex(out, r'FULL end: 70\d pictures, rez 1, keyboard free, screen back, colours back'); self.assertEqual(('WORKSPACE 4000' in out, 'WORKSPACE 0' in out), ('EMU_SPRINT' in env, env.get('EMU_SPRINT') == '1'))
                    with open(os.path.join(d, 'a.ppm'), 'rb') as a, open(os.path.join(d, 'd.ppm'), 'rb') as b: self.assertNotEqual(a.read(), b.read())
        out = self.script(d, 'key Return\nexpect colour monitor\nkey Return\nkey ^Q\n', EMU_FULL='full', EMU_FULL_REZ='2', EMU_MULTI='1'); self.assertIn('0 pictures, rez 2, keyboard free, screen back, colours back', out)
    def test_full_leave(self):                  # F9 and F10 in a full screen: back to the desktop, asleep or not, and into the game again; the small window ends it, too
        d = self.built('../../examples/meteors', 'METEORS.PRJ')
        for env in {}, {'EMU_MINT': '1'}, {'EMU_MINT': '1', 'EMU_SPRINT': '1'}:
            with self.subTest(env):
                write(d, 'full', '20 key 43\n30 key C3\n60 key 44\n70 key C4\nidle key 39 B9\n')
                out = self.script(d, 'expect Best so far\nkey Return\nexpect It sleeps.\nidle 20\nshot a.ppm\nclicktext Go back\nexpect It runs on.\nidle 20\nexpect It runs on.\nshot b.ppm\nclicktext End\nidle\nabsent It runs\nexpect Best so far\nkey ^Q\n', EMU_FULL='full', EMU_MULTI='1', **env)
                self.assertRegex(out, r'FULL end: \d+ pictures, rez 1, keyboard free, screen back, colours back'); self.assertEqual(out.count('WORKSPACE 0'), 2 if 'EMU_SPRINT' in env else 0)
    def test_full_tool(self):                   # the mouse, keys with what was held, a colour by Timer B, and the next workspace
        d = tempfile.mkdtemp(dir=self.tmp) if hasattr(self, 'tmp') else tempfile.mkdtemp()
        write(d, 't.c', '''#include <full.h>
#include <gem.h>
#include <tos.h>
#include <stdio.h>
short pal[16] = { 0, 0x37f, 0x700, 0x777 };
int main(void)
{
    short v[20], *p, x, y;
    int i, k, n = 0, keys = 0, with = 0, r;
    char s[120];
    appl_init();
    if (!full_open(FULL_LOW)) return 1;
    full_colours(pal);
    full_mouse(1);
    p = full_page();
    for (i = 0; i < 200; i++) p[i * 80 + 41] = 0x0ff0;
    full_show();
    for (i = 0; i < 20; i++) v[i] = i < 8 ? 0x070 | i << 8 : 0x700 | (15 - i) << 4;
    r = full_raster(2, v, 20, 60, 3);
    while (full_wait())
    {
        while ((k = full_key()) != 0) { keys = keys * 100 + k; with = with * 10 + full_key_with; }
        if (full_press(MOUSE_LEFT, &x, &y) && ++n == 2) full_next();
    }
    full_close();
    sprintf(s, "raster %d, %d clicks, the last at %d %d, now %d %d, keys %d with %d\\r\\n", r, n, x, y, full_mouse_x, full_mouse_y, keys, with);
    Cconws(s);
    appl_exit();
    return 0;
}
''')
        lib = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'lib')
        for c in ([SPCC, '-quiet', '-L' + lib, '-o', 't.s', 't.c'], [SPASM, '-quiet', '-Ftos', '-o', 'T.PRG', 't.s']): r = run(c, d); self.assertEqual(r.returncode, 0, r.stdout.decode('latin-1'))
        write(d, 'script', '\n'); write(d, 'full', 'clock 1\nT50 key F8 10 F0\nT60 key FA 00 00\nT62 key F8 00 00\nT70 shot a.ppm\nT80 key FA 00 00 F8 05 05\nT900 key 2A 1E 9E AA\nT910 key 1D 10 90 9D\nT950 key 01 81\n')
        r = run([EMU, '-max', '200', '-gem', 'script', 'T.PRG'], d, EMU_FULL='full', EMU_MULTI='1', EMU_MINT='1', EMU_SPRINT='1', EMU_THREADS='100', EMU_AWAY='1000'); out = r.stdout.decode('latin-1')
        self.assertEqual(r.returncode, 0, out); self.assertIn('WORKSPACE back', out); self.assertIn('raster 1, 2 clicks, the last at 176 84', out); self.assertRegex(out, r'keys 30421629 with 1122')
        with open(os.path.join(d, 'a.ppm'), 'rb') as f: p = f.read()[-192000:]
        line = [tuple(p[(y * 320 + 166) * 3:][:3]) for y in range(200)]; self.assertEqual(line[0], line[59]); self.assertEqual(line[0], line[199]); self.assertEqual(len(set(line[58:120])), 19)
    def test_balloons(self):                    # examples/balloons: sprites over a background, with the blitter and with the processor; sleeping, and going on unseen
        d = self.built('../../examples/balloons', 'BALLOONS.PRJ'); shots = {}
        for env in {}, {'EMU_BLIT': '1'}, {'EMU_BLIT': '1', 'EMU_MINT': '1', 'EMU_SPRINT': '1', 'EMU_CPU': '68030'}:
            with self.subTest(env):
                write(d, 'full', '40 shot a.ppm\n50 key 0D 8D\n60 key 30 B0\n90 shot b.ppm\n100 key 43 C3\n130 key 44 C4\n')
                out = self.script(d, 'expect ' + ('The blitter' if 'EMU_BLIT' in env else 'No blitter') + '\nkey Return\nexpect It sleeps.\nidle 20\nclicktext Go back\nexpect It runs on.\nidle 60\nclicktext End\nidle\nexpect Sprites\nkey ^Q\n', EMU_FULL='full', EMU_MULTI='1', **env)
                self.assertRegex(out, r'keyboard free, screen back, colours back'); self.assertEqual('BLITS' in out, 'EMU_BLIT' in env)
                for n in 'ab':
                    with open(os.path.join(d, n + '.ppm'), 'rb') as f: shots.setdefault(n, []).append(f.read()[-320 * 200 * 3:][:320 * 192 * 3])
        for n in 'ab': self.assertEqual(len(set(shots[n])), 1, 'the pictures differ')
        self.assertNotEqual(shots['a'][0], shots['b'][0])
    def test_quartet(self):                     # examples/quartet: four threads, a quarter of the screen each; the priority decides how quickly it fills, and the keys to leave it. Without threads they take turns
        d = self.built('../../examples/quartet', 'QUARTET.PRJ')
        def full(name, part):                   # how much of a quarter is not black
            with open(os.path.join(d, name), 'rb') as f: p = f.read()[-320 * 200 * 3:]
            x0, y0 = part % 2 * 160, part // 2 * 96
            return sum(any(p[(y * 320 + x) * 3:(y * 320 + x) * 3 + 3]) for y in range(y0, y0 + 88, 2) for x in range(x0, x0 + 160, 2)) / 3520
        keys = 'T400 shot a.ppm\nT410 key 05 85\nT440 key 4E\nT480 key CE\n%sT%d shot b.ppm\n'
        sprint = {'EMU_MINT': '1', 'EMU_SPRINT': '1', 'EMU_THREADS': '100', 'EMU_CPU': '68030'}
        for env, clock in ({}, 8), ({'EMU_MINT': '1'}, 8), (sprint, 2), (sprint, 20):
            with self.subTest((env, clock)):
                write(d, 'full', 'clock %d\n' % clock + keys % ('', 1000) + 'T1010 key 43 C3\nT1100 key 44 C4\nT1300 shot c.ppm\n')
                out = self.script(d, 'expect Four threads\nkey Return\nexpect It sleeps.\nidle 20\nclicktext Go back\nexpect It runs on.\nidle 20\nexpect It runs on.\nclicktext End\nidle 40\nexpect Four threads\nkey ^Q\n', EMU_FULL='full', EMU_MULTI='1', **env)
                self.assertRegex(out, r'FULL end: \d+ pictures, rez 1, keyboard free, screen back, colours back'); self.assertNotIn('still run', out); self.assertEqual('PRENICE 104 -10' in out, 'EMU_THREADS' in env)
                self.assertTrue(.02 < full('a.ppm', 0) < .98 and .02 < full('a.ppm', 3) < .98, (full('a.ppm', 0), full('a.ppm', 3)))
        write(d, 'full', 'clock 20\nT200 shot a.ppm\nT210 key 43 C3\nT300 key 26 A6\nT600 key 01 81\n')          # a processor for each: the threads are there before the screen, and stay
        out = self.script(d, 'expect has 4 processors\nclicktext A processor for\nkey Return\nexpect It sleeps.\nidle 20\nclicktext Go back\nexpect Four threads\nkey ^Q\n', EMU_FULL='full', EMU_MULTI='1', EMU_CPUS='4', **sprint); self.assertNotIn('still run', out); self.assertTrue(.02 < full('a.ppm', 0) <= 1); self.assertIn('colours back', out)
        for clock, cpu, t in (1, '68000', 300), (8, '68030', 60), (60, '68030', 60):          # about the same speed on any computer; and with HIGH, NORMAL, NORMAL, LOWER it is 8 to 4 to 4 to 1
            write(d, 'full', 'clock %d\nT%d key 05 85\nT%d key 4A CA\nT%d key 4A CA\nT%d shot a.ppm\nT%d shot b.ppm\nT%d key 02 82\nT%d key 4E CE\nT%d key 01 81\n' % (clock, t, t + 50, t + 100, t + 220, t + 222, t + 250, t + 300, t + 400))
            out = self.script(d, 'key Return\nexpect Four threads\nkey ^Q\n', EMU_FULL='full', EMU_MULTI='1', **dict(sprint, EMU_CPU=cpu)); f = [round(full('a.ppm', k), 2) for k in range(4)]
            with self.subTest((clock, f)): self.assertIn('PRENICE 101 -10', out); self.assertEqual(out.count('PRENICE 104 5'), 2); self.assertTrue(.3 < f[1] < 1); self.assertLess(abs(f[1] - f[2]), .12); self.assertLess(f[3], f[1] - .1)
        out = self.script(d, 'key Return\nexpect colour monitor\nkey Return\nkey ^Q\n', EMU_FULL='full', EMU_FULL_REZ='2', EMU_MULTI='1'); self.assertIn('0 pictures, rez 2', out)
    def test_blitter(self):                     # blit.h: the blitter and the processor make the same picture
        d = self.built('blit', 'T.PRJ'); write(d, 'full', ''); write(d, 'script', '')
        for cpu in '68000', '68030':
            for blit in '1', '':
                r = run([EMU, '-gem', 'script', 'X.PRG'], d, EMU_FULL='full', EMU_MINT='1', EMU_SPRINT='1', EMU_CPU=cpu, **({'EMU_BLIT': '1'} if blit else {})); self.assertEqual(r.returncode, 0, r.stdout.decode('latin-1'))
                with open(os.path.join(d, 'R.TXT')) as f: self.assertEqual(f.read(), '%d 0' % (blit == '1'))
                self.assertEqual(b'BLITS' in r.stdout, blit == '1')
    def test_threads(self):                     # work.h: with SpriNT's threads and without; malloc, files and printf in several at once
        d = self.built('threads', 'T.PRJ')
        for env in {}, {'EMU_MINT': '1'}, {'EMU_MINT': '1', 'EMU_THREADS': '1'}, {'EMU_MINT': '1', 'EMU_THREADS': '3000'}, {'EMU_MINT': '1', 'EMU_THREADS': '200', 'EMU_CPU': '68030'}:
            with self.subTest(env):
                for f in glob.glob(os.path.join(d, '*.TMP')): os.remove(f)
                out = self.script(d, 'until All are ready\nexpect All are ready, 0 wrong\nexpect ' + ('counted' if env.get('EMU_THREADS') == '3000' else 'shown often, counted') + '\nkey ^Q\n', EMU_MULTI='1', **env); self.assertNotIn('still run', out)
                self.assertEqual(os.path.exists(os.path.join(d, 'STOPPED.TMP')), 'EMU_THREADS' in env)
    def test_work_all(self):                    # work.h: pieces on several processors, on one, without threads; two works that both want the crew, one after another, and stopped
        d = tempfile.mkdtemp(dir=WORK)
        write(d, 'T.PRJ', 'project "T"\ntype c\nforms 1\nmultitask 1\nfile "M.FRM"\nfile "T.C"\nmenu "File"\n item "Quit\\t^Q" click=app_quit\n')
        write(d, 'M.FRM', '; SpIDE form\nform main "All" window 240 60 open=begin\nlabel said 16 16 208 16 "working"\n')
        write(d, 'T.C', '''#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <form.h>
#include <work.h>
#include "FORMS.H"
static WORK w[3]; static int left = 3, wrong; static char did[3][301];
static void piece(int i, void *p)
{
    WORK *q = p; char *m = malloc(40 + i % 90), s[20]; volatile int k;
    sprintf(s, "%d", i); strcpy(m, s); for (k = 0; k < 200 + i % 7 * 50; k++) ;
    if (atoi(m) == i) did[(int)(long)q->data][i]++;
    free(m); work_report(q, i / 3);
}
static long job(WORK *q)
{
    int n, i, bad = 0, me = (int)(long)q->data;
    for (n = 1; n <= 3; n++)
    {
        work_all(n == 2 ? 1 : 300, piece, q);
        for (i = 0; i < 301; i++) bad += did[me][i] != (i == 300 ? 0 : i == 0 ? n : n / 2 + n % 2);
    }
    work_all(0, piece, q); return bad;
}
static void ready(WORK *q)
{
    char s[60]; FILE *f; wrong += q->value != 0;
    if (--left) return;
    f = fopen("N.TXT", "w"); fprintf(f, "%d", work_processors()); fclose(f);
    sprintf(s, "All done, %d wrong", wrong); ctl_set_text(&main_said, s);
}
void begin(FORM *f, CONTROL *c) { int i; work_parallel = 1; for (i = 0; i < 3; i++) work_start(&w[i], job, NULL, ready, (void *)(long)i); }
''')
        project(d, 'T.PRJ', 'X.PRG')
        for env, many in ({}, '1'), ({'EMU_MINT': '1'}, '1'), ({'EMU_MINT': '1', 'EMU_THREADS': '20'}, '1'), ({'EMU_MINT': '1', 'EMU_THREADS': '20', 'EMU_CPUS': '4'}, '4'), ({'EMU_MINT': '1', 'EMU_THREADS': '1', 'EMU_CPUS': '3'}, '3'), ({'EMU_MINT': '1', 'EMU_THREADS': '700', 'EMU_CPUS': '2', 'EMU_CPU': '68030'}, '2'):
            with self.subTest(env):
                self.script(d, 'until All done\nexpect All done, 0 wrong\nkey ^Q\n', EMU_MULTI='1', **env)
                with open(os.path.join(d, 'N.TXT')) as f: self.assertEqual(f.read(), many)
                self.script(d, 'idle 2\nkey ^Q\n', EMU_MULTI='1', **env)      # the program ends in the middle of it
    def test_snapping(self):                    # the inside of a window begins at a multiple of 8, if the user wants it and the screen has bitplanes
        d = tempfile.mkdtemp(dir=WORK)
        write(d, 'T.PRJ', 'project "T"\ntype c\nforms 1\nmultitask 1\nfile "M.FRM"\nfile "T.C"\nmenu "File"\n item "Quit\\t^Q" click=app_quit\n')
        write(d, 'M.FRM', '; SpIDE form\nform main "Moved" window 240 160 sizable open=fill\nlist many 16 16 208 128 ""\n')
        write(d, 'T.C', '#include <stdio.h>\n#include <string.h>\n#include <form.h>\n#include <gem.h>\n#include "FORMS.H"\nstatic void look(FORM *f, CONTROL *c) { GRECT r; FILE *t = fopen("AT.TXT", "w"); wind_rect(frm_main.win, WF_WORKXYWH, &r); fprintf(t, "%d", r.x); fclose(t); }\n'
              'void fill(FORM *f, CONTROL *c) { char b[1000]; int i; *b = 0; for (i = 1; i < 71; i++) sprintf(b + strlen(b), "%sLine %d.", i > 1 ? "\\n" : "", i); ctl_set_text(&main_many, b); app_every(200, look); }\n')
        project(d, 'T.PRJ', 'X.PRG')
        for env, snaps in ({}, 1), ({'EMU_GLASS': '100', 'EMU_SNAP': '1'}, 1), ({'EMU_GLASS': '100', 'EMU_SNAP': '0'}, 0), ({'EMU_COLOURS': '256', 'EMU_DEPTH': '16'}, 0):
            with self.subTest(env):
                seen = set()
                for by in 3, 5, 12, -7:
                    self.script(d, 'expect Line 1.\nidle\ndrag 300 %d %d 137\nidle 5\nkey ^Q\n' % (124, 300 + by), EMU_MULTI='1', EMU_LOOSE='1', **env)
                    with open(os.path.join(d, 'AT.TXT')) as h: seen.add(int(h.read()))
                self.assertEqual({x & 7 for x in seen} == {0}, bool(snaps), seen); self.assertGreater(len(seen), 1)
        for env in {}, {'EMU_GLASS': '100', 'EMU_SCROLL': '1'}, {'EMU_GLASS': '100', 'EMU_SCROLL': '0'}:
            self.script(d, 'expect Line 8.\nabsent Line 9.\ndrag 414 166 414 200\nidle\nexpect Line 30.\nabsent Line 8.\ndrag 414 200 414 390\nidle\nexpect Line 70.\nclick 414 170\nidle\nabsent Line 70.\nkey ^Q\n', EMU_MULTI='1', **env)                # the thumb of a list: it follows at once, or at the end
    def test_waiting(self):                     # app_waiting: a drawing that takes long stops for a key, a click and a message, and none of them is lost
        d = tempfile.mkdtemp(dir=WORK)
        write(d, 'T.PRJ', 'project "T"\ntype c\nforms 1\nmultitask 1\nfile "M.FRM"\nfile "T.C"\nmenu "File"\n item "Quit\\t^Q" click=app_quit\n')
        write(d, 'M.FRM', '; SpIDE form\nform main "Wait" window 240 80 open=begin key=on_key\nlabel said 16 16 208 16 "working"\nbutton go 16 48 80 20 "Press" click=on_go\n')
        write(d, 'T.C', '''#include <stdio.h>
#include <form.h>
#include <tos.h>
#include "FORMS.H"
static int keys, clicks, stops, rounds;
static void show(void) { char s[60]; sprintf(s, "keys %d clicks %d stops %d", keys, clicks, stops > 9 ? 9 : stops); ctl_set_text(&main_said, s); }
void on_key(FORM *f, CONTROL *c) { if ((f->keycode & 255) == 'a') { keys++; f->keycode = 0; show(); } }
void on_go(FORM *f, CONTROL *c) { clicks++; show(); }
static void tick(FORM *f, CONTROL *c) { long i; rounds++; for (i = 0; i < 400000 && !app_waiting(); i++) ; if (i < 400000) stops++; }
void begin(FORM *f, CONTROL *c) { app_every(50, tick); }
''')
        project(d, 'T.PRJ', 'X.PRG')
        for env in {}, {'EMU_MULTI': '1'}, {'EMU_MULTI': '1', 'EMU_MINT': '1', 'EMU_THREADS': '20'}:
            with self.subTest(env): self.script(d, 'idle 2\nkey a\nidle 2\nkey a\nclicktext Press\nidle 2\nkey a\nidle 3\nexpect keys 3 clicks 1 stops\nkey ^Q\n', **env)
    def test_place(self):                       # form_place: a window that only goes elsewhere is not drawn again (MShell leaves its text out while it is sized), one with another size is, once, when the program is back at its events
        d = tempfile.mkdtemp(dir=WORK)
        write(d, 'T.PRJ', 'project "T"\ntype c\nforms 1\nmultitask 1\nfile "M.FRM"\nfile "T.C"\n')
        write(d, 'M.FRM', '; SpIDE form\nform main "Place" window 240 80 sizable key=on_key\nlabel said 16 16 208 16 "-"\ncanvas view 16 40 200 32 "" draw=on_draw\n')
        write(d, 'T.C', '''#include <stdio.h>
#include <form.h>
#include "FORMS.H"
static int drawn, sized;
void on_draw(FORM *f, CONTROL *c) { drawn++; }
void on_key(FORM *f, CONTROL *c)
{
    GRECT r, now; char s[60]; int k = f->keycode & 255, was = drawn;
    if (k == 'd') { f->keycode = 0; sprintf(s, "d: drawn %d", drawn - sized); ctl_set_text(&main_said, s); return; }
    if (k != 'm' && k != 's') return;
    sized = drawn;
    f->keycode = 0; form_where(f, &r);
    form_place(f, r.x + 16, r.y + 8, r.w + (k == 's' ? 32 : 0), r.h);
    form_where(f, &now); sprintf(s, "%c: %s, %s", k, now.x != r.x || now.y != r.y ? "went" : "stayed", drawn > was ? "drawn" : "as it was"); ctl_set_text(&main_said, s);
}
''')
        project(d, 'T.PRJ', 'X.PRG'); self.script(d, 'idle 2\nkey m\nexpect m: went, as it was\nkey s\nexpect s: went, as it was\nkey d\nexpect d: drawn 1\nkey m\nexpect m: went, as it was\nclose\n')
    def test_response(self):                    # apps/response: it can be made. Running it needs a real Atari or Hatari: it reads the timer chip
        d = tempfile.mkdtemp(dir=WORK); a = os.path.join(TOP, 'apps', 'response'); lib = os.path.join(TOP, 'lib')
        for c in ([SPCC, '-quiet', '-L' + lib, '-I' + lib, '-o', os.path.join(d, 'B.S'), 'RESPONSE.C', 'KEYS.S'], [SPASM, '-quiet', '-nosym', '-DSTACK=16384', '-Ftos', '-tos-flags=7', '-o', os.path.join(d, 'X.PRG'), os.path.join(d, 'B.S')]): r = run(c, a); self.assertEqual(r.returncode, 0, r.stdout.decode('latin-1'))
    def test_sort_race(self):                   # apps/sortrace: six threads at the same time, one after another, stopped, and a system without threads
        d = self.built('../../apps/sortrace', 'SORTRACE.PRJ'); env = {'EMU_MULTI': '1', 'EMU_MINT': '1', 'EMU_LOOSE': '1'}
        self.script(d, 'clicktext Start\nexpect nobody waits\nidle 5\nclicktext Stop\nuntil Stopped\nclicktext Start\nuntil At the same time: all six\nexpect 1st: \nexpect 6th: \nkey ^Q\n', EMU_THREADS='20', **env)
        out = self.script(d, 'clicktext One after\nidle\nclicktext Start\nuntil One after another: all six\nabsent 1st\nkey ^Q\n'.replace('clicktext One after\nidle\n', ''), **env)
    def test_on_time(self):                     # apps/ontime: the jugglers, and what they asked the system for
        d = self.built('../../apps/ontime', 'ONTIME.PRJ'); env = {'EMU_MULTI': '1', 'EMU_MINT': '1', 'EMU_LOOSE': '1'}
        out = self.script(d, 'idle 40\nshot a.ppm\nexpect , dropped 0\nabsent Caught 0,\nclicktext Details\nidle 9\nexpect at worst\nclose\nidle\nclicktext Stop\nidle 9\nclicktext Start\nidle 9\nkey ^Q\n', EMU_THREADS='200', **env)
        self.assertIn('PRENICE 101 -20', out); self.assertIn('PRENICE 100 -6', out)
        self.script(d, 'expect This needs SpriNT\nkey ^Q\n', **env)
    def test_recent(self):                      # documents that are opened and written come into the desktop's list, with all of their path
        d = self.built('docs', 'DOCS.PRJ'); write(d, 'F.TXT', 'One line\r\n')
        with open(os.path.join(d, 'script'), 'w') as h: h.write('idle\nkey ^Q\n')
        r = run([EMU, '-max', 4000, '-gem', 'script', 'X.PRG', 'F.TXT'], d, EMU_MULTI='1', EMU_GLASS='100'); self.assertEqual(r.returncode, 0, r.stdout); self.assertIn(b'RECENT C:\\F.TXT', r.stdout)
        r = run([EMU, '-max', 4000, '-gem', 'script', 'X.PRG', 'F.TXT'], d, EMU_MULTI='1'); self.assertNotIn(b'RECENT', r.stdout)            # not in another AES
    def test_primes(self):                      # examples/primes: typing while it counts, and stopping it
        d = self.built('../../examples/primes', 'PRIMES.PRJ')
        for env in {}, {'EMU_MINT': '1', 'EMU_THREADS': '20'}:
            with self.subTest(env):
                for f in glob.glob(os.path.join(d, '*.INF')): os.remove(f)
                during = '' if env else 'during '
                self.script(d, 'shot p.ppm\nkey Return\nuntil There are 17984\nkey ^Q\n' if not env else 'key Return\nexpect Counting\nkey Tab\ntype hello\nexpect hello\nexpect Counting\nclicktext Stop\nuntil Stopped.\nshot p.ppm\nkey Return\nuntil There are 17984\nkey ^Q\n'.replace('focus\n', ''), EMU_MULTI='1', **env)
    def test_full_screen_given_back(self):      # a program that ends in the middle of it
        d = tempfile.mkdtemp(dir=WORK); write(d, 'T.C', '#include <gem.h>\n#include <full.h>\nint main(void) { appl_init(); if (!full_open(FULL_LOW)) return 1; full_show(); full_wait(); return 0; }\n'); write(d, 'T.PRJ', 'project "T"\ntype c\nforms 0\nkind gem\nmultitask 1\nfile "T.C"\n'); project(d, 'T.PRJ', 'X.PRG'); write(d, 'full', ''); write(d, 'script', '')
        r = run([EMU, '-gem', 'script', 'X.PRG'], d, EMU_FULL='full', EMU_MINT='1', EMU_SPRINT='1'); self.assertIn(b'keyboard free', r.stdout)
    def test_calendar(self):                    # the simulated clock says 23 December 2026
        d = self.built('../../examples/calendar', 'CALENDAR.PRJ')
        s = ('expect Wednesday 23 December 2026, week 52\nshot c0.ppm\nmenu Entry|New\nexpect What:\ntype Lunch\nclicktext Important\nshot c1.ppm\nkey Return\nexpect Lunch\nclicktext 28 2\nexpect What:\ntype Trip\n'
             'clicktext Mon 28\nshot c2.ppm\nclicktext 30\nexpect Wed 30 Dec 2026\nkey Return\nexpect Trip\nexpect Wednesday 30\nshot c3.ppm\nkey Right\nkey Right\nexpect Friday 1 January 2027, week 53\nexpect January 2027\nclick 60 60\nmenu File|Today\nexpect Wednesday 23\nmenu Entry|Delete\nabsent Lunch\nexpect Trip\nkey ^Q\n')
        self.script(d, s, EMU_MULTI='1'); self.assertEqual(open(os.path.join(d, 'CALENDAR.TXT')).read(), '2026-12-30 - Trip\n')
        self.script(d, 'expect Trip\nshot c4.ppm\nkey ^Q\n', EMU_MONO='1')
    def test_objects_in_basic(self):
        d = self.built('basobj', 'O.PRJ'); os.mkdir(os.path.join(d, 'SUB')); self.script(d, 'expect Pear\nclicktext Fig\nexpect Row 1 Fig\nclick 44 44\nexpect Picked Disk\nclick 44 44 2\nexpect Opened Disk\nclicktext Folder\nexpect Button 1\nabsent Pear\nclicktext SUB 2\nexpect Folder C:\\SUB\nshot b0.ppm\nkey ^Q\n', EMU_MULTI='1')
    def test_objects(self):
        d = self.built('objects', 'OBJ.PRJ')
        with open(os.path.join(d, 'objects.txt')) as h: s = h.read()
        for env in {}, {'EMU_MONO': '1'}: self.script(d, s, EMU_MULTI='1', **env)
        self.script(d, 'expect Pear\nshot o8.ppm\nclicktext Pear\nclicktext Cherry\nexpect Picked rows 1\nclicktext Icons\nexpect Button number 1\nshot o9.ppm\nkey ^Q\n', EMU_MULTI='1', EMU_FONT='10x20')
        p = os.path.join(d, 'BACK.FRM'); s = open(p).read(); write(d, 'BACK.FRM', s.replace('fill=11,7', 'fill=11,7 palette=SUN.IMG')); project(d, 'OBJ.PRJ', 'X.PRG'); write(d, 'script', 'expect Pear\nkey ^Q\n'); r = run([EMU, '-max', 4000, '-gem', 'script', 'X.PRG'], d, EMU_MULTI='1'); c = r.stdout.decode('latin-1'); self.assertEqual(c.count('COLOUR 2 ='), 2, c)          # its own colours, and the system's again
        self.script(d, 'expect Pear\nclicktext Cherry\nclicktext Cherry\nexpect Picked rows 1\nkey ^Q\n')
    def test_menu_entries(self):                # About and Preferences are forms; entries open forms and call routines; look-up in each language
        look = 'type %s\nkey Help\nexpect Shows a message\nkey Return'
        for mode, ext, word, want in ('', 'C', 'app_say', ['app_say(text);', 'f->result is']), ('BASIC', 'BAS', 'SAY', ['SAY a$', "' a$: the text"]), ('Assembler', 'S', 'app_say', ['jsr\t_app_say', '-(sp)\t; text: what to say', '; 4(sp) = f']):
            with self.subTest(mode or 'C'):
                f = self.ide('menus.txt', **({'EMU_LOWMEM': '1'} if ext == 'S' else {}), mode=mode, code=('type char *text = "Hi";\nkey Return\n' if ext == 'C' else '') + look % word); s = f('MEN.' + ext); p = f('MEN.PRJ')
                for t in want: self.assertIn(t, s)
                self.assertIn(' item "Preferences..." open=prefs click=menu_preferences checked\n line\n item "Quit', p); self.assertIn('version "1.0.5"', p); self.assertIn('modal settings done=prefs_done', f('PREFS.FRM')); self.assertIn('prefs.name=Fred', f('MEN.INF'))
    def test_ide_mixed(self): f = self.ide('mixed.txt'); self.assertIn('twice', f('MORE.BAS')); self.assertIn('kind gem', f('../../CLIPBRD/HAND/HAND.PRJ')); self.assertIn('PROCEDURE main_button1_click', f('../../LIB/ASKS/MORE.BAS')); self.assertIn('const char *greeting(const char *name, int n);', f('EXPORTS.H'))
    def test_accessory(self):                   # opened, closed by the AES, opened again; and as a program
        d = self.built('widgets', 'WIDGET.PRJ', lambda s: re.sub(r'(?m)^(menu| item| line).*\n', '', s).replace('forms 1', 'forms 1\nkind accessory')); s = 'message 40\nexpect Colour:\n'
        for env in {}, {'EMU_MULTI': '1'}: self.script(d, s + 'message 41\nabsent Colour:\n' + s + 'close\n' + s + 'close\nabsent Colour:\n', EMU_ACC='1', **env)
        self.script(d, 'expect Colour:\nclose\n')
    # EMU_MULTI: whatever would stop other programs (form_alert, a locked screen...) is a failure
    def test_widgets(self):
        for font in None, '8x8', '10x20', 'prop':
            with self.subTest(font): self.widgets(['widget.txt', 'alertw.txt'], font=font, EMU_MULTI='1')
    def test_widgets_mono(self): self.widgets(['widget.txt', 'alertw.txt'], EMU_MONO='1', EMU_MULTI='1')
    def test_widgets_single_tasking(self): self.widgets(['widget.txt'])
    # STREX: a script drives the program through its port, dialogs included
    def test_strex_widgets(self): self.widgets(['rexx.txt'], EMU_MULTI='1', EMU_REXX='1')
    def test_strex_ide(self): self.ide('rexx.txt', folder='.', EMU_MULTI='1', EMU_MINT='1', EMU_REXX='1')
    def test_debugger_window(self): self.widgets(['debug.txt'], debug=True, EMU_MULTI='1')
    def test_ide_multitasking(self):
        for font in None, '10x20', 'prop':
            with self.subTest(font): self.widgets_ide(font)
    def widgets_ide(self, font):
        f = self.ide('multi.txt', folder='.', EMU_MULTI='1', EMU_MINT='1', **({'EMU_FONT': font} if font else {})); m = f('MAIN.FRM')
        for want in 'tabs tabs1 ', 'combo combo1 ', '"Red\\nGreen" page=2', 'spin spin1 ', '"0 100" page=1 change=main_spin1_change', 'slider slider1 ', 'progress progress1 ': self.assertIn(want, m)
        self.assertIn('multitask 1', f('MUL.PRJ')); self.assertTrue(os.path.exists(os.path.join(self.where, 'MUL.PRG')))
    def test_forms(self): self.demo()
    def test_forms_mono(self): self.demo(EMU_MONO='1')
    def test_design_build_run(self): self.ide('form.txt')
    def test_mono(self): self.ide('form.txt', EMU_MONO='1')
    def test_basic_programs(self): f = self.ide('basic.txt'); self.assertEqual(f('../HELLO.TXT'), 'Hello\n'); self.assertIn('type basic', f('NOTES.PRJ')); self.assertIn('PROCEDURE main_button1_click\n  main_button1.text$="Pressed"', f('../../CLIPBRD/FORM1/FORM1.BAS').replace('\r', ''))
    def test_document_program(self): f = self.ide('docs.txt'); self.assertEqual(f('../HELLO.TXT'), 'Hello'); self.assertIn('kind documents', f('NOTES.PRJ'))
    def test_processors(self):
        for choice, cpu, want in ('Every Atari', '68000', None), ('68030', '68030', 'cpu 68030\n'), ('68030 + 68882', '68030fpu', 'cpu 68030+68882\n'), ('68040', '68040', 'cpu 68040\n'):
            with self.subTest(choice): p = self.ide('cpu.txt', choice=choice, EMU_CPU=cpu)('CPU.PRJ'); self.assertIn(want, p) if want else self.assertNotIn('\ncpu', p)
    def test_pc_gem(self):                      # a program for a PC: the same as the tools of this computer make it
        for choice, cpu in ('PC GEM, 8086', '8086'), ('PC GEM, 386', '386'), ('PC GEM, 386+387', '386+387'):
            with self.subTest(choice):
                f = self.ide('pc.txt', choice=choice, EMU_KB='8000'); self.assertIn('cpu %s\n' % cpu, f('PCT.PRJ')); a = open(os.path.join(self.where, 'PCT.APP'), 'rb').read(); self.assertEqual(a[:2], b'MZ'); self.assertGreater(len(a), 50000)
                self.assertEqual(a, open(os.path.join(self.where, '..', '..', 'DOZE', 'DRIVE_D', 'PCT.APP'), 'rb').read())
    def test_little_memory(self): self.ide('form.txt', EMU_KB='2000')
    def test_background_build(self): self.ide('mint.txt', EMU_MINT='1')
    def test_debugger(self): self.ide('debug.txt')
    def test_assembler_and_mixed(self): self.ide('asm.txt')
    T = ('T.C', 'T.H', 'R.S', 'T.PRJ')
    def test_declarations(self):       # each look-up left a numbered comment where it arrived
        f = self.ide('lookup.txt', self.T); at = {}
        for n in ('T.C', 'T.H', 'R.S'):
            for i, l in enumerate(f(n).split('\n')):
                for m in re.findall(r'/\*(\d)\*/', l): at[int(m)] = (n, i + 1)
        self.assertEqual(at, {0: ('T.C', 5), 1: ('T.C', 11), 2: ('T.C', 6), 3: ('T.C', 7), 4: ('R.S', 3), 5: ('T.C', 17), 6: ('T.C', 7), 7: ('T.C', 9), 8: ('T.H', 1)})
    def test_editor(self):
        f = self.ide('edit.txt', self.T); want = open(os.path.join(HERE, 'gui', 'ide', 'T.C')).read().replace('total', 'sum').split('\n'); del want[7]
        self.assertEqual(f('NEW.C'), 'xyz abc' + '\n'.join(want)); self.assertEqual(re.findall('file "(.*)"', f('T.PRJ')), ['R.S', 'NEW.C'])
    def test_designer(self):
        f = self.ide('design.txt'); m = f('MAIN.FRM').split('\n'); self.assertEqual(m[1:5], ['form main "DESX" window 320 192', 'list list1 16 8 120 64 "One\\nTwo"', 'check check1 184 8 120 16 "Check1"', 'check check2 200 24 120 16 "Check1"'])
        self.assertIn(' item "Ask\\t^A" click=show_ask\n item "Quit\\t^Q" click=app_quit', f('DES.PRJ')); self.assertIn('void show_ask(FORM *f, CONTROL *c)', f('DES.C')); self.assertIn('version "1.0b"', f('DES.PRJ'))

class LookUp(unittest.TestCase):                # LIB/API.TXT against the headers and the BASIC compiler
    SKIP = {'_ticks200', 'vsnprintf', 'vprintf', 'vfprintf', 'strtoull'}
    def entries(self, basic):
        with open(os.path.join(LIB, 'api.txt'), encoding='latin-1') as f: head, common, text = '', [], f.read().split('\n')
        for l in text:
            if not l or l[0] == ';': continue
            if l[0] == '@': head = l.split('|')[1]; common = []; continue
            if l[0] == '+': common.append(l[1:]); continue
            if (head == 'BASIC') == basic: p = l.split('|'); yield head, p[0], p[1:], set(n for q in p[2:] + common if q[0] != '=' for n in q.split('=')[0].split(',')), l
    def test_c(self):
        known = {}
        for h in ('form', 'draw', 'doc', 'easy', 'text', 'image', 'icon', 'drag', 'table', 'folder', 'toolbar', 'date', 'grid', 'share', 'meta', 'sound', 'full', 'blit', 'theme', 'shapes', 'hint', 'contact', 'chart', 'task', 'work', 'sprthrd', 'strex', 'gem', 'tos', 'stdio', 'string', 'stdlib', 'ctype', 'math'):
            t = open(os.path.join(LIB, h + '.h'), encoding='latin-1').read(); t = re.sub(r'/\*.*?\*/', ' ', t, flags=re.S); t = re.sub(r'(?m)^#.*(?:\\\n.*)*$', '', t); t = re.sub(r'\b(typedef\s+)?(struct|enum)\b\s*\w*\s*\{[^}]*\}[^;]*;', '', t)
            for d in t.split(';'):
                d = ' '.join(d.split()); m = re.match(r'(?!typedef|extern)[\w ]+?[ *]+(\w+)\(', d)
                if m and m[1] not in self.SKIP: known[m[1]] = (h.upper() + '.H', d + ';')
        seen = set()
        for head, p, rest, names, l in self.entries(False):
            n = re.search(r'(\w+)\(', p)[1]; seen.add(n); self.assertEqual(known.get(n), (head, p)); a = p[p.index('(')+1:-2]
            a = re.sub(r'\(\*(\w+)\)(\([^()]*\)|\[\w*\])', r'\1', a); need = [] if a in ('', 'void') else [re.search(r'(\w+|\.\.\.)$', x.strip())[1] for x in a.split(',')]
            for x in need: self.assertTrue(x == '...' or x in names, '%s: %s is not explained' % (n, x))
            self.assertEqual(p.startswith('void ') and not p.startswith('void *'), not any(r[0] == '=' for r in rest), l)
        self.assertEqual(set(known) - seen, set())
    def test_basic(self):                       # every function that the compiler knows, and every parameter
        with open(os.path.join(TOP, 'cc', 'bas.c')) as f: src = f.read()
        have = {m.upper() for t in re.findall(r'static const Fn f*fns\[\] = \{(.*?)\n', src.replace('},{', '}, {').replace('},\n', '}, ')) for m in re.findall(r'\{"([^"]+)"', t)} - {'TRUE', 'FALSE', 'PI', 'FRE', 'INP', 'WHITE', 'BLACK', 'RED', 'GREEN', 'BLUE', 'CYAN', 'YELLOW', 'MAGENTA', 'LIGHT_GREY', 'DARK_GREY'}
        seen = set()
        for head, p, rest, names, l in self.entries(True):
            m = re.match(r'(LINE INPUT|[A-Z]\w*\$?)[ (]?(.*?)\)?$', p); self.assertTrue(m, p); seen.add(m[1])
            for x in re.split('[,;]', m[2]): x = x.strip().lstrip('#'); self.assertTrue(not x or x[0] == '"' or x in names, '%s: %s is not explained' % (p, x))
        self.assertEqual(have - seen, set())
    def test_braces(self):                      # both styles, there and back; what the code says stays the same
        d = tempfile.mkdtemp(dir=WORK); shutil.copy(os.path.join(TOP, 'ide', 'braces.c'), d); write(d, 'ide.h', '#include <stdio.h>\n#include <stdlib.h>\n#include <string.h>\n#include <ctype.h>\n')
        write(d, 'm.c', '#include "ide.h"\nchar *braces(const char *s, int kr, int com);\nint main(int c, char **v) { static char b[60000]; FILE *f = fopen("IN", "r"), *o; int k, n = fread(b, 1, 59999, f); fclose(f); b[n] = 0; for (k = 0; k < 2; k++) { o = fopen(k ? "KR" : "OWN", "w"); fputs(braces(b, k, 0), o); fclose(o); } return 0; }\n')
        must([SPCC, '-quiet', '-L' + LIB, '-I' + d, '-o', 'B.S', 'm.c', 'braces.c'], d); must([SPASM, '-quiet', '-Ftos', '-o', 'B.TOS', 'B.S'], d)
        def go(s): write(d, 'IN', s); r = run([EMU, '-max', 4000, 'B.TOS'], d); self.assertEqual(r.returncode, 0, r.stdout); return [open(os.path.join(d, f)).read().replace('\r', '') for f in ('OWN', 'KR')]
        own = 'int f(int a)\n{\n    int t[2] = {\n        1, 2 };\n    if (a)  /* why { */\n    {\n        g("{");\n    }\n    else if (b)\n    {\n        h('+"'{'"+');\n    }\n    else\n    {\n        do\n        {\n            a--;\n        }\n        while (a);\n    }\n    if (x) { y(); }\n}\n#define M {\n'
        kr = 'int f(int a)\n{\n    int t[2] = {\n        1, 2 };\n    if (a) {  /* why { */\n        g("{");\n    } else if (b) {\n        h('+"'{'"+');\n    } else {\n        do {\n            a--;\n        }\n        while (a);\n    }\n    if (x) { y(); }\n}\n#define M {\n'
        self.assertEqual(go(own), [own, kr]); self.assertEqual(go(kr), [own, kr]); s = 'struct a {\n    int b;\n};\n'; self.assertEqual(go(s), ['struct a\n{\n    int b;\n};\n', s])
        for f in ('lib/newdoc.txt', 'lib/newgem.txt', 'ide/edit.c', 'lib/widget.c'):
            s = open(os.path.join(TOP, f)).read(); x, y = go(s); self.assertEqual(go(y)[0], x, f); self.assertEqual(go(x)[0], x, f)

class Machine(unittest.TestCase):               # a program says so if the machine is not the right one
    def test_refusal(self):
        d = tempfile.mkdtemp(dir=WORK); write(d, 'F.C', '#include <stdio.h>\nint main(void) { printf("runs"); return 0; }\n')
        for opts, good, bad in (['-m68030'], ('68030', '68030fpu', '68040'), ('68000',)), (['-m68882'], ('68030fpu', '68040'), ('68000', '68030')), (['-m68040'], ('68040',), ('68000', '68030')):
            must([SPCC, '-quiet', *opts, '-L' + LIB, '-o', 'F.S', 'F.C'], d); must([SPASM, '-quiet', '-Ftos', '-o', 'F.TOS', 'F.S'], d)
            for c in good + bad:
                r = run([EMU, 'F.TOS'], d, EMU_CPU=c)
                with self.subTest(opts=opts, cpu=c): self.assertEqual(r.stdout.decode()[:19], 'runs' if c in good else 'This program needs a'[:19])

class Debugger(unittest.TestCase):              # the text version, in a program without forms
    def test_steps(self):
        d = tempfile.mkdtemp(dir=WORK); open(os.path.join(d, 'F.C'), 'w').write('#include <stdio.h>\nint fact(int n)\n{\n    if (n < 2) return 1;\n    n = n * fact(n - 1);\n    return n;\n}\nint main(void)\n{\n    int r = fact(4);\n    printf("%d\\n", r);\n    return 0;\n}\n')
        must([SPCC, '-quiet', '-g', '-dbg=F.DBG', '-L' + LIB, '-o', 'F.S', 'F.C'], d); must([SPASM, '-quiet', '-align', '-dbg=F.DBG', '-Ftos', '-o', 'F.TOS', 'F.S'], d); open(os.path.join(d, 'F.DBG'), 'a').write('B 10 F.C\n')
        def lines(keys): r = subprocess.run([EMU, 'F.TOS'], cwd=d, input=keys.replace(' ', '\n').encode() + b'\n', stdout=subprocess.PIPE, timeout=60); return [int(x) for x in re.findall(rb'at F.C line (\d+)', r.stdout)]
        self.assertEqual(lines('n n n c'), [10, 11, 12, 13]); self.assertEqual(lines('s s s n n n c'), [10, 3, 4, 5, 6, 7, 11])
    def test_fpu(self):                         # each machine: a breakpoint, the FPU's registers, a double by name
        for cpu, opts in ('68030', ['-m68030']), ('68030fpu', ['-m68030', '-m68882']), ('68040', ['-m68040']):
            d = tempfile.mkdtemp(dir=WORK); write(d, 'F.C', '#include <stdio.h>\ndouble g;\nint main(void)\n{\n    int i; double t = 0;\n    for (i = 0; i < 4; i++) t += i * 0.5;\n    g = t + 0.25;\n    printf("%g\\n", t * g);\n    return 0;\n}\n')
            must([SPCC, '-quiet', '-g', '-dbg=F.DBG', *opts, '-L' + LIB, '-o', 'F.S', 'F.C'], d); must([SPASM, '-quiet', '-align', '-dbg=F.DBG', '-Ftos', '-o', 'F.TOS', 'F.S'], d); write(d, 'F.DBG', 'B 8 F.C\n', 'a')
            r = subprocess.run([EMU, 'F.TOS'], cwd=d, input=b'v g\nf\nn\nc\n', stdout=subprocess.PIPE, timeout=60, env=dict(os.environ, EMU_CPU=cpu)).stdout.decode('latin-1')
            with self.subTest(cpu): self.assertIn('Breakpoint at F.C line 8', r); self.assertIn(', 3.25', r); self.assertIn('9.75', r); self.assertIn('Step at F.C line 9', r); self.assertEqual(bool(re.search(r'fp[2-7]  3 ', r)), cpu != '68030', r)
if __name__ == '__main__':
    del sys.argv[1:5]
    try: unittest.main(verbosity=2, warnings='ignore')
    finally: shutil.rmtree(WORK, True)
