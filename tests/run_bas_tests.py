#!/usr/bin/env python3
"""The tests of spcc's BASIC: programs are compiled, assembled and run on the 68000 emulator in tests/emu.
python3 tests/run_bas_tests.py spcc spasm emu68     SPCC_TARGET chooses the machine, as in run_cc_tests.py"""
import os, random, subprocess, sys, tempfile, unittest

HERE = os.path.dirname(os.path.abspath(__file__)); LIB = os.path.join(HERE, '..', 'lib')
SPCC, SPASM, EMU = [os.path.abspath(x) for x in sys.argv[1:4]]; del sys.argv[1:4]
TARGET = os.environ.get('SPCC_TARGET', '68000'); FLAGS = {'68000': [], '68030': ['-m68030'], '68030fpu': ['-m68030', '-m68882'], '68040': ['-m68040']}[TARGET]; os.environ['EMU_CPU'] = TARGET
TMP = tempfile.mkdtemp(prefix='spbas')
def sh(*a, **k): return subprocess.run(a, cwd=TMP, capture_output=True, text=True, errors='replace', **k)

class Base(unittest.TestCase):
    def compile(self, src):
        with open(os.path.join(TMP, 'T.BAS'), 'w', encoding='latin1') as f: f.write(src)
        return sh(SPCC, '-quiet', '-L' + LIB, *FLAGS, '-o', 't.s', 'T.BAS')
    def run_bas(self, src, want, rc=0, stdin=''):
        r = self.compile(src); self.assertEqual((r.returncode, r.stderr), (0, ''), src)
        a = sh(SPASM, '-quiet', '-nosym', '-Ftos', '-o', 't.prg', 't.s'); self.assertEqual(a.returncode, 0, a.stderr + '\n' + src)
        e = sh(EMU, 't.prg', input=stdin); self.assertEqual(e.stdout.replace('\r', ''), want, e.stderr + '\n' + src); self.assertEqual(e.returncode, rc, e.stderr)
    def bad(self, src, line, text):
        r = self.compile(src); self.assertNotEqual(r.returncode, 0, 'no error for: ' + src); self.assertIn('in line %d of "T.BAS": ' % line, r.stderr); self.assertIn(text, r.stderr)
    def stops(self, src, line, text, before=''): self.run_bas(src, before + '\nError in line %d of T.BAS: %s\n' % (line, text), 1)

