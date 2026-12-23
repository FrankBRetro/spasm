# BASIC in spcc

spcc compiles files whose names end in `.BAS`. The language is in the style of GFA-BASIC 3: structured, no line numbers, one statement on a line. It was written from what is published about that language and is not a copy of it, so programs may need changes; the differences are at the end.

    bin/spcc -Llib -o GUESS.S examples/basic/GUESS.BAS
    bin/spasm -Ftos -o GUESS.TOS GUESS.S

In SpIDE, add a `.BAS` file to a project without forms. `spcc -c FILE.BAS` prints the C that the program is turned into.

## Variables

The last character of a name says what it holds. Variables need no declaration and start as 0 or empty text.

| Name | Holds |
|---|---|
| `s$` | text of any length |
| `n%` | a whole number, 32 bits |
| `n&` | a whole number, -32768 to 32767 |
| `n\|` | a whole number, 0 to 255 |
| `f!` | TRUE (-1) or FALSE (0) |
| `x#` or `x` | a number with a fraction (64 bits) |

`DEFINT "a-z"` makes names without such a character whole numbers, which are much faster; `DEFWRD DEFBYT DEFBIT DEFSTR DEFFLT` do the same for the other types. `DIM a%(10)` gives the elements 0 to 10; there can be up to 4 indexes. `ERASE a%()` removes an array, `ARRAYFILL a%(),5` fills it.

All variables belong to the whole program, except parameters and those named in `LOCAL a%,b$` in a procedure. With `OPTION EXPLICIT` every variable has to be named in `GLOBAL` or `LOCAL`. Without it, a variable that is used but never set gets a warning.

## Statements

    IF a%>5 ... ELSE IF ... ELSE ... ENDIF          SELECT a% ... CASE 1,3 ... CASE 5 TO 9 ... DEFAULT ... ENDSELECT
    FOR i%=1 TO 10 STEP 2 ... NEXT i%               FOR i%=10 DOWNTO 1 ... NEXT i%
    WHILE a%<5 ... WEND                             REPEAT ... UNTIL a%=5
    DO ... LOOP                                     DO WHILE / DO UNTIL / LOOP WHILE / LOOP UNTIL
    EXIT IF a%=0                                    GOTO label ... label:

    PROCEDURE show(a$,VAR n%) ... RETURN            called as  show("x",count%)  or  GOSUB show("x",count%)
    FUNCTION area(w,h) ... RETURN w*h ... ENDFUNC   called as  @area(2,3)  or  area(2,3)

`VAR` parameters change the caller's variable; arrays are passed that way: `VAR a%()`. The main program comes first, the procedures after it.

- Variables: `=  +=  -=  *=  /=  INC  DEC  ADD  SUB  MUL  DIV  SWAP`
- Screen and keyboard: `PRINT` (`;` joins, `,` goes to the next column, `'` is a space), `PRINT AT(x,y);`, `TAB(n)`, `PRINT USING "###.##",x`, `CLS`, `LOCATE x,y`, `INPUT "Name";a$`, `LINE INPUT a$`, `PAUSE n` (fiftieths of a second)
- Files: `OPEN "I",#1,"NAME"` (also `"O"`, `"A"`, `"U"`), `CLOSE #1`, `PRINT #1`, `INPUT #1`, `LINE INPUT #1`, `KILL`
- Data: `DATA`, `READ`, `RESTORE label`
- Others: `RANDOMIZE`, `END`, `QUIT n`, `ERROR "text"`
- Comments: `' ...`, `REM ...`, and `! ...` after a statement, with a space before the `!`

## Functions

- Text: `LEN LEFT$ RIGHT$ MID$ INSTR RINSTR CHR$ ASC STR$ VAL UPPER$ LOWER$ TRIM$ SPACE$ STRING$ MIRROR$ HEX$ BIN$ OCT$`
- Numbers: `ABS SGN INT FIX TRUNC FRAC ROUND CINT MAX MIN EVEN ODD SQR SIN COS TAN ATN ASIN ACOS EXP LOG LOG10 DEG RAD RND RANDOM PI TRUE FALSE`
- System: `INKEY$ INPUT$ INP EOF LOF EXIST TIMER TIME$ DATE$ FRE`

Operators, the strongest first: `^`, `-` (sign), `* /`, `DIV \ MOD`, `+ -`, `= <> < <= > >=`, `NOT`, `AND`, `OR XOR EQV IMP`. `/` always gives a number with a fraction, `DIV` a whole one. Numbers can be written `&HFF`, `$FF` or `%1010`.

## When something goes wrong

A running program stops with a message and the line number for an index outside its array, a division by zero, a missing file and the like. `OPTION CHECK OFF` leaves out the checks of indexes and divisors, which makes loops over arrays faster. Whole numbers that grow beyond their limits are not noticed.

## Differences from GFA-BASIC that matter

- `LOCAL` variables can't be seen by the procedures that are called from there.
- `AND` is stronger than `OR` and `XOR`.
- There is no `ON ERROR`, `DEFFN`, `FIELD`, `INLINE`, `PEEK` or `POKE`, and no graphics, windows or alerts yet.
- `+=` and its like, `EXIST()`, `OPTION EXPLICIT`, `OPTION CHECK` and calling a function without `@` are accepted whether or not a GFA version has them.
