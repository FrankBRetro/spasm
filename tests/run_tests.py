#!/usr/bin/env python3
"""spasm's unit tests: python3 tests/run_tests.py [path/to/spasm]   (Python 3 standard library only)"""
import os, struct, subprocess, sys, tempfile, unittest
from fractions import Fraction

HERE = os.path.dirname(os.path.abspath(__file__))
SPASM = os.path.abspath(sys.argv.pop(1)) if len(sys.argv) > 1 and not sys.argv[1].startswith('-') else os.path.join(HERE, '..', 'spasm')
TMP = tempfile.mkdtemp(prefix='spasm')

def read(path, mode='rb'):
    with open(path, mode) as f: return f.read()

def run(src, *opts, files=None, name='t.s'):
    out = os.path.join(TMP, 'out')
    if os.path.exists(out): os.remove(out)
    for n, d in {name: src, **(files or {})}.items():
        with open(os.path.join(TMP, n), 'wb') as f: f.write(d if isinstance(d, bytes) else d.encode('latin1'))
    r = subprocess.run([SPASM, '-quiet', *opts, '-o', 'out', name], cwd=TMP, capture_output=True, text=True, errors='replace')
    if os.environ.get('SPASM_TOS'): r.stderr = r.stdout             # the Atari has one output for both
    return r, (read(out) if os.path.exists(out) else None)

class Base(unittest.TestCase):
    def asm(self, src, *opts, **k):
        r, b = run(src, *opts, **k)
        self.assertEqual(r.returncode, 0, r.stderr + '\nsource:\n' + src)
        return b
    def hex(self, src, want, *opts, **k): self.assertEqual(self.asm(src, *opts, **k).hex(), want, src)
    def bad(self, src, text, *opts, **k):
        r, b = run(src, *opts, **k)
        self.assertNotEqual(r.returncode, 0, 'no error for: ' + src)
        self.assertIsNone(b, 'an output file was written in spite of errors')
        self.assertIn(text, r.stderr)

class Opcodes(Base):
    def test_table(self):
        opts = []
        for ln in read(os.path.join(HERE, 'opcodes.txt'), 'r').split('\n'):
            if not ln or ln[0] == '#': continue
            if ln[0] == '@': opts = ln[1:].split(); continue
            src, want = ln.rsplit('|', 1); want = want.strip()
            text = ''.join((x if x.startswith('lab:') else ' ' + x) + '\n' for x in src.strip().split('\\n'))
            with self.subTest(src=src.strip(), opts=' '.join(opts)):
                got = self.asm(text, *opts).hex()
                if want.endswith('*'): got, want = got[:len(want) - 1], want[:-1]
                self.assertEqual(got, want)

class Passes(Base):
    # later passes reuse the bytes of instructions without symbols: not of those that depend on where they are
    def test_place_dependent(self):
        # the forward branch grows in pass 2 and moves what follows
        t = '\torg $1000\n\tbra end\ns:\tnop\n\tmove.w #*-s,d0\n\tmoveq #1,d1\n\tmove.l #*,d2\n\tds.b 200\nend:\trts\n'
        self.assertEqual(self.asm(t)[:20].hex(), '600000d8' + '4e71' + '303c0002' + '7201' + '243c0000100c'[:12] + '0000')
    def test_label_before_conditional(self):
        self.hex(' bra.s a\n nop\na: ifd X\n nop\nb: endc\n bra.s b\nx: if 0\ny: nop\n endif\n bra.s x\n', '60024e7160fe60fe')
    def test_macro_over_mnemonic(self):
        self.hex(' nop\n nop\nnop macro\n moveq #1,d0\n endm\n nop\n nop\n', '4e714e7170017001')
    def test_cpu_changes(self):
        self.hex(' moveq #0,d0\n mc68020\n extb.l d0\n mc68000\n moveq #0,d0\n bra x\n ds.b 130\nx: rts\n', '700049c0700060000084' + '00' * 130 + '4e75')

