#!/usr/bin/env python3
"""spcc's tests: programs are compiled, assembled by spasm and run on the 68000 emulator in tests/emu.
python3 tests/run_cc_tests.py spcc spasm emu68     (Python 3 standard library only)
SPCC_TARGET=68000, 68030, 68030fpu or 68040 chooses the machine (68000 if not set).
SPCC_TARGET=pc64: run_cc_tests.py spcc86 spasm86 build/x64run, on an x86-64 with Linux.
SPCC_TARGET=pc32, pc387 or pc16 tests the PC's tools: run_cc_tests.py spcc86 spasm86 tests/pcrun.py (see there).
The random tests need the machine's own C compiler (cc) and are skipped without it."""
import os, random, shutil, subprocess, sys, tempfile, unittest

HERE = os.path.dirname(os.path.abspath(__file__)); LIB = os.path.join(HERE, '..', 'lib')
SPCC, SPASM, EMU = [os.path.abspath(x) for x in sys.argv[1:4]]; del sys.argv[1:4]
TARGET = os.environ.get('SPCC_TARGET', '68000'); FLAGS = {'68000': [], '68030': ['-m68030'], '68030fpu': ['-m68030', '-m68882'], '68040': ['-m68040'], 'pc32': ['-m32'], 'pc387': ['-m32', '-m387'], 'pc16': ['-m16'], 'pc64': ['-m64']}[TARGET]; PC = TARGET.startswith('pc'); LIBS = ['-L' + LIB + 'pc', '-L' + LIB] if PC else ['-L' + LIB]; ASM = ['-Fdos16' if TARGET == 'pc16' else '-Fsprint' if TARGET == 'pc64' else '-Fdos32', *(['-m64'] if TARGET == 'pc64' else []), *['-I' + x[2:] for x in LIBS]] if PC else ['-nosym', '-Ftos']; PRG = 't.exe' if PC else 't.prg'; os.environ['EMU_CPU'] = TARGET
TMP = tempfile.mkdtemp(prefix='spcc'); HOSTCC = shutil.which('cc') or shutil.which('gcc')

def sh(*a, **k): return subprocess.run(a, cwd=TMP, capture_output=True, text=True, errors='replace', **k)
def write(n, t):
    with open(os.path.join(TMP, n), 'w', encoding='latin1') as f: f.write(t)

class Base(unittest.TestCase):
    def build(self, src, *opts, extra=None):
        files = {'t.c': src, **(extra or {})}
        for n, t in files.items(): write(n, t)
        r = sh(SPCC, '-quiet', *LIBS, *FLAGS, *opts, '-o', 't.s', *[n for n in files if n.endswith(('.c', '.s'))])
        self.assertEqual(r.returncode, 0, r.stderr + '\n' + src)
        a = sh(SPASM, '-quiet', *ASM, '-o', PRG, 't.s'); self.assertEqual(a.returncode, 0, a.stderr + '\n' + src)
        return r
    def run_c(self, src, want, *opts, rc=0, extra=None, args=(), stdin=''):
        self.build(src, *opts, extra=extra); e = sh(*([sys.executable] if EMU.endswith('.py') else []), EMU, PRG, *args, input=stdin)
        self.assertEqual(e.stdout.replace('\r', ''), want, e.stderr + '\n' + src); self.assertEqual(e.returncode, rc, e.stderr)
    def body(self, body, want, top=''): self.run_c('#include <stdio.h>\n#include <string.h>\n#include <stdlib.h>\n%s\nint main(void) { %s return 0; }\n' % (top, body), want)
    def ints(self, pairs, decl='', top=''):
        """each expression printed as an int, compared with its value"""
        self.body(decl + ' '.join('printf("%%d\\n", (int)(%s));' % e for e, _ in pairs), ''.join('%d\n' % v for _, v in pairs), top)
    def bad(self, src, text):
        write('t.c', src); r = sh(SPCC, '-quiet', *LIBS, '-o', 'no.s', 't.c')
        self.assertNotEqual(r.returncode, 0, 'no error for: ' + src); self.assertIn(text, r.stderr)

class Expressions(Base):
    def test_arithmetic(self): self.ints([('a+b*2', 7), ('(a+b)*2', 8), ('a-b', -2), ('100/7', 14), ('-100/7', -14), ('-100%7', -2), ('100%-7', 2), ('a<<b', 8), ('-16>>2', -4), ('~a', -2), ('-b', -3), ('5&6|8^1', 13), ('!a', 0), ('!!b', 1)], 'int a=1,b=3; ')
    def test_big(self): self.ints([('a*b', 123456 * 7890), ('a/b', 15), ('a%b', 5106), ('a*-b', -123456 * 7890), ('2000000000/a', 16200), ('0x7fffffff%a', 0x7fffffff % 123456), ('a*a', (123456 ** 2 + 2 ** 31) % 2 ** 32 - 2 ** 31)], 'int a=123456,b=7890; ')
    def test_unsigned(self): self.ints([('a>b', 1), ('a/16u==0x0fffffff', 1), ('a%10u', 5), ('a>>28', 15), ('(int)a>>28', -1), ('a>-2', 1), ('b-1>0', 1), ('a/3000000000u', 1), ('a%3000000000u', 1294967295)], 'unsigned a=0xffffffffu,b=0; ')
    def test_index_of_itself(self): self.body('unsigned short *next=w; unsigned char *b=c; unsigned k=5, n=0; int i=3; while (k>1) { k=next[k]; n=n*10+k; } i=b[i]; printf("%u %d",n,i);', '421 77', 'unsigned short w[6]={0,0,1,0,2,4}; unsigned char c[4]={1,2,3,77};')
    def test_small_types(self): self.ints([('c', -56), ('uc', 200), ('s', -25536), ('us', 40000), ('(char)300', 44), ('(short)70000', 4464), ('(unsigned char)-1', 255), ('uc+uc', 400), ('c==-56', 1), ('uc>199', 1), ('us>s', 1), ('(unsigned short)c', 65480), ('c<0', 1)], 'char c=200; unsigned char uc=200; short s=40000; unsigned short us=40000; ')
    def test_assign_ops(self): self.body('int a=10; char c=100; short s[3]={1,2,3}; a+=5; a-=3; a*=4; a/=5; a%=5; printf("%d ",a); a=1; a<<=5; a>>=1; a|=3; a&=18; a^=7; printf("%d ",a); c+=100; printf("%d ",c); s[1]*=7; s[a-21+1]+=5; printf("%d %d",s[1],s[2]);', '4 21 -56 19 3')
    def test_inc(self): self.body('int i=5; char b[4]="abc",*p=b; short s=32767; int x=i++; int y=++i; int z=i--; printf("%d %d %d %d ",x,y,z,i); x=*p++; printf("%c%c ",x,*p); ++*p; printf("%s ",b); s++; printf("%d",s);', '5 7 7 6 ab acc -32768')
    def test_logic(self): self.body('int n=0; if (0 && n++) ; if (1 || n++) ; printf("%d ",n); printf("%d%d%d%d ", 1&&2, 0||0, 3>2>1, (n=5,n+1)); printf("%d %d", n?10:20, !n?10:20);', '0 1006 10 20')
    def test_constant_choice_keeps_type(self): self.ints([('(1?a:u)/2>0', 1), ('(0?u:a)>>31', 1), ('(1?a:0)/2', -5)], 'int a=-10; unsigned u=1; ')
    def test_constant_too_wide(self): self.body('short s=5; unsigned char k=3; short *p=&s; s-=2147483647; printf("%d ",s); *p+=65537; k|=0x1f0; printf("%d %d",s,k);', '6 7 243')
    def test_pointers(self): self.body('int a[5]={10,20,30,40,50},*p=a+1,*q=&a[4]; int **pp=&p; printf("%d %d %d %d %d ",*p,p[2],(int)(q-p),*(a+3),**pp); p+=2; --q; printf("%d %d %d",p==q,p<=q,2[a]);', '20 40 3 40 20 1 1 30')
    def test_2d(self): self.body('int a[3][4],i,j,t=0; for(i=0;i<3;i++) for(j=0;j<4;j++) a[i][j]=i*10+j; for(i=0;i<3;i++) t+=a[i][3]; printf("%d %d %d",t,a[2][1],(int)sizeof a);', '39 21 48')
    def test_sizeof(self): self.ints([('sizeof(int)', 4), ('sizeof(short)', 2), ('sizeof(char*)', 4), ('sizeof(struct s)', 8), ('sizeof "abcd"', 5), ('sizeof x', 12)], 'int x[3]; ', 'struct s { char a; short b; char c; short d; };')
    def test_value_from_another_file(self):     # whichever comes first, the one with the value counts
        for x, y in ('int v=5; int *p=&v;', 'int v; int *p;'), ('int v; int *p;', 'int v=5; int *p=&v;'): self.run_c('#include <stdio.h>\n%s int f(void); int main(void) { printf("%%d %%d %%d",v,*p,f()); return 0; }' % x, '5 5 5', extra={'u.c': '%s int f(void) { return v; }' % y})
    def test_function_pointers(self): self.body('int (*f)(int,int)=add; int (*t[2])(int,int)={add,mul}; printf("%d %d %d %d",f(2,3),(*f)(4,5),t[1](6,7),apply(mul,8,9));', '5 9 42 72', 'int add(int a,int b){return a+b;} int mul(int a,int b){return a*b;} int apply(int (*f)(int,int),int a,int b){return f(a,b);}')
    def test_wide_constant_condition(self): self.body('int n = 0; if (0x100000000LL) n++; if (0LL) n += 10; while (0xffffffff00000000ull) { n += 2; break; } printf("%d", n);', '3')
    def test_nothing_done_is_unsigned(self): self.ints([('a/1u>0', 1), ('a+0u>0', 1), ('(long long)(a*1u)>0', 1), ('(a-0u)/2>0', 1)], 'int a=-3; ')
    def test_comma_and_chars(self): self.ints([("'A'", 65), (r"'\n'", 10), (r"'\x41'", 65), (r"'\0'", 0), (r"'\377'", -1), ("'\\''", 39)])

