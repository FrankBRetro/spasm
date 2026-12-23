OPTION EXPLICIT
GLOBAL k|,a%,b%,x,s$,t$,w&,f!,m,i,n%
' every kind of statement
DIM a%(5),n$(3),g(2,3)
FOR a%=0 TO 5
  a%(a%)=a%*a%
NEXT a%
PRINT a%(5);" ";a%(0)
n$(1)="one"
n$(2)="t"+"wo"
n$(1)+="!"
a%(2)+=10
PRINT n$(1);n$(2);n$(3);a%(2)
g(2,3)=1.5
g(0,1)=g(2,3)*2
PRINT g(0,1);" ";g(1,1)
k|=0
n%=0
FOR k|=0 TO 255
  INC n%
NEXT k|
PRINT n%;" ";k|
FOR x=0 TO 1 STEP 0.25
  PRINT x;" ";
NEXT x
PRINT
b%=-2
FOR a%=5 TO 0 STEP b%
  PRINT a%''
NEXT a%
WHILE a%<3
  ADD a%,2
WEND
REPEAT
  DEC a%
  EXIT IF a%=-10
UNTIL a%<=0
PRINT a%
DO
  INC a%
  IF a%=3
    PRINT "three"
  ELSE IF a%=4 OR a%=5
    PRINT "four or five"
  ELSE
    PRINT "other"
  ENDIF
LOOP UNTIL a%>5
s$="pear"
SELECT s$
CASE "apple","orange"
  PRINT "no"
CASE "p" TO "q"
  PRINT "p-word"
DEFAULT
  PRINT "?"
ENDSELECT
SELECT a%*2
CASE 1 TO 5
  PRINT "low"
CASE 12
  PRINT "twelve"
ENDSELECT
f!=3>2
PRINT f!;" ";NOT f!;" ";TRUE AND 6;" ";5 XOR 1
PRINT 17 DIV 5;" ";17 MOD 5;" ";2^10;" ";-2^2;" ";7\2
PRINT LEFT$("hello",2);"|";RIGHT$("hello",3);"|";MID$("hello",2,3);"|";MID$("hello",4);"|";UPPER$("abc")
PRINT INSTR("hello","l");" ";INSTR("hello","l",4);" ";ASC("A");" ";CHR$(66);" ";VAL("12.5x")
PRINT STR$(5,4);STR$(3.14159,8,2);" ";HEX$(255);" ";BIN$(5,8);" ";STRING$(3,"ab");SPACE$(2);"|"
PRINT INT(-1.5);" ";FIX(-1.5);" ";ABS(-3);" ";SGN(-2.5);" ";MAX(1,5,3);" ";MIN(2,1.5);" ";ROUND(2.567,1)
PRINT USING "###.## DM",12.345
READ a%,s$,x
PRINT a%;s$;x
RESTORE more
READ s$
PRINT s$
DATA 5,"a, b",2.5
more:
DATA last one
SWAP a%,b%
PRINT a%;" ";b%
t$="x"
swapper(t$,a%)
PRINT t$;a%
PRINT @fact(10);" ";@fact(20)
PRINT TRIM$("  a b ");"|";MIRROR$("abc");"|";ODD(3);EVEN(3)
IF s$>"a" AND LEN(s$)>3 THEN
  PRINT "ok"
ENDIF
PRINT 1/3;" ";1E20;" ";1.5E-7;" ";100000*3;" ";&HFF;" ";%101
GOTO done
PRINT "never"
done:
fillit(a%())
PRINT a%(0);a%(5)
ARRAYFILL a%(),7
PRINT a%(3)
PRINT "a","b","c"
PRINT "x";TAB(10);"y"
END
PROCEDURE swapper(VAR p$,q%)
  p$=p$+p$+"!"
  MUL q%,2
RETURN
PROCEDURE fillit(VAR z%())
  LOCAL i%
  FOR i%=0 TO 5
    z%(i%)=i%
  NEXT i%
RETURN
FUNCTION fact(n)
  IF n<2
    RETURN 1
  ENDIF
  RETURN n*@fact(n-1)
ENDFUNC