class Expressions(Base):
    def val(self, e, want): self.hex(' dc.l %s\n' % e, '%08x' % (want & 0xffffffff))
    def test_numbers(self):
        for e, v in [('$ff', 255), ('%1010', 10), ('@17', 15), ('0x1F', 31), ('123', 123), ("'A'", 65), ('"AB"', 0x4142), ("'ABCD'", 0x41424344), ("''''", 39)]: self.val(e, v)
    def test_precedence(self):
        for e, v in [('2+3*4', 14), ('(2+3)*4', 20), ('1+2<<3', 17), ('1+6&3', 3), ('2*3|1', 6), ('10-3-2', 5), ('100/7', 14), ('100//7', 2), ('100%7', 2), ('-7/2', -3), ('~5', ~5), ('5^1', 4), ('-(3-5)', 2)]: self.val(e, v)
    def test_truth_is_minus_one(self):
        for e, v in [('3<4', -1), ('3>4', 0), ('3=3', -1), ('3<>3', 0), ('3!=4', -1), ('1&&0', 0), ('1||0', -1), ('!0', -1), ('!5', 0), ('4>=4', -1)]: self.val(e, v)
    def test_distances(self): self.hex('a: nop\n nop\nb: dc.w b-a,*-a\n', '4e714e7100040004')
    def test_forward(self): self.hex(' dc.w y\ny equ x+1\nx equ 4\n', '0005')
    def test_errors(self):
        self.bad(' dc.l 1/0\n', 'division by zero'); self.bad(' dc.w nope\n', 'undefined symbol <nope>'); self.bad(' dc.b 256\n', 'does not fit')
        self.bad(' dc.b (1+2\n', 'missing )'); self.bad('a: nop\nb: dc.l a+b\n', 'illegal addition')
    def test_limits(self): self.hex(' dc.b -128,255\n dc.w -32768,65535\n', '80ff8000ffff')

class Symbols(Base):
    def test_locals(self): self.hex('a: bra.s .x\n.x: nop\nb: bra.s .x\n nop\n.x: rts\n'.replace('a: bra.s .x\n', 'a: bra.s .x\n nop\n'), '60024e714e7160024e714e75')
    def test_dollar_locals(self): self.hex('a: nop\n1$: bra.s 1$\nb: nop\n1$: bra.s 1$\n', '4e7160fe4e7160fe')
    def test_scoped(self): self.hex('a: nop\n.x: nop\nb: dc.w a\\.x-a\n', '4e714e710002')
    def test_set(self): self.hex('x set 1\n dc.b x\nx set x+1\n dc.b x\n', '0102')
    def test_twice(self): self.bad('a: nop\na: nop\n', 'already defined')
    def test_equr_reg(self): self.hex('cnt equr d3\nrl reg d0-d1/a0\n moveq #1,cnt\n movem.l rl,-(sp)\n movem.l (sp)+,rl\n', '760148e7c0804cdf0103')
    def test_label_without_colon(self): self.hex('lab nop\n bra.s lab\n', '4e7160fc')
    def test_indented_label(self): self.hex('  lab: nop\n bra.s lab\n', '4e7160fc')
    def test_case(self): self.bad('Lab: nop\n bra.s lab\n', 'undefined'); self.hex('Lab: nop\n bra.s lab\n', '4e7160fc', '-nocase')
    def test_define(self): self.hex(' dc.b FOO,BAR\n', '0701', '-DFOO=7', '-DBAR')
    def test_register_like_names(self): self.hex('d0x equ 5\na7b equ 6\n dc.b d0x,a7b\n', '0506')