class Skipped(Base):
    def test_comments_and_words(self): self.run_c('''#include <stdio.h> /* goes
on, it's long */
#ifdef NOPE
#define A 1 /* one
   somebody's */
It isn't there "at all
#pragma x "/*"
#else
#define A 2
#endif
int main(void) { printf("%d %d", A, __LINE__); return 0; }
''', '2 11')

class Easy(Base):
    def test_text(self): self.body('''Text t=NULL,u=NULL; int i; printf("[%s]%d",text_c(t),text_length(t)); text_set(&t,"Atari"); text_add(&t," ST"); text_insert(&t,0,"My "); printf("[%s]%d",t,text_length(t)); text_add(&t,t); text_delete(&t,3,6); printf("[%s]",t); text_insert(&t,2,t+2); printf("[%s]",t);
        printf("%d",text_replace(&t,"ST","Falcon")); printf("[%s]%d",t,text_replace(&t,"zz","y")); text_part(&t,t,3,5); printf("[%s]",t); text_format(&t,"%d-%s-%d",5,"x",7); text_add_format(&t,"/%s",t); printf("[%s]",t); text_set(&t," \\t a b \\r\\n"); text_trim(&t); printf("[%s]",t); text_upper(&t); printf("[%s]",t);
        for(i=0;text_piece(&u,"one,,three",i,',');i++) printf("<%s>",u); printf("%d%d%d%d%d ",text_find("banana","an",2),text_find("banana","x",0),text_same("AbC","aBc"),text_starts("Hello","he"),text_ends("FILE.TXT",".txt")); text_free(&t); for(i=0;i<3000;i++) text_add(&t,"ab"); text_replace(&t,"a",""); printf("%d %d",text_length(t),(int)strspn(t,"b")); text_replace(&t,"b","xyz"); printf(" %d",text_length(t)); ''', '[]0[My Atari ST]11[My STMy Atari ST][MySTMy Atari ST STMy Atari ST]'.replace('[MySTMy Atari ST STMy Atari ST]', '[My STMy Atari ST STMy Atari ST]') + '4[My FalconMy Atari Falcon FalconMy Atari Falcon]0[Falco][5-x-7/5-x-7][a b][A B]<one><><three>3-1111 3000 3000 9000', '#include <text.h>')
    def test_files_and_settings(self): self.body('long n; char *p; int i; printf("%d",file_write("A.TXT","one\\0two",7)); printf("%d",file_write("A.TXT","1\\0002",3)); p=file_read("A.TXT",&n); printf(" %ld %d%d%d ",n,p[0],p[1],p[2]); printf("%d%d%d ",file_exists("A.TXT"),file_exists("SAVING.$$$"),file_read("NO.TXT",&n)==0); printf("%s ",setting_text("who","nobody")); set_setting_text("who","me"); set_setting_number("n",-5); set_setting_text("who","someone else"); set_setting_text("empty",""); printf("%s %ld %ld [%s] ",setting_text("who",""),setting_number("n",0),setting_number("m",9),setting_text("empty","x")); p=file_read("T.INF",&n); for(i=0;p&&i<n;i++) if(p[i]!=13) putchar(p[i]==10?\'|\':p[i]); remove("T.INF");', '11 3 49050 101 nobody someone else -5 9 [] who=someone else|n=-5|empty=|', '#include <easy.h>')