class Language(Base):
    def test_all(self):
        with open(os.path.join(HERE, 'bas_all.bas')) as f, open(os.path.join(HERE, 'bas_all.txt')) as g: self.run_bas(f.read(), g.read())
    def test_input(self): self.run_bas('INPUT "Your name";n$\nINPUT "Two numbers",a,b%\nPRINT n$;a;b%\nLINE INPUT l$\nPRINT l$;"|"\n', 'Your name? Two numbersBob1.57\n? a, b, c|\n', stdin='Bob\n1.5,7\na, b, c\n')
    def test_files(self): self.run_bas('''OPEN "O",#1,"T.TXT"
PRINT #1,"hello, there"
PRINT #1,1,2.5
CLOSE #1
OPEN "A",#1,"T.TXT"
PRINT #1,"end";
CLOSE #1
OPEN "I",#1,"T.TXT"
PRINT LOF(#1)
WHILE NOT EOF(#1)
  LINE INPUT #1,a$
  PRINT a$;"|"
WEND
CLOSE
OPEN "I",#2,"T.TXT"
INPUT #2,a$,b$
INPUT #2,x,y
PRINT b$;a$;x+y
CLOSE #2
PRINT EXIST("T.TXT")
KILL "T.TXT"
PRINT EXIST("T.TXT")
''', '24\nhello, there|\n1,2.5|\nend|\ntherehello3.5\n-1\n0\n')
    def test_whole_files_and_settings(self): self.run_bas('a$="one"+CHR$(0)+"two"\nWRITEFILE "W.TXT",a$\nb$=READFILE$("W.TXT")\nPRINT LEN(b$);a$=b$\nWRITEFILE "W.TXT",""\nPRINT LEN(READFILE$("W.TXT"));SETTING$("x","none");SETTING$("x");"|"\nSETTING "x","some"\nPRINT SETTING$("x","none")\nKILL "W.TXT"\nKILL "T.INF"\n', '7-1\n0none|\nsome\n'); self.stops('PRINT 1\na$=READFILE$("NO.TXT")\n', 2, "can't read the file NO.TXT", '1\n')
    def test_export(self):
        with open(os.path.join(TMP, 'E.C'), 'w') as f: f.write('#include <stdio.h>\nint Triple(int n); const char *hi(const char *s, double x); int main(void) { printf("%d ", Triple(5)); printf("%s|%s\\n", hi("C", 1.5), hi(0, 2)); return 0; }\n')
        self.compile('EXPORT FUNCTION Triple%(n%)\nRETURN n%*3\nENDFUNC\nEXPORT FUNCTION hi$(s$,x#)\nRETURN "Hi "+s$+STR$(x#)\nENDFUNC\n'); r = sh(SPCC, '-quiet', '-L' + LIB, *FLAGS, '-o', 't.s', 'E.C', 'T.BAS'); self.assertEqual(r.stderr, ''); a = sh(SPASM, '-quiet', '-nosym', '-Ftos', '-o', 't.prg', 't.s'); self.assertEqual(a.returncode, 0, a.stderr); self.assertEqual(sh(EMU, 't.prg').stdout.replace('\r', ''), '15 Hi C1.5|Hi 2\n')
        self.bad('EXPORT FUNCTION f(n%)\nRETURN 1\nENDFUNC\n', 1, 'needs its type'); self.bad('EXPORT PROCEDURE f(n)\nRETURN\n', 1, 'need their types')
    def test_insert_and_delete(self):
        self.run_bas("""DIM a%(4),b$(3),c#(2),d|(5),e!(2)
FOR i%=0 TO 4
a%(i%)=i%
NEXT i%
INSERT a%(1)=99
PRINT a%(0);a%(1);a%(2);a%(3);a%(4)
DELETE a%(0)
PRINT a%(0);a%(1);a%(2);a%(3);a%(4)
b$(0)="nought"
b$(1)="one"
INSERT b$(0)=b$(1)+b$(0)
PRINT b$(0);",";b$(1);",";b$(2);",";b$(3)
INSERT b$(1+1)=b$(2)
DELETE b$(0)
PRINT b$(0);",";b$(1);",";b$(2);",";b$(3);"|"
FOR i%=1 TO 500
INSERT b$(0)="number"+STR$(i%)
DELETE b$(i% MOD 4)
NEXT i%
PRINT b$(1);LEN(b$(3))
INSERT c#(0)=1.5
INSERT c#(1)=2
PRINT c#(0)+c#(1)
d|(4)=5
INSERT d|(0)=257
PRINT d|(0);d|(5)
INSERT e!(1)=5
PRINT e!(1)
change(a%())
PRINT a%(0)
insert=4
PRINT insert
PROCEDURE change(VAR z%())
INSERT z%(0)=-5
RETURN
""", '099123\n991230\nonenought,nought,one,\nnought,one,one,|\n?\n3.5\n15\n-1\n-5\n4\n'.replace('?', self.after_500()))
        self.stops('DIM a%(3)\nINSERT a%(4)=1\n', 2, 'the index 4 is outside the array (0 to 3)'); self.stops('DIM a%(3,3)\nDELETE a%(1)\n', 2, 'this array has more than one index')
        self.bad('DIM a%(3)\nINSERT a%(1)\n', 2, 'after the element'); self.bad('DELETE a\n', 1, 'needs an element'); self.bad('DIM a%(3,3)\nDELETE a%(1,1)\n', 2, 'one index')
    def after_500(self):
        b = ['nought', 'one', 'one', '']
        for i in range(1, 501): b = (['number%d' % i] + b)[:4]; del b[i % 4]; b.append('')
        return b[1] + str(len(b[3]))
    def test_index_is_checked(self):            # without a call if all is well
        self.stops('DIM a%(3,3)\nPRINT a%(1)\n', 2, 'this array has more than one index'); self.stops('DIM a%(3)\ni%=-1\nPRINT a%(i%)\n', 3, 'the index -1 is outside the array (0 to 3)'); self.stops('DIM a%(3)\nERASE a%()\na%(0)=1\n', 3, 'the array has no size yet: DIM must come first')
        a = [9 - i for i in range(10)]; a[a[1] + 1] = a[a[3] - 1] + a[1] + a[2]; b = [i * 7 % 10 for i in range(10)]
        def f(n): return 0 if n == 0 else (b[f(n - 1)] + n) % 10
        self.run_bas('DIM a%(9),b%(9)\nFOR i%=0 TO 9\na%(i%)=9-i%\nb%(i%)=i%*7 MOD 10\nNEXT i%\nPRINT a%(a%(a%(2)))\na%(a%(1)+1)=a%(a%(3)-1)+a%(@next%)+a%(@next%)\nPRINT a%(9);k%\nPRINT @down%(9)\nFUNCTION next%\nINC k%\nRETURN k%\nENDFUNC\nFUNCTION down%(n%)\nIF n%=0\nRETURN 0\nENDIF\nRETURN (b%(@down%(n%-1))+n%) MOD 10\nENDFUNC\n', '7\n%d2\n%d\n' % (a[9], f(9)))
    def test_text_compared(self):               # MID$ and CHR$ in conditions are done without new texts: against Python
        rnd = random.Random(5); src, want = [], []
        for _ in range(150):
            a = ''.join(rnd.choice('ab c') for _ in range(rnd.randrange(6))); b = ''.join(rnd.choice('ab c') for _ in range(rnd.randrange(4))); i = rnd.randrange(-1, 8); n = rnd.randrange(0, 5); f = rnd.randrange(0, 8)
            part = a[max(i - 1, 0):][:n]; rest = a[max(i - 1, 0):]
            src.append('a$="%s"\nb$="%s"\ni%%=%d\nn%%=%d\nPRINT MID$(a$,i%%,n%%)=b$;MID$(a$,i%%)<>b$;a$=b$;a$<>b$;INSTR(a$,b$);INSTR(a$,b$,%d);UPPER$(a$);LOWER$(UPPER$(b$));LEN(MID$(a$,i%%))' % (a, b, i, n, f))
            at = lambda k: 0 if not b else a.find(b, max(k, 1) - 1) + 1
            want.append(''.join(str(x) for x in (-(part == b), -(rest != b), -(a == b), -(a != b), at(1), at(f), a.upper(), b, len(rest))))
        self.run_bas('\n'.join(src) + '\n', '\n'.join(want) + '\n')
        self.run_bas('a$="x"+CHR$(9)+CHR$(0)+CHR$(200)+"@[`{Zz"\nPRINT MID$(a$,2,1)=CHR$(9);INSTR(a$,CHR$(0));ASC(MID$(a$,4));UPPER$(MID$(a$,5));LOWER$(MID$(a$,5))\nb$=STRING$(70000,"-")+"+"\nPRINT INSTR(b$,"+");" ";INSTR(b$,"+",70001);" ";INSTR(b$,"+",70002);" ";INSTR(b$,"-+");" ";INSTR(b$,"*")\nIF MID$(a$,1,1)="x" AND NOT a$="" AND (LEN(a$)=10 OR a$="y")\nPRINT "yes"\nENDIF\nPRINT (1<2)+(2<1)+(1<2 AND 3<4);NOT 1<2;NOT 5\nIF 1<2 AND 2\nPRINT "and"\nENDIF\n', '-13200@[`{ZZ@[`{zz\n70001 70001 0 70000 0\nyes\n-20-6\nand\n')
    def test_tab_in_a_file(self): self.run_bas('OPEN "O",#1,"T.TXT"\nPRINT #1,"abc";TAB(6);"d"\nPRINT #1,"x"+CHR$(10)+"yz";TAB(5);"e"\nPRINT #1,STRING$(3000,"q")\nCLOSE #1\na$=READFILE$("T.TXT")\nPRINT INSTR(a$,"d");INSTR(a$,"e")-INSTR(a$,"y");LEN(a$)\nKILL "T.TXT"\n', '643019\n')
    def test_memory_comes_back(self): self.run_bas('''FOR i%=1 TO 3000
  a$=a$+"x"
  IF LEN(a$+"y")>50
    a$=""
  ENDIF
  b$=@f$(b$)
NEXT i%
PRINT LEN(a$);" ";LEN(b$)
FOR i%=1 TO 100
  IF i%=20
    a%=FRE()
  ENDIF
  g
NEXT
PRINT FRE()-a%
END
FUNCTION f$(z$)
  LOCAL q$
  q$=z$+"k"
  WHILE LEN(q$)>9
    q$=LEFT$(q$,LEN(q$)-1)
  WEND
  RETURN q$
ENDFUNC
PROCEDURE g
  LOCAL m$()
  DIM m$(500)
  m$(5)=STRING$(100,"ab")
  IF m$(5)>""
    RETURN
  ENDIF
RETURN
''', '0 9\n0\n')
    def test_recursion_and_local_text(self): self.run_bas('p(3,"a")\nEND\nPROCEDURE p(n%,s$)\n  PRINT n%;s$;" ";\n  IF n%>0\n    p(n%-1,s$+s$)\n    PRINT s$;" ";\n    RETURN\n  ENDIF\n  PRINT "bottom ";\nRETURN\n', '3a 2aa 1aaaa 0aaaaaaaa bottom aaaa aa a ')
    def test_types(self): self.run_bas('DEFINT "a-c"\na=7.9\nx=7.9\nb&=70000\nc|=300\nf!=7\nb$="q"\nb=2\nPRINT a;" ";x;" ";b&;" ";c|;" ";f!;b$;b\n', '7 7.9 4464 44 -1q2\n')
    def test_check_off(self): self.run_bas('OPTION CHECK OFF\nDIM a%(3),b(2,2)\nFOR i%=0 TO 3\na%(i%)=i%*3\nNEXT i%\nb(1,2)=a%(3)/a%(1)\nPRINT a%(3);b(1,2)\n', '93\n')
    def test_only_data(self): self.run_bas('DATA 1\n', '')
    def test_debugger_lines(self): self.compile('PRINT 1\n\nPRINT 2\n'); r = sh(SPCC, '-quiet', '-g', '-L' + LIB, '-o', 't.s', 'T.BAS'); self.assertEqual(r.returncode, 0); s = open(os.path.join(TMP, 't.s')).read(); self.assertIn('dbgline\t"T.BAS",1\n', s); self.assertIn('dbgline\t"T.BAS",3\n', s); self.assertNotIn('dbgline\t"T.BAS",4\n', s)