class Directives(Base):
    def test_dc(self): self.hex(' dc.b 1,"ab",0\n dc.w $1234,\'a\'\n dc.l -1\n', '0161620012340061ffffffff')
    def test_strings(self): self.hex(' dc.b "it""s",\'a;b\' ; comment\n', '697422736 13b62'.replace(' ', ''))
    def test_escapes(self): self.hex(' dc.b "a\\n\\t\\\\"\n', '610a095c'); self.hex(' dc.b "a\\n"\n', '615c6e', '-noesc')
    def test_dcb_ds(self): self.hex(' dcb.w 2,$abcd\n dcb.b 3,1\n ds.b 1\n ds.l 1\n', 'abcdabcd01010100' + '00000000')
    def test_even_align(self): self.hex(' dc.b 1\n even\n dc.b 2\n cnop 0,4\n dc.b 3\n align 3\n dc.b 4\n', '01000200' + '03000000' + '04')
    def test_cnop_offset(self): self.hex(' dc.b 1\n cnop 2,4\n dc.b 3\n', '01000000000003')
    def test_auto_align(self): self.hex(' dc.b 1\nx: dc.w x\n', '01000002', '-align')
    def test_rs(self): self.hex(' rsreset\na rs.b 1\nb rs.w 1\nc rs.l 2\nd rs.b 0\n dc.b a,b,c,d\n', '0002040c')
    def test_rsset(self): self.hex(' rsset 8\na rs.w 1\nb rs.w 0\n dc.b a,b\n', '080a')
    def test_dr(self): self.hex('t: dr.w a,b\na: nop\nb: nop\n', '000400044e714e71')
    def test_cargs(self): self.hex(' cargs #8,x.w,y.l,z.w\n dc.b x,y,z\n', '08' + '0a0e')
    def test_org_rorg(self): self.hex(' org $1000\na: jmp a\n rorg $2000\nb: jmp b\n rend\nc: jmp c\n', '4ef900001000' + '4ef900002000' + '4ef90000100c', '-no-opt')
    def test_offset(self): self.hex(' offset 4\na: ds.w 1\nb: ds.l 1\nc:\n section code\n dc.b a,b,c\n', '04060a')
    def test_include_incbin(self): self.hex(' include "i.i"\n incbin "b.bin",1,2\n dc.b k\n', 'bbcc09', files={'i.i': 'k equ 9\n', 'b.bin': b'\xaa\xbb\xcc\xdd'})
    def test_end(self): self.hex(' nop\n end\n garbage here\n', '4e71')
    def test_fail_assert(self): self.bad(' fail stop here\n', 'stop here'); self.bad(' assert 1=2,"no"\n', 'assertion failed')
    def test_printt(self): r, _ = run(' printt "hello"\n printv 255\n nop\n'); self.assertEqual(r.stdout, 'hello\n$FF 255\n')
    def test_comments(self): self.hex('* a\n; b\n nop this is a comment\n   * c\n moveq #1,d0 comment\n\n', '4e717001')
    def test_crlf_and_eof(self): self.hex(' nop\r\n rts\r\n\x1a', '4e714e75')
    def test_bss_data(self): self.bad(' section x,bss\n dc.w 1\n', 'BSS')
    def test_unknown(self): self.bad(' frobnicate d0\n', 'unknown operation <frobnicate>')
    def test_dotted(self): self.hex(' .if 0\n .dc.b 1\n .else\n .dc.b 2\n .endif\n .rept 2\n .dc.b 3\n .endr\n', '020303')
    def test_equals(self): self.hex('x=5\ny = 6\n dc.b x,y\n', '0506')

class Conditionals(Base):
    def test_if(self):
        for c, w in [('if 1', '01'), ('ifeq 1', '02'), ('ifne 0', '02'), ('ifgt 3', '01'), ('iflt 3', '02'), ('ifge 0', '01'), ('ifle 1', '02'), ('ifd nope', '02'), ('ifnd nope', '01'), ('ifc "a","a"', '01'), ('ifnc a,b', '01'), ('ifb', '01')]:
            with self.subTest(c): self.hex(' %s\n dc.b 1\n else\n dc.b 2\n endc\n' % c, w)
    def test_nested(self): self.hex(' if 0\n if 1\n dc.b 1\n else\n dc.b 2\n endc\n else\n dc.b 3\n endc\n', '03')
    def test_elif(self): self.hex('x equ 2\n if x=1\n dc.b 1\n elif x=2\n dc.b 2\n elif x=2\n dc.b 9\n else\n dc.b 3\n endif\n', '02')
    def test_ifd_order(self): self.hex(' ifd later\n dc.b 1\n else\n dc.b 0\n endc\nlater equ 1\n', '00')
    def test_iif(self): self.hex(' iif 1 dc.b 5\n iif 0 dc.b 6\n', '05')
    def test_open(self): self.bad(' if 1\n nop\n', 'no ENDC'); self.bad(' endc\n', 'without IF')
    def test_forward(self): self.bad(' if later\n nop\n endc\nlater equ 1\n', 'not defined yet')