class LongLong(Base):
    def lls(self, pairs, decl): self.body(decl + ' '.join('printf("%%lld\\n", (long long)(%s));' % e for e, _ in pairs), ''.join('%d\n' % v for _, v in pairs))
    def test_arithmetic(self):
        a, b = 1234567890123456789, -987654321; m = lambda v: (v + 2 ** 63) % 2 ** 64 - 2 ** 63
        self.lls([('a+b', a + b), ('a-b', a - b), ('a*b', m(a * b)), ('a/b', -(a // -b)), ('a%b', a % -b), ('b/a', 0), ('-a', -a), ('~a', ~a), ('a<<5', m(a << 5)), ('a>>40', a >> 40), ('a>>3', a >> 3), ('b>>33', b >> 33), ('a<<33', m(a << 33)), ('a&b', a & b), ('a|b', a | b), ('a^b', a ^ b), ('a/1000000007LL', a // 1000000007)], 'long long a=1234567890123456789LL,b=-987654321; ')
    def test_unsigned(self):
        a = 0xfedcba9876543210; self.lls([('a>>60', 15), ('a/10u%1000', a // 10 % 1000), ('a%0x100000001ULL', a % 0x100000001), ('a>1', 1), ('(long long)a>1', 0), ('(unsigned)a', 0x76543210), ('(short)a', 0x3210), ('u', 4000000000), ('u+1ULL*u', 8000000000), ('i', -5), ('(unsigned long long)i>>62', 3)], 'unsigned long long a=0xfedcba9876543210ULL; unsigned u=4000000000u; int i=-5; ')
    def test_compare(self): self.ints([('a<b', 1), ('a>=b', 0), ('a==b', 0), ('a!=b', 1), ('b>0x7fffffffLL', 1), ('a?1:2', 1), ('!z', 1), ('z||a', 1), ('h&&1', 1), ('b<=b', 1), ('a<0', 1), ('4294967296LL>1', 1)], 'long long a=-1,b=5000000000LL,z=0,h=0x100000000LL; ')
    def test_assign(self): self.run_c('#include <stdio.h>\nlong long g=5; long long f(long long a,int b){ return a+b; } int main(void){ long long a=5000000000LL,p[2]={1,2}; int s=3; a++; g+=a--; g-=5000000001LL-2; a+=1; s+=6LL; p[1]*=3; ++p[0]; printf("%lld %lld %d %lld %lld %lld",a,g,s,p[0],p[1],f(a,2)); return 0; }', '5000000001 7 9 2 6 5000000003')
    def test_printf(self): self.body('printf("%lld %llu %llx %5lld|%d",-5LL,18446744073709551615ULL,0x123456789abcdefULL,7LL,3);', '-5 18446744073709551615 123456789abcdef     7|3')
    def test_bool(self): self.body('_Bool a=256,b=0; struct { _Bool x; } s; char *p="x"; s.x=p; b|=8; printf("%d %d %d %d ",a,b,s.x,(_Bool)0x100000000LL); a=!a; printf("%d",a);', '1 1 1 1 0')

class Fractions(Base):
    """float and double: by the FPU or by the library, the same bits"""
    def fl(self, pairs, decl='', top=''): self.body(decl + ' '.join('printf("%%.17g\\n", (double)(%s));' % e for e, _ in pairs), ''.join('%.17g\n' % v for _, v in pairs), '#include <math.h>\n' + top)
    def test_arithmetic(self): x, y = 2.7, -0.3; self.fl([('x+y', x+y), ('x-y', x-y), ('x*y', x*y), ('x/y', x/y), ('-x', -x), ('x+1', x+1), ('2/x', 2/x), ('(x-y)*(x+y)-(x/y-y/x)', (x-y)*(x+y)-(x/y-y/x)), ('1.0/3', 1/3), ('0.1+0.2', 0.1+0.2), ('x*0', 0.0), ('i*x', 7*x), ('x/i', x/7), ('.5e-3', .5e-3), ('1e23', 1e23)], 'double x=2.7,y=-0.3; int i=7; ')
    def test_float(self): self.fl([('f', 0.10000000149011612), ('f*2', 0.20000000298023224), ('g', 0.30000001192092896), ('h', 1.5), ('a[1]', 2.25), ('sizeof(float)*10+sizeof(double)', 48), ('half(f)', 0.05000000074505806)], 'float f=0.1,g=f*3,h=1; static float a[3]={1,2.25f}; h+=0.5; ', 'float half(float x){ return x/2; }')
    def test_compare(self): self.ints([('x<y', 0), ('x>y', 1), ('x<=y', 0), ('x>=y', 1), ('x==y', 0), ('x!=y', 1), ('x==2.5', 1), ('!x', 0), ('x&&y', 1), ('z||0', 0), ('z?1:2', 2), ('n<1', 0), ('n>1', 0), ('n<=n', 0), ('n>=n', 0), ('n==n', 0), ('n!=n', 1), ('!(n<1)', 1), ('z==-z', 1), ('x>2&&x<3', 1), ('x<i', 1)], 'double x=2.5,y=-1,z=0,n=z/z; int i=3; ')
    def test_convert(self): self.ints([('x', -3), ('(unsigned)3e9==3000000000u', 1), ('(char)65.9', 65), ('(short)-1000.5', -1000), ('(unsigned char)200.7', 200), ('(long long)1e15/1000000', 1000000000), ('(u+0.0)/2==2e9', 1), ('(double)l/1e9', 5), ('(q+0.0)/1e18', 18), ('(_Bool)0.1', 1), ('s=2.9', 2), ('s*=2.6', 5), ('i=1e10*0+7.7', 7), ('(unsigned)v==4000000000u', 1), ('(unsigned long long)w>>60', 15)], 'double x=-3.99,v=4e9,w=1.8e19; unsigned u=4000000000u; long long l=5000000000LL; unsigned long long q=18000000000000000000ULL; short s; int i; ')
    def test_change(self): self.body('double x=1.5,a[3]={1,2,3},*p=a; float f=2; int i=5,k=0; x+=2; x*=i; x-=0.5; x/=4; x++; --x; printf("%g ",x); *p++ *= 2.5; *p-- += f--; printf("%g %g %g ",a[0],a[1],f); i*=1.5; i-=0.5; a[k++]+=1; a[k]=a[k-1]*2; k++; printf("%d %d %g %g %g ",i,k,a[0],a[1],x++); printf("%g %g",x,++*p);', '4.25 2.5 4 1 6 2 3.5 7 4.25 5.25 4.5')
    def test_functions(self): self.fl([('add3(1.5,2,3.25f)', 6.75), ('(i?add3:mul3)(2,3,4)', 9), ('s.d+t.f', 4.5), ('sum(4,1.5,2.5,3.0,4.0)', 11), ('poly(2)', 17), ('deep(20)', 6765)], 'int i=1; struct p s,t; s.d=3; s.f=1.5f; t=s; ', '#include <stdarg.h>\ndouble add3(double a,int b,float c){return a+b+c;} double mul3(double a,int b,float c){return a*b*c;} struct p {char c; double d; float f;}; double sum(int n,...){ va_list v; double t=0; va_start(v,n); while(n--) t+=va_arg(v,double); va_end(v); return t; } double poly(double x){ return ((x+1)*x+1)*x+x*x-1-(x*x-x)*(2-x)-(x/x)*0; } double deep(int n){ return n<2?n:deep(n-1)+deep(n-2); }'.replace('((x+1)*x+1)*x+x*x-1', '((x+1)*x+1)*x+x*x-1'))
    def test_many_in_registers(self): self.body('double a=1,b=2,c=3,d=4,e=5,f=6,g=7,h=8,t=0; int i; for(i=0;i<3;i++){ t+=a*b+c*d+e*f+g*h; a++;b++;c++;d++;e++;f++;g++;h++; t+=id(a)*id(h); } printf("%g %g",t,a+h);', '520 15', 'double id(double x){ double p=x,q=1,r=2,s=3; int i; for(i=0;i<2;i++){ p+=q; q+=r; r+=s; s+=p; } return x; }')
    def test_printf(self):
        v = [('%f', 3.14159), ('%.0f', 2.5), ('%.0f', 3.5), ('%10.2f|', -1.005), ('%-10.1e|', 12345.678), ('%+.3g', 0.00001234), ('%g', 1e6), ('%g', 1e5), ('%g', 0.0), ('%#g', 1.5), ('%010.3f', -3.7), ('%E', 1e-300), ('%.15g', 0.1), ('%.17g', 0.1), ('%.3f', 1e15), ('%e', 0.0), ('%g', 1e100), ('%.20f', 1/3), ('%.1f', 0.05), ('%.0e', 9.5), ('%f', float('inf')), ('%5G|', float('-inf')), ('%.2f', 0.005), ('%.0f', 0.5), ('%.30g', 5e-324), ('% g', 2.0)]
        self.body('double z=0; ' + ' '.join('printf("%s\\n", %s);' % (f, '1/z' if x == float('inf') else '-1/z' if x == float('-inf') else repr(x)) for f, x in v), ''.join(f % x + '\n' for f, x in v))
    def test_constants(self): self.run_c('#include <stdio.h>\n#include <float.h>\ndouble a=1/4.0,b=-(2+3)*0.5; float f=1e-3; int n=(int)3.7+2; double t[]={DBL_MAX,DBL_MIN,DBL_EPSILON}; int main(void){ printf("%g %g %g %d %g %g %g %d %d",a,b,f,n,t[0],t[1],t[2],0.1+0.2==0.3,1.5>1); return 0; }', '0.25 -2.5 0.001 5 1.79769e+308 2.22507e-308 2.22045e-16 0 1')
    def test_not_paid_for(self): self.build('#include <stdio.h>\nint main(void){ printf("%d",1); return 0; }'); self.assertNotIn('__fp_format:', open(os.path.join(TMP, 't.s')).read())
    def test_mathematics(self):     # the last digits may differ
        import math as m; e = [('sin(1)', m.sin(1)), ('cos(100)', m.cos(100)), ('tan(-1.5)', m.tan(-1.5)), ('asin(.3)', m.asin(.3)), ('acos(-.9)', m.acos(-.9)), ('atan(5)', m.atan(5)), ('atan2(-1,-2)', m.atan2(-1, -2)), ('exp(3.5)', m.exp(3.5)), ('log(10)', m.log(10)), ('log10(1000)', 3), ('log2(8)', 3), ('pow(2.5,3.5)', 2.5 ** 3.5), ('pow(-2,5)', -32), ('sinh(1)', m.sinh(1)), ('cosh(2)', m.cosh(2)), ('tanh(.5)', m.tanh(.5)), ('hypot(3,4)', 5), ('fmod(-7.5,2)', -1.5), ('floor(-1.5)', -2), ('ceil(1.2)', 2), ('round(-2.5)', -3), ('trunc(-2.7)', -2), ('fabs(-3)', 3), ('ldexp(3,4)', 48), ('atof("-12.5e1x")', -125)]
        self.body(' '.join('printf("%%.12g\\n", %s);' % x for x, _ in e), ''.join('%.12g\n' % v for _, v in e), '#include <math.h>'); self.fl([('sqrt(2)', m.sqrt(2)), ('sqrt(1e-310)', m.sqrt(1e-310)), ('sqrt(9)', 3)])
    @unittest.skipUnless(HOSTCC, 'no C compiler on this machine')
    def test_random(self):
        V = ['x', 'y', 'z', '(double)f', '(double)h', 'i', 'u', 'l', 'a[i & 3]', 'g', 'p[1]']
        def ex(r, d):
            if d <= 0 or r.random() < .15: return r.choice(V + ['%.*g' % (r.randrange(1, 17), r.uniform(-100, 100)), '%d.0' % r.randrange(-9, 9), '1e%d' % r.randrange(-30, 30)])
            k = r.randrange(9); a, b = ex(r, d - 1), ex(r, d - 1)
            if k < 5: return '((double)%s %s %s)' % (a, r.choice('+-*/'), b)
            if k == 5: return '(%s %s %s ? %s : %s)' % (a, r.choice(['<', '>', '<=', '>=', '==', '!=']), b, a, ex(r, d - 1))
            if k == 6: return '(-(double)%s)' % a
            if k == 7: return 'fn(%s, %s)' % (a, b)
            return '(double)(%s)clip(%s)' % (r.choice(['int', 'short', 'signed char', 'long long', 'float']), a) if r.random() < .7 else '(%s && %s)' % (a, b)
        def st(r, d):
            k = r.randrange(6); lv = r.choice(['x', 'y', 'z', 'f', 'h', 'a[i & 3]', 'g', 'p[1]'])
            if k < 3: return '%s = %s;' % (lv, ex(r, 3))
            if k == 3: return '%s %s (double)%s;' % (r.choice(['x', 'y', 'a[i & 3]', 'g', '*p']), r.choice(['+=', '-=', '*=', '/=']), ex(r, 2))
            if k == 4: return r.choice(['x++;', '--y;', 'z = a[1]++;', 'i = clip(%s);' % ex(r, 2), 'l = clip(%s) * 1e6;' % ex(r, 1), 'u = (unsigned)(clip(%s) + 1e6);' % ex(r, 1)])
            return 'if (%s) { %s %s }' % (ex(r, 2), st(r, d - 1), st(r, d - 1)) if d else ';'
        n = int(os.environ.get('SPCC_RANDOM', '150')); start = int(os.environ.get('SPCC_SEED', '0'))
        for seed in range(start, start + n):
            r = random.Random(seed); s = '#include <stdio.h>\ndouble g = 0.7; void show(double x) { union { double d; unsigned w[2]; } v; v.d = x; if (x != x) puts("nan"); else printf("%08x%08x\\n", v.w[HI], v.w[1 - HI]); }\ndouble clip(double x) { return x != x ? 0 : x > 1000 ? 100 : x < -1000 ? -100 : x; } double fn(double x, float y) { return x - (double)y * 0.5; }\n'
            for k in range(3): s += 'void t%d(void) { double x = %r, y = %r, z = 3, a[4] = {1, -2.5, 1e10, 0.125}, *p = a; float f = 0.3f, h = 2; int i = %d; unsigned u = 3000000000u; long long l = -5000000000LL; %s show(x); show(y); show(z); show(f); show(h); show(a[0] + a[1]); show(a[2]); show(a[3]); show(i); show(u); show(l); }\n' % (k, r.uniform(-9, 9), r.uniform(-1, 1), r.randrange(-9, 9), ' '.join(st(r, 2) for _ in range(6)))
            s += 'int main(void) { t0(); t1(); t2(); show(g); return 0; }\n'; write('h.c', s); h = sh(HOSTCC, '-w', '-O0', '-fwrapv', '-ffp-contract=off', '-DHI=1', '-o', 'h', 'h.c'); self.assertEqual(h.returncode, 0, h.stderr)
            with self.subTest(seed=seed): self.run_c(s, sh('./h').stdout, '-DHI=1' if PC else '-DHI=0')

class Statements(Base):
    def test_loops(self): self.body('int i,t=0; for(i=0;i<10;i++){ if(i==3) continue; if(i==8) break; t+=i; } while(i>0) i-=3; do t++; while(t<30); for(;;) if(++t>40) break; printf("%d %d",t,i);', '41 -1')
    def test_switch(self): self.body('int i; for(i=-1;i<9;i++) printf("%d",f(i)); printf(" "); for(i=0;i<4;i++) printf("%d ",g(i*1000)); ', '9012355979 1 2 9 4 ', 'int f(int n){ switch(n){ case 0: return 0; case 1: return 1; case 2: return 2; case 3: n=3; break; case 4: case 5: return 5; case 7: n=7; break; default: return 9; } return n; } int g(int n){ switch(n){ case 0: return 1; case 1000: return 2; case 3000: return 4; } return 9; }')
    def test_goto(self): self.body('int i=0; again: i++; if(i<5) goto again; printf("%d",i);', '5')
    def test_scope(self): self.body('int x=1; { int x=2; { int x=3; printf("%d",x);} printf("%d",x);} printf("%d",x); for(int i=0;i<2;i++) printf("%d",i);', '32101')
    def test_static(self): self.body('f(); f(); printf("%d",f());', '3', 'int f(void){ static int n; return ++n; }')
    def test_recursion(self): self.body('printf("%d %d",ack(2,3),hanoi(10));', '9 1023', 'int ack(int m,int n){ return !m?n+1:!n?ack(m-1,1):ack(m-1,ack(m,n-1)); } int hanoi(int n){ return n?2*hanoi(n-1)+1:0; }')
    def test_many_variables(self): self.body('int a=1,b=2,c=3,d=4,e=5,f=6,g=7,h=8,i; int *p=&a; for(i=0;i<3;i++){ a+=b; b+=c; c+=d; d+=e; e+=f; f+=g; g+=h; h+=*p; } printf("%d %d %d %d %d %d %d %d",a,b,c,d,e,f,g,h);', self.many())
    @staticmethod
    def many():
        v = list(range(1, 9))
        for _ in range(3):
            for k in range(7): v[k] += v[k + 1]
            v[7] += v[0]
        return ' '.join(map(str, v))

class Data(Base):
    def test_globals(self): self.body('printf("%d %d %d %s %s %d %d",a[0],a[3],(int)(sizeof a/sizeof a[0]),s,t[1],m[1][0],*pa);', '1 0 5 hi two 3 9', 'int a[5]={1,2,3}; char s[]="hi"; char *t[]={"one","two"}; int m[2][2]={{1,2},{3,4}}; int b=9; int *pa=&b;')
    def test_structs(self): self.body('struct p q={3,4},r; struct p *z=&q; r=q; r.x++; z->y=10; swap(&q,&r); printf("%d %d %d %d ",q.x,q.y,r.x,r.y); r=make(7,8); printf("%d %d %d ",r.x,r.y,sum(r)); printf("%d %s %d",l.in.y,l.name,make(5,6).y);', '4 4 3 10 7 8 15 2 zed 6', 'struct p { int x; short y; }; struct l { char c; struct p in; char name[4]; } l={1,{1,2},"zed"}; void swap(struct p *a,struct p *b){ struct p t=*a; *a=*b; *b=t; } struct p make(int x,int y){ struct p r; r.x=x; r.y=y; return r; } int sum(struct p a){ return a.x+a.y; }')
    def test_big_struct(self): self.body('struct b x,y; int i; for(i=0;i<50;i++) x.a[i]=i; x.c=5; y=x; x.a[49]=0; printf("%d %d %d",y.a[49],y.c,sizeof(struct b)==202 && f(y)==49+5);', '49 5 1', 'struct b { int a[50]; char c; }; int f(struct b v){ return v.a[49]+v.c; }')
    def test_union_enum(self): self.body('union u v; enum e k=B; v.l=0x12345678; printf("%x %x %d %d",v.s[0],v.c[3],k,C);', '5678 12 5 6' if PC else '1234 78 5 6', 'union u { int l; short s[2]; char c[4]; }; enum e { A, B=5, C };')
    def test_list(self): self.body('struct n *h=0,*p; int i; for(i=0;i<5;i++){ p=malloc(sizeof *p); p->v=i; p->next=h; h=p; } for(p=h;p;p=p->next) printf("%d",p->v);', '43210', 'struct n { int v; struct n *next; };')
    def test_local_init(self): self.body('int a[4]={1,2}; char s[]="xyz"; char t[6]="ab"; struct { int a; char b[3]; } q={7,"no"}; printf("%d%d%d %s %d %s %d %s",a[1],a[2],a[3],s,(int)sizeof s,t,q.a,q.b);', '200 xyz 4 ab 7 no')
    def test_typedef(self): self.body('num a=3; list l={1,2,3}; fn f=sq; printf("%d %d %d",a,l[2],f(a));', '3 3 9', 'typedef int num; typedef num list[3]; typedef int (*fn)(int); int sq(int x){return x*x;}')
    def test_strings(self): self.body(r'char *p="a\tb\"c" "def"; printf("%s %d",p,(int)strlen(p));', 'a\tb"cdef 8')
    def test_tentative(self): self.run_c('int x; int x=5; extern int x; int f(void); int main(void){ return f()+x; } int f(void){ return 2; }', '', rc=7)

    def test_c99_more(self):                    # bit-fields, designated initialisers, hexadecimal fractions, arrays without a length at the end: as the host's compiler has it
        src = r'''#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
enum E { E0, E1, E2, E3 };
struct B { unsigned a : 3, b : 9; int c : 5; signed char d; unsigned e : 1, : 4, f : 20; enum E g : 2; unsigned : 0; unsigned short h : 7; int z; };
struct P { int x, y; const char *n; struct { short s; char t[4]; } in; };
struct F { int n; short v[]; };
struct B g1 = { 5, 300, -7, -3, 1, 0xabcde, E3, 99, 77 };
struct P g2 = { .n = "name", .x = 3, .in = { .t = "ab", .s = -2 } };
int g3[10] = { 1, [2] = 20, 30, [7] = 70 }, g4[] = { [4] = 1, 2 };
struct P g5[3] = { { 1, 2 }, [2] = { .y = 9 } };
#if UINT64_MAX == 0xffffffffffffffff && 0x100000000 > 1
int wide = 1;
#endif
#if INT32_MAX == 2147483647 && (1 << 31) > 0
int wide2 = 1;
#endif
static void show(const struct B *b) { printf("%d %d %d %d %d %d %d %d %d\n", (int)b->a, (int)b->b, b->c, b->d, (int)b->e, (int)b->f, (int)b->g, b->h, b->z); }
int main(void)
{
    struct B b, lb = { .g = E1, .a = 6, .c = -2, .d = 4 }; struct P l = { .in = { 5 }, .y = 2 }, m[2] = { [1] = { .n = "m" } }; struct F *f = malloc(sizeof *f + 6); int i, k = 3, q[6] = { [3] = 1, k, [1] = k * 2 }; const struct B *cb = &g1;
    memset(&b, 0, sizeof b); show(&g1); show(&lb);
    b.a = 9; b.b = 0x3ff; b.c = 15; b.c++; b.e = 3; b.f = 1 << 19; b.f += 5; b.g = E2; b.h = 127; b.h++; b.z = -1; show(&b);
    b.c = -1; b.c >>= 1; b.b ^= 0x55; b.a |= 4; b.b--; --b.a; k = b.a++; k += b.c * 10; b.f = b.f / 3; show(&b); printf("%d %d %d\n", k, (b.a = 15), (b.c = 31));
    b = *cb; show(&b); printf("%d %d %d\n", b.g == E3, cb->c < 0, b.a - 6 < 0);
    printf("%d %d %s %d %s\n", g2.x, g2.y, g2.n, g2.in.s, g2.in.t); for (i = 0; i < 10; i++) printf("%d ", g3[i]); printf("%d %d %d %d %d\n", (int)(sizeof g4 / sizeof *g4), g4[5], g5[0].y, g5[1].x, g5[2].y);
    printf("%d %d %d %s %d %d\n", l.in.s, l.y, l.x, m[1].n, m[0].x, m[0].n == NULL); for (i = 0; i < 6; i++) printf("%d ", q[i]);
    f->n = 3; for (i = 0; i < 3; i++) f->v[i] = i * i; printf("%d %d %d %d\n", (int)sizeof *f, f->v[2], wide, wide2); printf("%g %g %g\n", 0x1.8p3, 0x.8p0, 0xAp-2f); free(f); return 0;
}
'''
        write('h.c', src); h = sh(HOSTCC, '-w', '-O0', '-fwrapv', '-o', 'h', 'h.c'); self.assertEqual(h.returncode, 0, h.stderr); self.run_c(src, sh('./h').stdout)

class Preprocessor(Base):
    def test_macros(self): self.ints([('SQ(3+1)', 16), ('MAX(2,7)', 7), ('ADD(1,ADD(2,3))', 6), ('CAT(1,2)', 12), ('N', 3), ('EMPTY 4', 4), ('ALL(ADD, 2)', 7), ('ALL(MAX, 3)', 7)], '', '#define SQ(x) ((x)*(x))\n#define MAX(a,b) ((a)>(b)?(a):(b))\n#define ADD(a,b) ((a)+(b))\n#define CAT(a,b) a##b\n#define M 3\n#define N M\n#define EMPTY\n#define ALL(X, n) X(n, 1) + X(4, 0)')
    def test_strings(self): self.body('puts(S(a + "b")); puts(X(V)); P("%d %d\\n",1,2);', 'a + "b"\n42\n1 2\n', '#define S(x) #x\n#define X(x) S(x)\n#define V 42\n#define P(...) printf(__VA_ARGS__)')
    def test_self(self): self.ints([('f(1)', 2)], '', 'int f(int x){return x+1;}\n#define f(x) f(x)')
    def test_if(self): self.ints([('R', 3), ('Q', 1)], '', '#if 0\n#error no\n#elif defined(A) || 2*3==7\n#define R 1\n#elif !defined A && __SPCC__\n#define R 3\n#else\n#define R 4\n#endif\n#ifndef R\n#define Q 0\n#else\n#define Q 1\n#endif')
    def test_include(self): self.run_c('#include "my.h"\n#include "my.h"\nint main(void){ return X; }', '', rc=9, extra={'my.h': '#ifndef MY\n#define MY\n#define X 9\n#endif\n'})
    def test_continuation(self): self.ints([('Z', 6)], '', '#define Z 1+ \\\n 2+ \\\n 3 /* a\n comment */ // more')
    def test_line(self): self.run_c('int main(void)\n{\n return __LINE__;\n}', '', rc=3)

class Library(Base):
    def test_printf(self): self.body('printf("%5d|%-5d|%05d|%+d|%x|%X|%#x|%o|%u|%c|%%|%s|%.2s|%8.3s|%-4s|%.3d|%*d|%ld\\n",42,42,-42,42,255,255,255,8,4000000000u,65,"str","abc","abcdef","ab",5,4,7,-2147483647L-1);', '   42|42   |-0042|+42|ff|FF|0xff|10|4000000000|A|%|str|ab|     abc|ab  |005|   7|-2147483648\n')
    def test_strings(self): self.body('char b[20]="abc"; strcat(b,"def"); printf("%s %d %d %s %s %s %d ",b,strcmp("a","b")<0,strncmp("abx","aby",2),strchr(b,\'c\'),strrchr("a/b/c",\'/\'),strstr("hello","ll"),(int)strspn("aab","a")); memmove(b+1,b,5); b[6]=0; printf("%s ",b); memset(b,\'z\',9); b[9]=0; printf("%s %d",b,memcmp("ab","ac",2)<0);', 'abcdef 1 0 cdef /c llo 2 aabcde zzzzzzzzz 1')
    def test_malloc(self): self.body('char *p[40]; int i,ok=1; for(i=0;i<40;i++){ p[i]=malloc(i*97+1); memset(p[i],i,i*97+1); } for(i=0;i<40;i+=2) free(p[i]); for(i=0;i<40;i+=2){ p[i]=malloc(i*50+1); memset(p[i],i,i*50+1); } for(i=0;i<40;i++) if(p[i][0]!=i||p[i][i*50]!=i) ok=0; p[0]=realloc(p[0],5000); for(i=0;i<40;i++) free(p[i]); printf("%%d %%d",ok,malloc(%d)!=0);' % (40000 if TARGET == 'pc16' else 100000), '1 1')
    def test_qsort(self): self.body('int a[100],i; for(i=0;i<100;i++) a[i]=(i*37)%101; qsort(a,100,4,cmp); for(i=1;i<100&&a[i-1]<=a[i];i++); printf("%d %d %d",i,a[0],*(int*)bsearch(&a[50],a,100,4,cmp)==a[50]);', '100 0 1', 'int cmp(const void*a,const void*b){ return *(int*)a-*(int*)b; }')
    def test_numbers(self): self.ints([('atoi("  -123x")', -123), ('strtol("ff",0,16)', 255), ('strtol("0x1F",0,0)', 31), ('abs(-4)', 4)])
    def test_files(self): self.body('FILE *f=fopen("X.TXT","w"); char b[100]; int i,t=0; for(i=0;i<500;i++) fprintf(f,"line %d\\n",i); fclose(f); f=fopen("x.txt","r"); while(fgets(b,100,f)) t++; printf("%d %d ",t,feof(f)!=0); fseek(f,7,SEEK_SET); fgets(b,100,f); printf("%s",b); printf("%ld ",ftell(f)); fclose(f); f=fopen("X.TXT","a"); fputs("end",f); fclose(f); f=fopen("X.TXT","r"); fseek(f,-3,SEEK_END); printf("%s %d ",fgets(b,100,f),fopen("NOPE","r")==0); fclose(f); printf("%d",remove("X.TXT"));', '500 1 line 1\n14 end 1 0')
    def test_input_and_args(self): self.run_c('#include <stdio.h>\nint main(int c,char**v){ char b[50]; fgets(b,50,stdin); printf("%d %s %s %s",c,v[1],v[2],b); return 4; }', '3 one TWO typed\n', rc=4, args=('one', 'TWO'), stdin='typed\n')

class Assembly(Base):
    """C and assembly in one program"""
    @unittest.skipIf(PC, 'the 68000\'s')
    def test_fast_doubles(self):                # fpfast.s against fp.c, bit by bit: usual numbers and strange ones
        if FLAGS and '-m68030' != FLAGS[-1]: return
        self.run_c('''#include <stdio.h>
typedef unsigned long long U; U _fp_add(U,U), _fp_sub(U,U), _fp_mul(U,U), _fp_div(U,U), _fp_add_c(U,U), _fp_sub_c(U,U), _fp_mul_c(U,U), _fp_div_c(U,U); int _fp_cmpl(U,U), _fp_cmpg(U,U), _fp_cmpl_c(U,U), _fp_cmpg_c(U,U);
static unsigned long s = 12345; static unsigned long r(void) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
static U v(void) { unsigned long h = r(), l = r(), k = r() % 16; if (k < 3) l = 0; if (k == 1 || k == 4) h &= 0xfff00000; if (k == 5) { l |= 0xffffff00; h |= 0xfffff; } if (k == 6) l &= 15; if (k == 7) h &= 0x800fffff; else if (k == 8) h |= 0x7ff00000; else if (k == 9) { h &= 0x80000000; l = 0; } else if (k < 14) h = (h & 0x800fffff) | ((1023 + r() % 70 - 35) << 20); return (U)h << 32 | l; }
int main(void) { int i, bad = 0; for (i = 0; i < 4000; i++) { U a = v(), b = v(); if (r() % 4 == 0) b = a ^ (U)(r() % 5) ^ (r() % 2 ? (U)1 << 63 : 0);
bad += (_fp_add(a, b) != _fp_add_c(a, b)) + (_fp_sub(a, b) != _fp_sub_c(a, b)) + (_fp_mul(a, b) != _fp_mul_c(a, b)) + (_fp_div(a, b) != _fp_div_c(a, b)) + (_fp_cmpl(a, b) != _fp_cmpl_c(a, b)) + (_fp_cmpg(a, b) != _fp_cmpg_c(a, b)); } printf("%d", bad); return 0; }''', '0')

    def test_roots(self):
        import math, struct
        n = [2, 3, 4, 1e-310, 5e-324, 1.7976931348623157e308, 0.1, 1 - 2**-53, 1 + 2**-52, 2 + 2**-51, 4 - 2**-51, 1e15 + 0.5, 1 / 3]; b = [struct.unpack('>Q', struct.pack('>d', x))[0] for x in n]
        self.run_c('#include <stdio.h>\n#include <math.h>\nstatic const unsigned long long t[] = {%s}; int main(void) { int i; union { unsigned long long u; double d; } v; for (i = 0; i < %d; i++) { v.u = t[i]; v.d = sqrt(v.d); printf("%%08lx%%08lx ", (unsigned long)(v.u >> 32), (unsigned long)v.u); } return 0; }' % (','.join('0x%xULL' % x for x in b), len(b)), ''.join(struct.pack('>d', math.sqrt(x)).hex() + ' ' for x in n))

    @unittest.skipIf(PC, 'the 68000\'s')
    def test_both_ways(self): self.run_c('#include <stdio.h>\nint half(int n); int twice(int n){ return n*2; }\nint main(void){ printf("%d",half(40)); return 0; }', '25', extra={'x.s': '; d0 = twice(n/4) + 5\n\tsection\ttext\n_half:\tmove.l\t4(sp),d0\n\tlsr.l\t#2,d0\n\tmove.l\td0,-(sp)\n\tjsr\t_twice\n\taddq.l\t#4,sp\n\taddq.l\t#5,d0\n\trts\n'})
    @unittest.skipIf(PC, 'the 68000\'s')
    def test_own_routine(self):                 # the library has it, too, in assembler and in C: the program's own counts, and the library's others work
        own = {'x.s': '\tsection\ttext\n\txdef\t_Tgetdate,_labs\n_Tgetdate:\tmove.l\t#77,d0\n\trts\n_labs:\tmove.l\t#88,d0\n\trts\n'}
        self.run_c('#include <stdio.h>\n#include <stdlib.h>\n#include <tos.h>\nint main(void){ printf("%d %ld %d %d",(int)Tgetdate(),labs(-5L),abs(-5),Sversion() != 0); return 0; }', '77 88 5 1', extra=own)
        self.run_c('#include <stdio.h>\nlong Tgetdate(void){ return 66; } long Tgettime(void); int main(void){ Tgettime(); printf("%d",(int)Tgetdate()); return 0; }', '66')
    def test_shared_data(self): self.run_c('extern short tab[]; extern int count; int main(void){ int i,t=0; for(i=0;i<count;i++) t+=tab[i]; return t; }', '', rc=60, extra={'x.s': '\tsection\tdata\n_tab:\tdc.w\t10,20,30\n%s_count:\tdc.l\t3\n' % ('\tsection\tnear\n' if PC else '')})
    @unittest.skipIf(PC, 'the 68000\'s')
    def test_inline(self): self.run_c('int g; int main(void){ asm("\\tmove.l\\t#41,_g\\n\\taddq.l\\t#1,_g"); return g; }', '', rc=42)
    @unittest.skipIf(PC, 'the 68000\'s')
    def test_registers_kept(self):
        """a function must give d3-d7/a2-a6 back as they were"""
        self.run_c('int work(int a,int b){ int i,j,k,l,m,t=0; char *p="abcdef",*q=p,*r=q,*s=r; for(i=0;i<a;i++) for(j=0;j<b;j++) for(k=0;k<2;k++){ l=i*j; m=l+k; t+=m+*p+*q+*r+*s; } return t; } int check(void); int main(void){ return check(); }', '', rc=1, extra={'x.s': '''	section	text
_check:	movem.l	d2-d7/a2-a6,-(sp)
	movem.l	regs(pc),d3-d7/a2-a6
	pea	3.w
	pea	2.w
	jsr	_work
	addq.l	#8,sp
	movem.l	d3-d7/a2-a6,-(sp)
	lea	regs(pc),a0
	moveq	#9,d1
	moveq	#1,d0
.c:	cmpm.l	(a0)+,(sp)+
	beq.s	.ok
	moveq	#2,d0
.ok:	dbra	d1,.c
	movem.l	(sp)+,d2-d7/a2-a6
	rts
regs:	dc.l	$11111111,$22222222,$33333333,$44444444,$55555555,$66666666,$77777770,$88888880,$99999990,$aaaaaaa0
'''})
    def test_unused_left_out(self): self.build('int used(void){return 1;} int unused(void){return 2;} int main(void){return used();}'); t = open(os.path.join(TMP, 't.s')).read(); self.assertIn('_used:', t); self.assertNotIn('_unused:', t); self.assertNotIn('_printf', t)
    @unittest.skipIf(PC, 'the 68000\'s')
    def test_debug_lines(self): self.build('int main(void)\n{\n return 5;\n}', '-g'); self.assertIn('dbgline\t"t.c",3', open(os.path.join(TMP, 't.s')).read())

    @unittest.skipIf(PC, 'the 68000\'s')
    def test_library_calculates(self):          # table.c uses doubles, the program itself doesn't: printf must not ask for them
        self.build('#include <stdio.h>\n#include <table.h>\nint main(int c, char **v){ if (c > 5) table_sort(NULL, 0, 0); printf("%d", c); return 0; }')
@unittest.skipUnless(PC, 'the PC\'s')
class AssemblyPC(Base):
    X = TARGET == 'pc16'
    def test_both_ways(self): self.run_c('#include <stdio.h>\nint half(int n); int twice(int n){ return n*2; }\nint main(void){ printf("%d",half(40)); return 0; }', '25', extra={'x.s': '\tsection\ttext\n_half:\tpush\tbp\n\tmov\tbp, sp\n\tmov\tax, [bp+6]\n\tshr\tax, 1\n\tshr\tax, 1\n\txor\tdx, dx\n\tpush\tdx\n\tpush\tax\n\tcall\tfar _twice\n\tadd\tsp, 4\n\tadd\tax, 5\n\tpop\tbp\n\tretf\n' if self.X else '\tsection\ttext\n_half:\tmov\teax, [rsp+8]\n\tshr\teax, 2\n\tpush\trax\n\tcall\t_twice\n\tpop\trcx\n\tadd\teax, 5\n\tret\n' if TARGET == 'pc64' else '\tsection\ttext\n_half:\tmov\teax, [esp+4]\n\tshr\teax, 2\n\tpush\teax\n\tcall\t_twice\n\tpop\tecx\n\tadd\teax, 5\n\tret\n'})
    def test_own_routine(self):
        self.run_c('#include <stdio.h>\nlong Tgetdate(void){ return 66; } long Tgettime(void); int main(void){ Tgettime(); printf("%d",(int)Tgetdate()); return 0; }', '66')
    def test_inline(self): self.run_c('int g; int main(void){ %s return g; }' % ('asm("\\tmov\\tax, seg _g\\n\\tmov\\tes, ax\\n\\tmov\\tword [es:_g], 42");' if self.X else 'asm("\\tmov\\tdword [_g], 41\\n\\tinc\\tdword [_g]");'), '', rc=42)
    def test_registers_kept(self):
        """a function gives the registers that C uses for variables back as they were"""
        work = 'int work(int a,int b){ int i,j,k,l,m,t=0; char *p="abcdef",*q=p,*r=q,*s=r; for(i=0;i<a;i++) for(j=0;j<b;j++) for(k=0;k<2;k++){ l=i*j; m=l+k; t+=m+*p+*q+*r+*s; } return t; } int check(void); int main(void){ return check(); }'
        self.run_c(work, '', rc=1, extra={'x.s': """	section	text
_check:	push	si
	push	di
	mov	si, 1111
	mov	di, 2222
	xor	dx, dx
	push	dx
	mov	ax, 3
	push	ax
	push	dx
	dec	ax
	push	ax
	call	far _work
	add	sp, 8
	mov	ax, 2
	xor	dx, dx
	cmp	si, 1111
	jne	.no
	cmp	di, 2222
	jne	.no
	dec	ax
.no:	pop	di
	pop	si
	retf
""" if self.X else """	section	text
_check:	push	rbx
	push	rsi
	push	rdi
	push	r12
	push	r13
	push	r14
	push	r15
	mov	rbx, $11111111:$22222222
	mov	rsi, $21111111:$22222222
	mov	rdi, $31111111:$22222222
	mov	r12, $41111111:$22222222
	mov	r13, $51111111:$22222222
	mov	r14, $61111111:$22222222
	mov	r15, $71111111:$22222222
	push	3
	push	2
	call	_work
	add	rsp, 16
	mov	eax, 2
	mov	rcx, $11111111:$22222222
	cmp	rbx, rcx
	jne	.no
	mov	rcx, $21111111:$22222222
	cmp	rsi, rcx
	jne	.no
	mov	rcx, $31111111:$22222222
	cmp	rdi, rcx
	jne	.no
	mov	rcx, $41111111:$22222222
	cmp	r12, rcx
	jne	.no
	mov	rcx, $51111111:$22222222
	cmp	r13, rcx
	jne	.no
	mov	rcx, $61111111:$22222222
	cmp	r14, rcx
	jne	.no
	mov	rcx, $71111111:$22222222
	cmp	r15, rcx
	jne	.no
	dec	eax
.no:	pop	r15
	pop	r14
	pop	r13
	pop	r12
	pop	rdi
	pop	rsi
	pop	rbx
	ret
""" if TARGET == 'pc64' else """	section	text
_check:	push	ebx
	push	esi
	push	edi
	mov	ebx, $1111
	mov	esi, $2222
	mov	edi, $3333
	push	3
	push	2
	call	_work
	add	esp, 8
	mov	eax, 2
	cmp	ebx, $1111
	jne	.no
	cmp	esi, $2222
	jne	.no
	cmp	edi, $3333
	jne	.no
	dec	eax
.no:	pop	edi
	pop	esi
	pop	ebx
	ret
"""})
    @unittest.skipIf(TARGET == 'pc64', 'x64run has no folders')
    def test_files(self): self.body('FILE *f=fopen("ABC.DAT","wb"); static char b[40000]; long i,n=0; DTA *d=Fgetdta(); char p[80]; for(i=0;i<40000;i++) b[i]=i*7; fwrite(b,1,40000,f); fseek(f,100,0); fputc(99,f); fclose(f); memset(b,0,40000); f=fopen("abc.dat","rb"); printf("%d ",(int)fread(b,1,50000,f)); fclose(f); for(i=0;i<40000;i++) n+=b[i]!=(char)(i*7); printf("%ld %d ",n,b[100]); printf("%ld ",Fsfirst("*.DAT",0)); printf("%ld %s ",d->d_length,d->d_fname); rename("ABC.DAT","X.DAT"); printf("%ld ",Fopen("ABC.DAT",0)); printf("%d ",remove("X.DAT")); Dcreate("DD"); Dsetpath("DD"); Dgetpath(p,0); printf("%s %ld ",p,Dgetdrv()); Dsetpath(".."); printf("%ld",Ddelete("DD"));', '40000 1 99 0 40000 ABC.DAT -33 0 \\DD 3 0', '#include <tos.h>')
    def test_memory(self): self.body('char *p[200]; int i,j,bad=0; for(i=0;i<200;i++){ p[i]=malloc(i*13+1); if(!p[i]) return 9; memset(p[i],i,i*13+1); } for(i=0;i<200;i+=2) free(p[i]); for(i=0;i<200;i+=2){ p[i]=malloc(i*13+1); memset(p[i],i,i*13+1); } for(i=0;i<200;i++) for(j=0;j<i*13+1;j++) bad+=p[i][j]!=(char)i; printf("%d",bad); p[0]=malloc(30000); memset(p[0],1,30000); free(p[0]);', '0')
class Errors(Base):
    def test_messages(self):
        for s, t in [('int main(void){ return x; }', 'x is not declared'), ('int main(void){ return (int)atof("1"); }', 'atof needs #include <stdlib.h>'), ('int main(void){ int Xa = 1; return xA; }', 'xA is not declared. Did you mean Xa?'), ('int main(void){ return frm_a; }', 'no form called a'), ('int main(void){ int a; int a; }', 'already declared'), ('int main(void){ return 1 }', "';' expected"), ('int f(int a){return a;} int main(void){ return f(); }', 'not enough arguments'), ('int f(int a){return a;} int main(void){ return f(1,2); }', 'too many arguments'),
                     ('int main(void){ 5=6; }', 'assigned to'), ('int main(void){ break; }', 'break outside'), ('int main(void){ int a[2]; a=0; }', 'assigned to'), ('struct s {int a;}; int main(void){ struct s x; x.b=1; }', 'no member b'), ('int main(void){ goto z; }', 'z is not defined'), ('int main(void){ return 1.5 % 2; }', 'whole numbers'), ('int main(void){ char *p; p=p+1.0; }', 'do not go together'), ('int a[1.5];', 'whole constant'), ('int x[];', 'size of x'),
                     ('#if 1\nint a;', 'no #endif'), ('#include "none.h"\n', "can't open <none.h>"), ('int main(void){ char *s="abc; }', 'closing quote'), ('int main(void){ return 1/0; }', 'division by zero'), ('int main(void){ switch(1){ case 1: case 1: ; } }', 'there twice'), ('int main(void){ int *p; p*2; }', 'pointer'), ('int main(void){', '} expected')]:
            with self.subTest(s): self.bad(s, t)
    def test_list_gives_the_size(self): self.run_c(r'''#include <stdio.h>
struct s { char t[7]; long z; };
int f(int p) { int a[] = { 0,4,p,2 }, k = 0, i; const char *n[] = { "x", "yy", "zzz" }; short m[][2] = { {1,2},{3,4},{p,6} }; struct s q[2]; for (i = 0; i < (int)(sizeof a / sizeof a[0]); i++) k += a[i]; printf("%d %d %s %d %d %d\n", k, (int)(sizeof n / sizeof *n), n[2], (int)sizeof m, m[2][0], (int)sizeof (q)[0].t - 1); return k; }
int main(void) { int a = f(5), b = f(7); return a + b != 24; }''', '11 3 zzz 12 5 6\n13 3 zzz 12 7 6\n')
    def test_line_number(self): self.bad('int a;\n\nint main(void) {\n  oops;\n}\n', 'line 4 of "t.c"')
    def test_warnings(self): r = self.build('int main(void){ int a; char *p; short *q; p=5; q=&a; return 0; }'); self.assertIn('a number is used as a pointer', r.stderr); self.assertIn('pointer types differ', r.stderr)

@unittest.skipUnless(HOSTCC, 'no C compiler on this machine')
class Random(Base):
    """random programs: spcc's result must be that of the machine's own compiler"""
    V = [('int', 'a'), ('int', 'b'), ('unsigned', 'u'), ('short', 's'), ('unsigned short', 'w'), ('signed char', 'c'), ('unsigned char', 'k'), ('long long', 'l'), ('unsigned long long', 'q')]
    def ex(self, r, d):
        if d <= 0 or r.random() < .15: return r.choice([v for _, v in self.V] + ['g', 'arr[%d]' % r.randrange(4), 'st.m', 'p[%d]' % r.randrange(4), str(r.choice([0, 1, 2, 3, 7, 10, 255, 256, 1000, 65535, 65536, 100000, 2147483647])), '(%d)' % -r.randrange(200)])
        k = r.randrange(12); a, b = self.ex(r, d - 1), self.ex(r, d - 1)
        if k < 5: return '(%s %s %s)' % (a, r.choice(['+', '-', '*', '&', '|', '^']), b)
        if k == 5: return '(%s %s (%s & 15))' % (a, r.choice(['<<', '>>']), b)
        if k == 6: return '(%s %s ((%s & 1023) + 1))' % (a, r.choice(['/', '%']), b)
        if k == 7: return '(%s %s %s)' % (a, r.choice(['<', '>', '<=', '>=', '==', '!=', '&&', '||']), b)
        if k == 8: return '(%s ? %s : %s)' % (a, b, self.ex(r, d - 1))
        if k == 9: return '(%s%s)' % (r.choice(['-', '~', '!']), a)
        if k == 10: return '((%s)%s)' % (r.choice(['signed char', 'unsigned char', 'short', 'unsigned short', 'int', 'unsigned', 'long long', '_Bool']), a)
        return 'f(%s, %s)' % (a, b) if r.random() < .8 else 'lf(%s)' % a
    def st(self, r, d):
        k = r.randrange(9); lv = r.choice([v for _, v in self.V] + ['g', 'arr[%s & 3]' % self.ex(r, 1), 'st.m', 'p[%s & 3]' % self.ex(r, 0)])
        if k < 4: return '%s = %s;' % (lv, self.ex(r, 3))
        if k == 4: return '%s %s %s;' % (lv, r.choice(['+=', '-=', '*=', '&=', '|=', '^=']), self.ex(r, 2))
        if k == 5: return r.choice(['%s++;', '--%s;', 'g = %s++;', 'a = --%s;']) % r.choice([v for _, v in self.V if v != 'a'])
        if k == 6: return '%s %s (%s & 7) + 1;' % (lv, r.choice(['<<=', '>>=', '/=', '%=']), self.ex(r, 1))
        if d <= 0: return ';'
        if k == 7: return 'if (%s) { %s } else { %s }' % (self.ex(r, 2), self.st(r, d - 1), self.st(r, d - 1))
        return 'for (i%d = 0; i%d < %d; i%d++) { %s %s }' % (d, d, r.randrange(1, 6), d, self.st(r, d - 1), self.st(r, d - 1))
    def program(self, seed):
        r = random.Random(seed); s = ['#include <stdio.h>', 'int g = 5; short arr[4] = {1, -2, 300, 4}; struct S { char x; int m; } st; int tab[4] = {9, 8, 7, 6};', 'int f(int x, short y) { return x - y * 3; }', 'long long lf(long long x) { return x * 3 - 1; }']
        for n in range(4):
            s.append('int t%d(void) { %s int i1 = 0, i2 = 0; int *p = tab; %s %s return (int)(a ^ b ^ u ^ s ^ w ^ c ^ k ^ l ^ l >> 32 ^ q ^ q >> 32); }' % (n, ' '.join('%s %s = %d;' % (t, v, r.randrange(-300, 300)) for t, v in self.V), 'int *z = &a; (*z)++; ' if r.random() < .3 else '', ' '.join(self.st(r, 2) for _ in range(6))))
        s.append('int main(void) { %s printf("%%d %%d %%d %%d %%d\\n", g, arr[0] + arr[1], arr[2] ^ arr[3], st.m, tab[0] ^ tab[1] ^ tab[2] ^ tab[3]); return 0; }' % ' '.join('printf("%%d\\n", t%d());' % n for n in range(4))); return '\n'.join(s) + '\n'
    @unittest.skipUnless(HOSTCC, 'no C compiler here')
    def test_random_wide(self):                 # long long with everything else
        T = ['long long', 'unsigned long long', 'int', 'unsigned', 'short', 'unsigned short', 'signed char', 'unsigned char']
        def ex(r, d):
            k = r.randrange(12) if d else r.randrange(3)
            if k == 0: return r.choice(['0LL', '1LL', '5', '-7', '255', '0x7fffffff', '0x80000000u', '-1LL', '0x123456789abcdefLL', '0xffffffff00000000ull', '4096', '300LL', '8u'])
            if k < 3: return r.choice(['v%d' % r.randrange(8), 'p->%s' % r.choice('abcd'), 'w[%s & 3]' % (ex(r, 0) if d else 'v2'), 'g', 'z[v4 & 1]'])
            if k == 3: return '(%s)(%s)' % (r.choice(T), ex(r, d - 1))
            if k == 4: return '(%s %s (int)(%s & %d))' % (ex(r, d - 1), r.choice(['<<', '>>']), ex(r, d - 1), r.choice([31, 7, 15]))
            if k == 5: return '(%s %s (%s | 1))' % (ex(r, d - 1), r.choice('/%'), r.choice(['(%s & 0xffff)' % ex(r, d - 1), '(%s >> 1 & 0xffffffffffLL)' % ex(r, d - 1)]))
            if k == 6: return '(%s ? %s : %s)' % (ex(r, d - 1), ex(r, d - 1), ex(r, d - 1))
            if k == 7: return '(%s %s %s)' % (ex(r, d - 1), r.choice(['<', '>', '<=', '>=', '==', '!=', '&&', '||']), ex(r, d - 1))
            if k == 8: return '%s(%s)' % (r.choice(['-', '~', '!', 'f', '(int)f']), ex(r, d - 1))
            return '(%s %s %s)' % (ex(r, d - 1), r.choice('+-*&|^'), ex(r, d - 1))
        def st(r, d):
            lv = r.choice(['v%d' % r.randrange(8), 'v%d' % r.randrange(2), 'p->%s' % r.choice('abcd'), 'w[%s & 3]' % ex(r, 1), 'g', 'z[%s & 1]' % ex(r, 1)]); k = r.randrange(9)
            if k < 3: return '%s = %s;' % (lv, ex(r, 3))
            if k < 5: return '%s %s %s;' % (lv, r.choice(['+=', '-=', '*=', '&=', '|=', '^=']), ex(r, 2))
            if k == 5: return '%s %s (%s & 15) + 1;' % (lv, r.choice(['<<=', '>>=', '/=', '%=']), ex(r, 1))
            if k == 6: return r.choice(['%s++;', '--%s;', 'g = %s++;', 'v0 = --%s;', 'v3 = %s--;']) % lv
            if d <= 0: return 'g ^= %s;' % ex(r, 1)
            if k == 7: return 'if (%s) { %s } else { %s }' % (ex(r, 2), st(r, d - 1), st(r, d - 1))
            return 'for (i%d = 0; i%d < %d; i%d++) { %s %s }' % (d, d, r.randrange(1, 5), d, st(r, d - 1), st(r, d - 1))
        count = int(os.environ.get('SPCC_RANDOM', '150')); start = int(os.environ.get('SPCC_SEED', '0'))
        for seed in range(start, start + count):
            r = random.Random(seed); src = '#include <stdio.h>\nstruct S { int a; long long b; unsigned char c; unsigned long long d; } s = {1, -2, 3, 4}; long long g = 77, w[4] = {1, -1, 1LL << 40, 9}; unsigned z[2] = {5, 0xfffffff0u};\nvoid show(long long x) { printf("%08x%08x ", (unsigned)(x >> 32), (unsigned)x); }\nlong long f(long long x) { return (x ^ g) - (x >> 3); }\n'
            for n in range(3): src += 'void t%d(int k, struct S *p) { int i1, i2; %s %s show(%s); }\n' % (n, ' '.join('%s v%d = (%s)%s;' % (T[i], i, T[i], r.choice(['k', 'k * 1000003LL', '-1', 'g'])) for i in range(8)), ' '.join(st(r, 2) for _ in range(7)) + ' '.join('show(v%d);' % i for i in range(8)), ex(r, 2))
            src += 'int main(void) { int i; for (i = 0; i < 3; i++) { t0(i, &s); t1(i - 5, &s); t2(i * 999, &s); } show(g); show(s.a); show(s.b); show(s.c); show(s.d); for (i = 0; i < 4; i++) show(w[i]); show(z[0]); show(z[1]); return 0; }\n'
            write('h.c', src); h = sh(HOSTCC, '-w', '-O0', '-fwrapv', '-o', 'h', 'h.c'); self.assertEqual(h.returncode, 0, h.stderr)
            with self.subTest(seed=seed): self.run_c(src, sh('./h').stdout)
    def test_random(self):
        count = int(os.environ.get('SPCC_RANDOM', '150')); start = int(os.environ.get('SPCC_SEED', '0'))
        for seed in range(start, start + count):
            src = self.program(seed); write('h.c', src); h = sh(HOSTCC, '-w', '-O0', '-fwrapv', '-o', 'h', 'h.c'); self.assertEqual(h.returncode, 0, h.stderr)
            with self.subTest(seed=seed): self.run_c(src, sh('./h').stdout)

if __name__ == '__main__': unittest.main()
