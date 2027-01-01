#!/usr/bin/env python3
"""spasm86's tests. python3 tests/run_asm86_tests.py spasm86
What it makes is compared with what NASM makes of the same lines; without NASM those tests are skipped."""
import os, random, shutil, subprocess, sys, tempfile, unittest
AS = os.path.abspath(sys.argv.pop(1)); TMP = tempfile.mkdtemp(); NASM = shutil.which('nasm')
R8 = 'al cl dl bl ah ch dh bh'.split(); R16 = 'ax cx dx bx sp bp si di'.split(); R32 = ['e' + r for r in R16]; SEG = 'es cs ss ds fs gs'.split()
def run(*a): return subprocess.run(a, cwd=TMP, capture_output=True, text=True)
def wr(n, t): open(os.path.join(TMP, n), 'w').write(t)
def ours(src, *o):
    wr('a.s', src); r = run(AS, '-quiet', '-Fbin', *o, '-o', 'a.bin', 'a.s')
    if r.returncode: raise AssertionError(r.stderr)
    return open(os.path.join(TMP, 'a.bin'), 'rb').read()
def theirs(src):
    wr('n.asm', src); r = run(NASM, '-f', 'bin', '-Ox', '-o', 'n.bin', 'n.asm')
    if r.returncode: raise AssertionError(r.stderr)
    return open(os.path.join(TMP, 'n.bin'), 'rb').read()
def mem(r, bits, z=''):
    seg = r.choice(['', '', '', '', 'es:', 'fs:' if bits == 32 else 'cs:', 'ss:'])
    d = r.choice([0, 0, 4, -8, 127, -128, 128, 1000, -300]); ds = '%+d' % d if d else ''
    if bits == 32:
        k = r.randrange(5); a, b = r.choice(R32), r.choice([x for x in R32 if x != 'esp'])
        s = [a + ds, a + '+' + b + ds, a + '+' + b + '*' + r.choice('248') + ds, b + '*' + r.choice('48') + ds, str(abs(d) + 4096)][k]
    else: s = r.choice(['bx', 'si', 'di', 'bp', 'bx+si', 'bx+di', 'bp+si', 'bp+di']) + ds if r.random() < .85 else str(abs(d) + 300)
    return z + ' [' + seg + s + ']'
def line(r, bits):
    z = r.choice(['byte', 'word', 'dword'] if bits == 32 else ['byte', 'word', 'word', 'dword']); regs = {'byte': R8, 'word': R16, 'dword': R32}[z]
    reg = lambda: r.choice(regs); rm = lambda: reg() if r.random() < .5 else mem(r, bits, z); m = lambda: mem(r, bits, z)
    im = lambda: str(r.choice([0, 1, 5, 100] if z == 'byte' else [0, 1, 5, 127, 128, 1000, -1, -128, -129]))
    w = r.choice(R16 if bits == 16 else R32); wz = 'word' if bits == 16 else 'dword'
    k = r.randrange(26)
    if k < 5: o = r.choice('add or adc sbb and sub xor cmp'.split()); return '%s %s' % (o, r.choice(['%s, %s' % (rm(), reg()), '%s, %s' % (reg(), m()), '%s, %s' % (m(), im()), '%s, %s' % (reg(), im())]))
    if k < 9: return 'mov ' + r.choice(['%s, %s' % (rm(), reg()), '%s, %s' % (reg(), m()), '%s, %s' % (m(), im()), '%s, %s' % (reg(), im())])
    if k == 9: return 'test %s, %s' % (rm(), r.choice([reg(), im()]))
    if k == 10: return '%s %s' % (r.choice('not neg mul imul div idiv inc dec'.split()), rm())
    if k == 11: return '%s %s, %s' % (r.choice('rol ror rcl rcr shl shr sar'.split()), rm(), r.choice(['1', 'cl', '5']))
    if k == 12: return 'imul %s, %s' % (w, r.choice([w, mem(r, bits, wz)]) + r.choice(['', ', 10', ', 1000']))
    if k == 13: return '%s %s' % (r.choice(['push', 'pop']), r.choice([w, mem(r, bits, wz), 'ds', 'es', 'ss']))
    if k == 14: return 'push ' + r.choice(['5', '-100', '1000'])
    if k == 15: return '%s %s, %s' % (r.choice(['lea', 'les', 'lds']), w, mem(r, bits))
    if k == 16: s = r.choice(['byte', 'word']); return '%s %s, %s' % (r.choice(['movzx', 'movsx']), r.choice(R32), r.choice([r.choice(R8 if s == 'byte' else R16), mem(r, bits, s)]))
    if k == 17: return 'xchg %s, %s' % (rm(), reg())
    if k == 18: return r.choice('rep_movsb rep_movsd rep_stosw repne_scasb lodsb cbw cwd cdq cwde pushf popf cld std ret leave nop int_33 retf ret_8 pusha popa sahf clc stc iret'.split()).replace('_', ' ')
    if k == 19: return 'mov %s, %s' % r.choice([('ds', 'ax'), ('es', 'word [bx]' if bits == 16 else 'word [ebx+4]'), ('ax', 'ds'), ('bx', 'ss')] if bits == 16 else [('ds', 'ax')])
    if k == 20: return '%s %s' % (r.choice(['call', 'jmp']), r.choice([w, mem(r, bits, wz), mem(r, bits, 'far')]))
    if k == 21: f = r.choice('fadd fmul fcom fcomp fsub fsubr fdiv fdivr fld fst fstp'.split()); return '%s %s' % (f, mem(r, bits, r.choice(['dword', 'qword'])))
    if k == 22: return r.choice(['fild ' + mem(r, bits, r.choice(['word', 'dword', 'qword'])), 'fistp ' + mem(r, bits, r.choice(['word', 'dword', 'qword'])), 'faddp st1, st0', 'fsubp st1, st0', 'fsubrp st1, st0', 'fdivp st1, st0', 'fdivrp st1, st0', 'fmulp st1, st0', 'fxch st1', 'fld st0', 'fld st3', 'fstp st1', 'fadd st0, st2', 'fsub st0, st3', 'fsub st2, st0', 'fdivr st0, st1', 'fdiv st1, st0', 'fchs', 'fabs', 'fsqrt', 'fcompp', 'fnstsw ax', 'fnstcw ' + mem(r, bits, 'word'), 'fldcw ' + mem(r, bits, 'word'), 'fld1', 'fldz', 'fyl2x', 'f2xm1', 'fscale', 'frndint', 'fprem', 'fpatan', 'fld tword ' + mem(r, bits), 'fstp tword ' + mem(r, bits)])
    if k == 23: return '%s %s, %s, %s' % (r.choice(['shld', 'shrd']), r.choice([w, mem(r, bits, wz)]), r.choice(R16 if bits == 16 else R32), r.choice(['cl', '7']))
    if k == 24: return 'set%s %s' % (r.choice('e ne l ge b ae'.split()), r.choice([r.choice(R8), mem(r, bits, 'byte')]))
    return r.choice(['in al, 96', 'in al, dx', 'out dx, al', 'out 32, al', 'in ax, dx', 'bt %s, 5' % w, 'bts %s, %s' % (mem(r, bits, wz), w), 'bsr %s, %s' % (w, w), 'enter 20, 0', 'mov al, [5000]', 'mov [5000], ax', 'mov cr0, eax', 'mov eax, cr0'])