class Macros(Base):
    def test_args(self): self.hex('m macro\n dc.b \\1,\\2,NARG\n endm\n m 1,2\n m 3,4,5\n', '010202030403')
    def test_name_after(self): self.hex(' macro m\n dc.b \\1\n endm\n m 7\n', '07')
    def test_ext(self): self.hex('m macro\n move.\\0 d0,d1\n endm\n m.b\n m.l\n', '12002200')
    def test_unique(self): self.hex('m macro\n bra.s l\\@\n nop\nl\\@: nop\n endm\n m\n m\n', '60024e714e71' * 2)
    def test_brackets(self): self.hex('m macro\n dc.b \\1\n endm\n m <1,2,3>\n', '010203')
    def test_ea_args(self): self.hex('m macro\n move.l \\1,\\2\n endm\n m 4(a0,d1.w),(a1)+\n', '22f01004')
    def test_nested(self): self.hex('a macro\n dc.b \\1\n endm\nb macro\n a \\1+1\n a \\2\n endm\n b 1,5\n', '0205')
    def test_mexit(self): self.hex('m macro\n dc.b 1\n if \\1\n mexit\n endc\n dc.b 2\n endm\n m 1\n m 0\n', '010102')
    def test_recursion_stops(self): r, _ = run('m macro\n m\n endm\n m\n'); self.assertIn('too many nested', r.stderr)
    def test_carg(self): self.hex('m macro\n dc.b \\+,\\+\n endm\n m 1,2\n', '0102')
    def test_narg_conditional(self): self.hex('m macro\n if NARG=2\n dc.b \\2\n else\n dc.b \\1\n endc\n endm\n m 1\n m 1,2\n', '0102')
    def test_rept(self): self.hex(' rept 3\n dc.b REPTN\n endr\n', '000102')
    def test_rept_nested(self): self.hex(' rept 2\n rept 2\n dc.b 1\n endr\n dc.b 2\n endr\n', '010102010102')
    def test_irp(self): self.hex(' irp x,1,2,5\n dc.b \\x\n endr\n irpc c,abc\n dc.b "\\c"\n endr\n', '010205616263')
    def test_forward_size(self): self.bad(' ds.b n\nn equ 1\n', 'not defined yet')

class Floats(Base):
    @staticmethod
    def exact(text, mb, eb):
        """correctly rounded, with exact fractions"""
        neg = text[0] == '-'; f = abs(Fraction(text)); bias = (1 << (eb - 1)) - 1
        if not f: return neg, 0, 0
        e = 0
        while f >= 2: f /= 2; e += 1
        while f < 1: f *= 2; e -= 1
        m = f * (1 << (mb - 1)); r = m.numerator // m.denominator; rest = m - r
        if rest > Fraction(1, 2) or (rest == Fraction(1, 2) and r & 1): r += 1
        if r >> mb: r >>= 1; e += 1
        return neg, e + bias, r
    def test_values(self):
        for t in ['1', '1.5', '-2.25', '0.1', '3.14159265358979323846', '1e10', '-1e-10', '123456789.123456789', '16777217', '9007199254740993', '1.7976931348623157e308', '1e30', '0']:
            with self.subTest(t):
                if abs(float(t)) < 1e38: self.hex(' dc.s %s\n' % t, struct.pack('>f', float(t)).hex())
                self.hex(' dc.d %s\n' % t, struct.pack('>d', float(t)).hex())
                n, e, m = self.exact(t, 64, 15)
                self.hex(' dc.x %s\n' % t, '%04x0000%016x' % (n << 15 | e, m))
    def test_expression(self): self.hex('pi fequ 3.0\n dc.s pi*2,(1+2)/4\n', struct.pack('>ff', 6, .75).hex())
    def test_denormal(self): self.hex(' dc.d 4.9e-324,1e-310\n', struct.pack('>dd', 4.9e-324, 1e-310).hex())
    def test_range(self): self.bad(' dc.s 1e60\n', 'out of range')

class Relaxation(Base):
    def test_chain(self):
        """every branch only just fits if the ones between it and its target are short"""
        n = 40; src = ''.join('l%d: beq l%d\n' % (i, i + 40) for i in range(n)) + ''.join('l%d: nop\n' % (i + n) for i in range(41))
        b = self.asm(src); self.assertEqual(len(b), 2 * n + 82)
    def test_mixed(self):
        """targets are checked by decoding what comes out"""
        import random; rnd = random.Random(1)
        for trial in range(30):
            n = 60; tg = [rnd.randrange(n) for _ in range(n)]; pad = [rnd.choice([0, 0, 2, 10, 60]) for _ in range(n)]
            b = self.asm(''.join('l%d: bne l%d\n dcb.b %d,$55\n dc.l l%d\n' % (i, tg[i], pad[i], i) for i in range(n)))
            pos = 0; at = []; dst = []
            for i in range(n):
                at.append(pos); self.assertEqual(b[pos], 0x66); d = b[pos + 1]
                if d: dst.append(pos + 2 + (d - 256 if d > 127 else d)); pos += 2
                else:
                    w = struct.unpack('>h', b[pos + 2:pos + 4])[0]; dst.append(pos + 2 + w); self.assertFalse(-128 <= w <= 127 and w and abs(w) < 120, 'a short branch was missed'); pos += 4
                pos += pad[i]; self.assertEqual(struct.unpack('>I', b[pos:pos + 4])[0], at[i]); pos += 4
            self.assertEqual(dst, [at[t] for t in tg])
    def test_opt_directive(self): self.hex(' opt o-\n move.l #1,d0\n opt o+\n move.l #1,d0\n', '203c000000017001')
    def test_devpac(self): self.hex(' add.l #4,d0\n', 'd0bc00000004', '-devpac')

