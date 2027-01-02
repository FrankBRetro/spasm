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
N64 = ['r%d' % i for i in range(8, 16)]; R64 = ['r' + r for r in R16] + N64; X = ['xmm%d' % i for i in range(16)]
Q32 = R32 + [r + 'd' for r in N64]; Q16 = R16 + [r + 'w' for r in N64]; Q8 = 'al cl dl bl spl bpl sil dil'.split() + [r + 'b' for r in N64]
def mem64(r, z=''):
    rs = r.choice([R64, Q32]); a, b = r.choice(rs), r.choice([x for x in rs if x[1:] != 'sp'])
    d = r.choice([0, 0, 4, -8, 127, -128, 128, 1000, -300]); ds = '%+d' % d if d else ''
    return z + ' [' + r.choice(['', '', '', '', 'fs:', 'gs:']) + [a + ds, a + '+' + b + ds, a + '+' + b + '*' + r.choice('248') + ds, b + '*' + r.choice('48') + ds, str(abs(d) + 4096)][r.randrange(5)] + ']'
def line64(r):
    z = r.choice(['byte', 'word', 'dword', 'dword', 'qword', 'qword']); regs = {'byte': Q8, 'word': Q16, 'dword': Q32, 'qword': R64}[z]
    reg = lambda: r.choice(regs); m = lambda: mem64(r, z); rm = lambda: reg() if r.random() < .5 else m(); w, v = r.choice(R64), r.choice(Q32)
    im = lambda: str(r.choice([0, 1, 5, 100] if z == 'byte' else [0, 1, 5, 127, 128, 1000, -1, -128, -129])); x, y = r.choice(X), r.choice(X)
    k = r.randrange(24)
    if k < 4: return '%s %s' % (r.choice('add or adc sbb and sub xor cmp'.split()), r.choice(['%s, %s' % (rm(), reg()), '%s, %s' % (reg(), m()), '%s, %s' % (m(), im()), '%s, %s' % (reg(), im())]))
    if k < 7: return 'mov ' + r.choice(['%s, %s' % (rm(), reg()), '%s, %s' % (reg(), m()), '%s, %s' % (m(), im()), '%s, %s' % (reg(), im())])
    if k == 7: return 'test %s, %s' % (rm(), r.choice([reg(), im()]))
    if k == 8: return '%s %s' % (r.choice('not neg mul imul div idiv inc dec'.split()), rm())
    if k == 9: return '%s %s, %s' % (r.choice('rol ror rcl rcr shl shr sar'.split()), rm(), r.choice(['1', 'cl', '5']))
    if k == 10: q = r.choice([(w, 'qword', R64), (v, 'dword', Q32)]); return 'imul %s, %s' % (q[0], r.choice([r.choice(q[2]), mem64(r, q[1])]) + r.choice(['', ', 10', ', 1000']))
    if k == 11: return '%s %s' % (r.choice(['push', 'pop']), r.choice([w, mem64(r, 'qword'), 'fs', 'gs']))
    if k == 12: return r.choice(['push 5', 'push -100', 'push 1000', 'lea %s, %s' % (r.choice([w, v]), mem64(r))])
    if k == 13: s = r.choice(['byte', 'word']); return '%s %s, %s' % (r.choice(['movzx', 'movsx']), r.choice([w, v]), r.choice([r.choice(Q8 if s == 'byte' else Q16), mem64(r, s)]))
    if k == 14: return 'movsxd %s, %s' % (w, r.choice([v, mem64(r, 'dword')]))
    if k == 15: return 'xchg %s, %s' % (mem64(r, z), reg())
    if k == 16: return r.choice('rep_movsb rep_movsd rep_movsq rep_stosq lodsb cbw cwd cdq cqo cdqe cwde pushfq popfq iretq syscall cpuid rdtsc rdmsr wrmsr swapgs pause mfence leave ret_8 retf clts'.split()).replace('_', ' ')
    if k == 17: return '%s %s' % (r.choice(['call', 'jmp']), r.choice([w, mem64(r, 'qword')]))
    if k == 18: return r.choice(['cmpxchg %s, %s' % (rm(), reg()), 'xadd %s, %s' % (rm(), reg()), 'bswap ' + r.choice([w, v]), 'cmov%s %s, %s' % (r.choice('e ne l ge b ae'.split()), w, r.choice([r.choice(R64), mem64(r, 'qword')])), 'set%s %s' % (r.choice('e ne l ge b ae'.split()), r.choice([r.choice(Q8), mem64(r, 'byte')]))])
    if k == 19: return '%s %s, %s, %s' % (r.choice(['shld', 'shrd']), r.choice([w, mem64(r, 'qword')]), r.choice(R64), r.choice(['cl', '7']))
    if k == 20: return r.choice(['bt %s, 5' % w, 'bts %s, %s' % (mem64(r, 'qword'), w), 'bsr %s, %s' % (w, r.choice(R64)), 'mov cr3, ' + w, 'mov %s, cr2' % w, 'mov cr8, rax', 'mov fs, ax', 'in al, dx', 'out dx, eax', 'lgdt ' + mem64(r), 'invlpg ' + mem64(r), 'fxsave ' + mem64(r), 'fld tword ' + mem64(r), 'fild ' + mem64(r, 'qword'), 'ltr ax'])
    if k == 21: o = r.choice('addsd mulsd subsd divsd sqrtsd addss divss cvtss2sd cvtsd2ss ucomisd comiss'.split()); return '%s %s, %s' % (o, x, r.choice([y, mem64(r)]))
    if k == 22: q = r.choice([(w, 'qword'), (v, 'dword')]); return r.choice(['cvtsi2sd %s, %s' % (x, r.choice([q[0], mem64(r, q[1])])), 'cvttsd2si %s, %s' % (q[0], r.choice([x, mem64(r)])), 'movq %s, %s' % (x, w), 'movq %s, %s' % (w, x), 'movd %s, %s' % (x, v), 'movd %s, %s' % (v, x), 'movq %s, %s' % (x, r.choice([y, mem64(r, 'qword')])), 'movq %s, %s' % (mem64(r, 'qword'), x)])
    a = r.choice(['movsd', 'movss', 'movups', 'movaps', 'movdqa', 'movdqu']); return r.choice(['%s %s, %s' % (a, x, r.choice([y, mem64(r)])), '%s %s, %s' % (a, mem64(r), x), 'xorpd %s, %s' % (x, y), 'packuswb %s, %s' % (x, y), 'movntdq %s, %s' % (mem64(r), x), 'movnti %s, %s' % (mem64(r), r.choice([v, w]))])