class Running(Base):
    def test_index(self): self.stops('DIM a%(5)\nPRINT 1\ni%=6\na%(i%)=1\n', 4, 'the index 6 is outside the array (0 to 5)', '1\n')
    def test_line_after_call(self): self.stops('DIM a%(3)\na%(4)=@h\nFUNCTION h\n  RETURN SQR(9)\nENDFUNC\n', 2, 'the index 4 is outside the array (0 to 3)')
    def test_zero(self):
        for s in ('b%=0\nPRINT 5 DIV b%\n', 'x=0\nIF 1/x>2\nENDIF\n', 'x=0\nx=5 MOD x\n', 'x=1\nDIV x,y%*0\n'): self.stops(s.replace('y%*0', '0*x'), 2, 'division by zero')
    def test_others(self):
        for s, t in (('PRINT SQR(-1)', 'SQR of a number below zero'), ('OPEN "I",#1,"NOFILE.TXT"', 'there is no file NOFILE.TXT'), ('READ a%', 'READ: there is no DATA left'), ('CLOSE #3', 'this file is not open'), ('ERROR "my own"', 'my own')): self.stops(s + '\n', 1, t)

class Mistakes(Base):
    def test_messages(self):
        for src, line, text in (
            ('a%="x"', 1, 'like a$'), ('a$=5', 1, 'STR$'), ('PRINT "abc', 1, 'closing "'), ('PRINT 1+"a"', 1, "can't join"), ('IF a%=1 PRINT 5', 1, 'next line'), ('IF a%=1\nPRINT 5', 2, 'the IF in line 1 has no ENDIF'), ('FOR i%=1 TO 5\nENDIF', 2, 'the FOR in line 1 needs its NEXT first'), ('FOR i%=1 TO 5\nNEXT j%', 2, 'this NEXT is for i%'),
            ('PRNT 5', 1, 'PRNT is not known'), ('PRINT foo(3)', 1, 'foo() is not known'), ('a%(3)=1', 1, 'DIM a%(size)'), ('PRINT @f(1)\nFUNCTION f(a,b)\nRETURN 1\nENDFUNC', 1, 'f needs 2 values'), ('PROCEDURE p\nPRINT 1', 2, 'has no end (RETURN)'), ('GOTO x', 1, 'no label x'), ('PRINT 5/0', 1, 'divides by zero'), ('OPTION EXPLICIT\nx=5', 2, 'not declared'),
            ('PRINT 1\nPROCEDURE a\nRETURN\nPRINT 2', 4, 'outside every PROCEDURE'), ('x=1 : y=2', 1, 'one statement'), ('a%=3000000000', 1, 'too big'), ('p(5)\nPROCEDURE p(VAR a%)\nRETURN', 1, 'wants a variable like a%'), ('SELECT 5\nCASE "a"\nENDSELECT', 2, 'about a number'), ('pi=4', 1, 'belongs to the language'), ('FUNCTION f\nENDFUNC', 2, 'no RETURN'), ('EXIT IF 1', 1, 'leaves a loop')): self.bad(src + '\n', line, text)
    def test_never_set(self): r = self.compile('total%=5\nPRINT totl%\n'); self.assertEqual(r.returncode, 0); self.assertIn('warning in line 2 of "T.BAS": totl% never gets a value', r.stderr)