class Nasm(unittest.TestCase):
    @unittest.skipUnless(NASM, 'no NASM here')
    def test_same_code(self):
        for bits in (16, 32):
            r = random.Random(bits); ls = []
            while len(ls) < 6000:
                l = line(r, bits)
                if l not in ls[-50:]: ls.append(l)
            if ours('\tbits %d\n' % bits + ''.join('\t%s\n' % l for l in ls)) == theirs('bits %d\n' % bits + '\n'.join(ls) + '\n'): continue
            bad = []
            for l in ls:
                try: a, b = ours('\tbits %d\n\t%s\n' % (bits, l)), theirs('bits %d\n%s\n' % (bits, l))
                except AssertionError as e: bad.append(l + ': ' + str(e)); continue
                if a != b: bad.append('%s: %s not %s' % (l, a.hex(), b.hex()))
                if len(bad) > 30: break
            self.fail('%d bits\n' % bits + '\n'.join(bad))
    @unittest.skipUnless(NASM, 'no NASM here')
    def test_jumps(self):
        for bits in (16, 32):
            r = random.Random(7); n = 400; s = []
            for i in range(n):
                s.append('l%d:' % i); s.append('\t%s l%d' % (r.choice(['jmp', 'je', 'jb', 'jg', 'call', 'jns']), min(n - 1, max(0, i + r.randrange(-60, 60))))); s += ['\tnop'] * r.randrange(4)
            t = '\tbits %d\n%s\n' % (bits, '\n'.join(s)); self.assertEqual(ours(t), theirs(('cpu 8086\n' if bits == 16 else '') + t))
class Data(unittest.TestCase):
    def test_as_spasm(self):
        self.assertEqual(ours('\tsection\tdata\na:\tdc.b\t1,"ab",\'c\',0\n\teven\nb:\tdc.w\t-1,$1234,b-a\n\tdc.l\tb+4,%101\n\tdcb.b\t3,7\n\tds.b\t2\n\tdcb.w\t2,5\n'), b'\1abc\0\0\xff\xff\x34\x12\6\0\x0a\0\0\0\5\0\0\0\7\7\7\0\0\5\0\5\0')
    def test_if(self): self.assertEqual(ours('X\tequ\t3\n\tifd\tX\n\tdc.b\tX\n\tifnd\tX\n\tdc.b\t9\n\telse\n\tdc.b\tX*2\n\tendc\n\telse\n\tdc.b\t8\n\tendc\n\tif\tX=3\n\tdc.b\t1\n\tendc\n'), b'\3\6\1')
    def test_local(self): self.assertEqual(ours('a:\n.x:\tdc.b\t1\nb:\tdc.b\t.y-b\n.x:\tdc.b\t2\n.y:\n'), b'\1\2\2')
    def test_errors(self):
        for s, t in (('\tmov eax,[nowhere]\n', 'nowhere'), ('\tfrob eax\n', 'frob'), ('a:\na:\n', 'twice'), ('\tmov [ebx],5\n', 'dword'), ('\tmov ax,ebx\n', 'sizes')):
            wr('a.s', s); r = run(AS, '-quiet', '-Fbin', '-o', 'a.bin', 'a.s'); self.assertEqual(r.returncode, 1); self.assertIn(t, r.stderr)
unittest.main(warnings='ignore')