class Errors(Base):
    def test_each(self):
        for s, t in [('move.b d0,a0', 'address register'), ('addq #9,d0', 'out of range'), ('moveq #300,d0', 'out of range'), ('move.w d0,#1', 'immediate'), ('lea d0,a0', 'not allowed'), ('bra.s *+300', 'does not fit'),
                     ('move.w 40000(a0),d0', 'does not fit'), ('move.b 200(a0,d0.w),d1', 'does not fit'), ('extb.l d0', 'needs another processor'), ('move.w d0', 'missing operand'), ('move.w d0,d1x', 'undefined'),
                     ('trap #16', 'out of range'), ('movem.l d0,d1', 'not allowed'), ('asl.l (a0)', 'word size'), ('move.w (a0,d0.w*4),d1', 'needs another'), ('fmove.x fp0,fp1', 'needs another'), ('clr.x d0', 'illegal size'), ('rts.w', 'no size'), ('btst.b #1,d0', 'are long')]:
            with self.subTest(s): self.bad(' %s\n' % s, t, '-no-opt')
    def test_line_numbers(self): self.bad(' nop\n bad\n', 'line 2 of "t.s"')
    def test_macro_trace(self): self.bad('m macro\n nop\n bad\n endm\n m\n', 'macro m, line 2')
    def test_missing_include(self): self.bad(' include "none.i"\n', "can't open <none.i>")
    def test_maxerrors(self): r, _ = run(' bad\n' * 20, '-maxerrors=3'); self.assertEqual(r.stderr.count('error in line'), 3); self.assertIn('20 errors', r.stderr)
    def test_warning_fails(self): r, _ = run(' moveq #200,d0\n', '-wfail'); self.assertNotEqual(r.returncode, 0)