wrap = lambda v: (v + 2 ** 31) % 2 ** 32 - 2 ** 31
class Random(Base):
    """expressions with as few brackets as the rules allow, against Python"""
    INT = {'a%': 12345, 'b%': -678, 'c&': 321, 'd|': 200, 'e!': -1, 'f%': 3}; REAL = {'x': 2.5, 'y#': -0.375, 'z': 1000.125}
    def num(self, r, n, lvl=0, real=False):
        """text, value; lvl: 0 anything ... 7 a value on its own"""
        if n <= 0:
            if real and r.random() < .6: k = r.choice(list(self.REAL)); return k, self.REAL[k]
            if r.random() < .5: k = r.choice(list(self.INT)); return k, self.INT[k]
            v = r.choice([0, 1, 2, 7, 100, 4095]); return r.choice([str(v), '&H%X' % v]), v
        ops = ['+', '-', '*', '<', '<=', '=', '<>', '>', '>=', 'neg', 'abs', 'max', 'sgn'] + ([] if real else ['AND', 'OR', 'XOR', 'NOT', 'DIV', 'MOD', 'EQV', 'IMP'])
        o = r.choice(ops); L = {'OR': 0, 'XOR': 0, 'EQV': 0, 'IMP': 0, 'AND': 1, 'NOT': 2, '+': 4, '-': 4, 'DIV': 5, 'MOD': 5, '*': 6, 'neg': 7}.get(o, 3 if o[0] in '<=>' else 9)
        w = (lambda v: v) if real else wrap
        if o == 'abs': t, v = self.num(r, n - 1, 0, real); t, v = 'ABS(%s)' % t, w(abs(v))
        elif o == 'sgn': t, v = self.num(r, n - 1, 0, real); t, v = 'SGN(%s)' % t, (v > 0) - (v < 0)
        elif o == 'max': (t, v), (u, k) = self.num(r, n - 1, 0, real), self.num(r, n - 2, 0, real); t, v = 'MAX(%s,%s)' % (t, u), max(v, k)
        elif o == 'neg': t, v = self.num(r, n - 1, 8, real); t, v = '-' + t, w(-v)
        elif o == 'NOT': t, v = self.num(r, n - 1, 2, real); t, v = 'NOT ' + t, ~v
        else:
            (t, a), (u, b) = self.num(r, n - 1, L, real), self.num(r, n - 2, L + 1, real)
            if o in ('DIV', 'MOD') and not b: u, b = '7', 7
            q = (abs(a) // abs(b)) * (1 if (a < 0) == (b < 0) else -1) if o in ('DIV', 'MOD') else 0
            v = {'+': lambda: w(a + b), '-': lambda: w(a - b), '*': lambda: w(a * b), 'DIV': lambda: w(q), 'MOD': lambda: a - q * b, 'AND': lambda: a & b, 'OR': lambda: a | b, 'XOR': lambda: a ^ b, 'EQV': lambda: ~(a ^ b), 'IMP': lambda: ~a | b,
                 '<': lambda: -(a < b), '<=': lambda: -(a <= b), '=': lambda: -(a == b), '<>': lambda: -(a != b), '>': lambda: -(a > b), '>=': lambda: -(a >= b)}[o]()
            t = '%s%s%s' % (t, o if o[0] in '+-*<=>' else ' ' + o + ' ', u)
        return ('(%s)' % t if L < lvl else t), v
    def test_numbers(self):
        r = random.Random(1); head = ''.join('%s=%s\n' % (k, v) for k, v in {**self.INT, **self.REAL}.items()); src, want = head, ''
        for i in range(250):
            real = i % 4 == 3; t, v = self.num(r, r.randint(1, 4), 0, real)
            if real: src += 'IF ABS((%s)-(%r))>1E-6*(1+ABS(%r))\n  PRINT "%d: ";%s\nENDIF\n' % (t, float(v), float(v), i, t)
            else: src += 'PRINT %s\n' % t; want += '%d\n' % v
        self.run_bas(src, want)
    def text(self, r, n):
        if n <= 0: k = r.choice(['a$', 'b$', '"xyz"', '""', '"Hello"']); return k, {'a$': 'abcdef', 'b$': 'Q', '""': '', '"xyz"': 'xyz', '"Hello"': 'Hello'}[k]
        t, v = self.text(r, n - 1); k = r.randint(0, 7); o = r.randint(0, 4)
        return r.choice([lambda: ('LEFT$(%s,%d)' % (t, k), v[:k]), lambda: ('RIGHT$(%s,%d)' % (t, k), v[len(v)-k:] if k < len(v) else v), lambda: ('MID$(%s,%d,%d)' % (t, k + 1, o), v[k:k+o]), lambda: ('MID$(%s,%d)' % (t, k + 1), v[k:]), lambda: ('UPPER$(%s)' % t, v.upper()), lambda: ('MIRROR$(%s)' % t, v[::-1]), lambda: ('STRING$(%d,%s)' % (o, t), v * o if len(v) * o < 200 else None),
                         lambda: (lambda u: ('%s+%s' % (t, u[0]), v + u[1]))(self.text(r, n - 1)), lambda: ('STR$(LEN(%s))+%s' % (t, t), str(len(v)) + v), lambda: ('CHR$(ASC(%s+"A"))' % t, (v + 'A')[0]), lambda: ('@twice$(%s)' % t, v + v)])()
    def test_text(self):
        r = random.Random(2); src, want = 'a$="abcdef"\nb$="Q"\n', ''; n = 0
        while n < 150:
            try: t, v = self.text(r, r.randint(1, 5))
            except TypeError: continue
            if v is None: continue
            n += 1; src += 'c$=%s\nPRINT c$;"|";c$=%s;INSTR(c$,"b")\n' % (t, t); want += '%s|-1%d\n' % (v, v.find('b') + 1)
        self.run_bas(src + 'END\nFUNCTION twice$(z$)\n  z$=z$+z$\n  RETURN z$\nENDFUNC\n', want)

if __name__ == '__main__': unittest.main()