TWO = ('addps mulps subps divps sqrtps minps maxps minss maxss addss mulss subss divss addsd mulsd addpd mulpd subpd divpd sqrtpd minpd maxpd andps andnps orps xorps unpcklps unpckhps unpcklpd unpckhpd cvtdq2ps cvtps2dq cvttps2dq cvtps2pd cvtpd2ps cvtdq2pd '
       'punpcklbw punpcklwd punpckldq punpcklqdq punpckhbw punpckhwd punpckhdq punpckhqdq packsswb packssdw packuswb pcmpgtb pcmpgtw pcmpgtd pcmpeqb pcmpeqw pcmpeqd pand pandn por pxor paddb paddw paddd paddq psubb psubw psubd psubq paddsw psubsw pmaxsw '
       'pminsw pmaxub pminub pmaddwd pmulhw pmullw pmuludq psadbw psrlw psrld psrlq psraw psrad psllw pslld psllq movaps movups movapd movupd movdqa movdqu').split()
def packed(r, bits):                            # SSE, SSE2
    x = lambda: 'xmm%d' % r.randrange(8 if bits == 32 else 16); g = lambda: r.choice(R32); m = lambda: mem(r, 32).strip().replace('es:', '').replace('ss:', '') if bits == 32 else '[%s%s]' % (r.choice(['rax', 'r9', 'rsp', 'rbp+rcx*4', 'r13+r12*8']), r.choice(['', '+5', '-4000'])); k = r.randrange(12)
    if k < 6: return '%s %s, %s' % (r.choice(TWO), x(), r.choice([x(), m()]))
    if k == 6: return '%s %s, %s, %d' % (r.choice('shufps shufpd cmpps cmppd cmpss cmpsd pshufd pshuflw pshufhw'.split()), x(), r.choice([x(), m()]), r.randrange(8))
    if k == 7: return '%s %s, %d' % (r.choice('psrlw psrld psrlq psraw psrad psllw pslld psllq psrldq pslldq'.split()), x(), r.randrange(16))
    if k == 8: return '%s %s, %s' % (r.choice('movaps movups movapd movupd movdqa movdqu movlps movhps movlpd movhpd movss movsd movq'.split()), m(), x())
    if k == 9: return r.choice(['movhlps %s, %s' % (x(), x()), 'movlhps %s, %s' % (x(), x()), 'movmskps %s, %s' % (g(), x()), 'pmovmskb %s, %s' % (g(), x()), 'pextrw %s, %s, 3' % (g(), x()), 'pinsrw %s, %s, 5' % (x(), g())])
    if k == 10: return r.choice(['movd %s, %s' % (x(), g()), 'movd %s, %s' % (g(), x()), 'movd %s, %s' % (x(), m()), 'cvtsi2ss %s, %s' % (x(), g()), 'cvttss2si %s, %s' % (g(), x()), 'cvtsi2sd %s, %s' % (x(), g())])
    return r.choice(['movlps %s, %s', 'movhps %s, %s', 'movlpd %s, %s', 'movhpd %s, %s', 'movss %s, %s', 'movsd %s, %s', 'movq %s, %s']) % (x(), m())