class Outputs(Base):
    def test_tos(self):
        b = self.asm(' section text\ns: lea d,a0\n move.l #b,d0\n section data\nd: dc.l s,d\n section bss\nb: ds.b 6\n', '-Ftos', '-no-opt', '-nosym')
        self.assertEqual(struct.unpack('>HIIIIIIH', b[:28]), (0x601a, 12, 8, 6, 0, 0, 0, 0))
        self.assertEqual(b[28:48].hex(), '41f90000000c' + '203c00000014' + '000000000000000c')
        self.assertEqual(b[48:].hex(), '00000002' + '06' + '04' + '04' + '00')
    def test_tos_reloc_at_0(self):
        self.bad('s: dc.l s\n', 'very start', '-Ftos')
    def test_tos_gap(self): b = self.asm('s: nop\n dc.l s\n ds.b 1000\n dc.l s\n', '-Ftos', '-nosym'); self.assertEqual(b[28 + 1010:].hex(), '00000002' + '010101' + 'f2' + '00')
    def test_tos_symbols(self):
        b = self.asm('start: nop\nvery_long_name: nop\n xdef start\n section data\nd: dc.w 1\n', '-Ftos'); n = struct.unpack('>I', b[14:18])[0]; self.assertEqual(n, 42)
        self.assertEqual(b[34:48], b'start\0\0\0' + struct.pack('>HI', 0xa200, 0)); self.assertEqual(b[48:62], b'very_lon' + struct.pack('>HI', 0x8200, 2)); self.assertEqual(b[62:76], b'd' + bytes(7) + struct.pack('>HI', 0x8400, 4))
        b = self.asm('very_long_name: nop\n', '-Ftos', '-monst'); self.assertEqual(b[30:58], b'very_lon' + struct.pack('>HI', 0x8248, 0) + b'g_name' + bytes(8))
    def test_tos_pcrel_across(self): b = self.asm(' section text\n lea d(pc),a0\n section data\nd: dc.w 1\n', '-Ftos'); self.assertEqual(b[28:32].hex(), '41fa0002')
    def test_tos_flags(self): self.assertEqual(self.asm(' nop\n', '-Ftos', '-tos-flags=7')[22:26], b'\0\0\0\7')
    def test_bin_gap(self): self.hex(' org $100\n dc.b 1\n org $104\n dc.b 2\n', '0100000002'); self.bad(' org $100\n ds.l 2\n org $104\n dc.b 2\n', 'overlap')
    def test_bin_bss(self): self.hex(' section a,code\n dc.l b\n section c,bss\nb: ds.l 4\n', '00000004')
    def test_srec(self): self.assertEqual(self.asm(' org $1000\n dc.b 1,2,3\n', '-Fsrec', '-s19').split()[1:], [b'S1061000010203E3', b'S9031000EC'])
    def test_hunkexe(self):
        b = self.asm(' section a,code\ns: move.l #d,d0\n rts\n section b,data_c\nd: dc.l s\n section c,bss\n ds.l 3\n', '-Fhunkexe', '-no-opt', '-nosym'); L = struct.unpack('>%dI' % (len(b) // 4), b)
        self.assertEqual(L, (0x3f3, 0, 3, 0, 2, 2, 0x40000001, 3, 0x3e9, 2, 0x203c0000, 0x00004e75, 0x3ec, 1, 1, 2, 0, 0x3f2, 0x3ea, 1, 0, 0x3ec, 1, 0, 0, 0, 0x3f2, 0x3eb, 3, 0x3f2))
    def test_hunk_object(self):
        b = self.asm(' xref ext\n xdef s\ns: jsr ext\n bsr.w ext\n', '-Fhunk', '-no-opt', '-nosym'); L = struct.unpack('>%dI' % (len(b) // 4), b)
        i = L.index(0x3ef); self.assertEqual(L[i + 1:i + 13], (129 << 24 | 1, 0x65787400, 1, 2, 131 << 24 | 1, 0x65787400, 1, 8, 0x01000001, 0x73000000, 0, 0))
    def test_elf(self):
        b = self.asm(' xdef go\ngo: jsr ext\n bsr.w ext\n lea d,a0\n section data\nd: dc.l go\n', '-Felf', '-no-opt'); self.assertEqual(b[:7], b'\x7fELF\1\2\1'); self.assertEqual(struct.unpack('>HH', b[16:20]), (1, 4))
        sh, = struct.unpack('>I', b[32:36]); ne, n, ns = struct.unpack('>HHH', b[46:52]); S = [struct.unpack('>10I', b[sh + i * 40:sh + i * 40 + 40]) for i in range(n)]
        st = S[ns]; name = lambda t, o: b[t[4] + o:b.index(b'\0', t[4] + o)].decode(); byname = {name(st, s[0]): s for s in S}
        self.assertEqual(sorted(byname), ['', '.data', '.rela.data', '.rela.text', '.strtab', '.symtab', '.text'])
        y = byname['.symtab']; syms = [struct.unpack('>IIIBBH', b[y[4] + i:y[4] + i + 16]) for i in range(0, y[5], 16)]; nm = [name(st, s[0]) for s in syms]
        r = byname['.rela.text']; rel = [struct.unpack('>IIi', b[r[4] + i:r[4] + i + 12]) for i in range(0, r[5], 12)]
        self.assertEqual([(o, nm[i >> 8], i & 255, a) for o, i, a in rel], [(2, 'ext', 1, 0), (8, 'ext', 5, 0), (12, '', 1, 0)]); self.assertEqual(syms[nm.index('go')][3], 0x10); self.assertEqual(syms[y[7] - 1][3] >> 4, 0); self.assertEqual(syms[y[7]][3] >> 4, 1)
    def test_undefined_in_program(self): self.bad(' xref ext\n jsr ext\n', 'undefined external', '-Ftos')
    def test_listing(self): self.asm('a: nop\n', '-L', 'l.txt'); t = read(os.path.join(TMP, 'l.txt'), 'r'); self.assertIn('4E71', t); self.assertIn('a: nop', t)
    def test_depend(self): r, _ = run(' include "i.i"\n', '-depend=make', files={'i.i': ' nop\n'}); self.assertEqual(r.stdout, 'out: t.s i.i\n')

if __name__ == '__main__':
    unittest.main(verbosity=1)