class Nasm(unittest.TestCase):
    @unittest.skipUnless(NASM, 'no NASM here')
    @unittest.skipUnless(NASM, 'no nasm')
    def test_packed(self):
        for bits, seed in ((32, 1), (32, 2), (64, 3), (64, 4)):
            r = random.Random(seed); ls = [packed(r, bits) for i in range(1500)]
            a = ours('\tbits\t%d\n' % bits + ''.join('\t%s\n' % l for l in ls)); b = theirs('\tbits\t%d\n' % bits + ''.join('\t%s\n' % l for l in ls))
            if a != b:
                for l in ls: self.assertEqual(ours('\tbits\t%d\n\t%s\n' % (bits, l)), theirs('\tbits\t%d\n\t%s\n' % (bits, l)), l)
    def test_same_code(self):
        for bits in (16, 32, 64):
            r = random.Random(bits); ls = []
            while len(ls) < 6000:
                l = line(r, bits) if bits < 64 else line64(r)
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
        for bits in (16, 32, 64):
            r = random.Random(7); n = 400; s = []
            for i in range(n):
                s.append('l%d:' % i); s.append('\t%s l%d' % (r.choice(['jmp', 'je', 'jb', 'jg', 'call', 'jns']), min(n - 1, max(0, i + r.randrange(-60, 60))))); s += ['\tnop'] * r.randrange(4)
            t = '\tbits %d\n%s\n' % (bits, '\n'.join(s)); self.assertEqual(ours(t), theirs(('cpu 8086\n' if bits == 16 else '') + t))
    @unittest.skipUnless(NASM, 'no NASM here')
    def test_labels(self):                      # 64 bits: how far a variable is from here, with a number behind it, too
        t = 'a: dd 1\n\tmov eax, [%sa]\n\tmov dword [%sb+4], 1000\n\tcmp byte [%sa], 5\n\tadd [%sb], r9\n\tlea rdi, [%sb]\n\tmov eax, b\n\tmovsd xmm9, [%sb]\n\tmov eax, [ebx*4+b]\nb: dd 2, 3\n'
        self.assertEqual(ours('\tbits 64\n' + t.replace('%s', ''), '-org=0x400000'), theirs('bits 64\norg 0x400000\n' + t.replace('%s', 'rel ')))
        self.assertEqual(ours('\tbits 64\n\tmov rax, 0x12345678:0x9abcdef0\n\tmov r9, -1:5\n'), theirs('bits 64\n\tmov rax, 0x123456789abcdef0\n\tmov r9, 0xffffffff00000005\n'))
class Data(unittest.TestCase):
    def test_as_spasm(self):
        self.assertEqual(ours('\tsection\tdata\na:\tdc.b\t1,"ab",\'c\',0\n\teven\nb:\tdc.w\t-1,$1234,b-a\n\tdc.l\tb+4,%101\n\tdcb.b\t3,7\n\tds.b\t2\n\tdcb.w\t2,5\n'), b'\1abc\0\0\xff\xff\x34\x12\6\0\x0a\0\0\0\5\0\0\0\7\7\7\0\0\5\0\5\0')
    def test_if(self): self.assertEqual(ours('X\tequ\t3\n\tifd\tX\n\tdc.b\tX\n\tifnd\tX\n\tdc.b\t9\n\telse\n\tdc.b\tX*2\n\tendc\n\telse\n\tdc.b\t8\n\tendc\n\tif\tX=3\n\tdc.b\t1\n\tendc\n'), b'\3\6\1')
    def test_local(self): self.assertEqual(ours('a:\n.x:\tdc.b\t1\nb:\tdc.b\t.y-b\n.x:\tdc.b\t2\n.y:\n'), b'\1\2\2')
    def test_errors(self):
        for s, t in (('\tmov eax,[nowhere]\n', 'nowhere'), ('\tfrob eax\n', 'frob'), ('a:\na:\n', 'twice'), ('\tmov [ebx],5\n', 'dword'), ('\tmov ax,ebx\n', 'sizes')):
            wr('a.s', s); r = run(AS, '-quiet', '-Fbin', '-o', 'a.bin', 'a.s'); self.assertEqual(r.returncode, 1); self.assertIn(t, r.stderr)
unittest.main(warnings='ignore')
