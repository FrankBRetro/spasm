# BASIC in spcc

spcc compiles files whose names end in `.BAS`. The language is in the style of GFA-BASIC 3: structured, no line numbers, one statement on a line. It was written from what is published about that language and is not a copy of it, so programs may need changes; the differences are at the end.

    bin/spcc -Llib -o GUESS.S examples/basic/GUESS.BAS
    bin/spasm -Ftos -o GUESS.TOS GUESS.S

In SpIDE choose *BASIC* under *Written in* when you make a new project, with any kind of program. `spcc -c FILE.BAS` prints the C that the program is turned into.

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

`INSERT a%(i%)=5` puts a new element in front of the one with that index: it and those after it move one up, and the last one is lost. `DELETE a%(i%)` takes one out, and the last one becomes 0 or empty. Both are for arrays with one index, and much faster than a loop.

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

- Variables: `=  +=  -=  *=  /=  INC  DEC  ADD  SUB  MUL  DIV  SWAP  INSERT  DELETE`
- Screen and keyboard: `PRINT` (`;` joins, `,` goes to the next column, `'` is a space), `PRINT AT(x,y);`, `TAB(n)`, `PRINT USING "###.##",x`, `CLS`, `LOCATE x,y`, `INPUT "Name";a$`, `LINE INPUT a$`, `PAUSE n` (fiftieths of a second)
- Files: `OPEN "I",#1,"NAME"` (also `"O"`, `"A"`, `"U"`), `CLOSE #1`, `PRINT #1`, `INPUT #1`, `LINE INPUT #1`, `KILL`
- Data: `DATA`, `READ`, `RESTORE label`
- Whole files: `WRITEFILE "NAME",a$`; the function `READFILE$("NAME")` gives the text back
- Settings, kept beside the program: `SETTING "name",a$`; the function `SETTING$("name","otherwise")`
- Others: `RANDOMIZE`, `END`, `QUIT n`, `ERROR "text"`
- Comments: `' ...`, `REM ...`, and `! ...` after a statement, with a space before the `!`

## Functions

- Text: `LEN LEFT$ RIGHT$ MID$ INSTR RINSTR CHR$ ASC STR$ VAL UPPER$ LOWER$ TRIM$ SPACE$ STRING$ MIRROR$ HEX$ BIN$ OCT$`
- Numbers: `ABS SGN INT FIX TRUNC FRAC ROUND CINT MAX MIN EVEN ODD SQR SIN COS TAN ATN ASIN ACOS EXP LOG LOG10 DEG RAD RND RANDOM PI TRUE FALSE`
- System: `INKEY$ INPUT$ INP EOF LOF EXIST TIMER TIME$ DATE$ FRE`

Operators, the strongest first: `^`, `-` (sign), `* /`, `DIV \ MOD`, `+ -`, `= <> < <= > >=`, `NOT`, `AND`, `OR XOR EQV IMP`. `/` always gives a number with a fraction, `DIV` a whole one. Numbers can be written `&HFF`, `$FF` or `%1010`.

## Programs with forms

You draw the forms in SpIDE. Double-clicking an object writes the empty `PROCEDURE` that is called when the object is used. The code before the first `PROCEDURE`, if there is any, runs once at the start.

```basic
PROCEDURE main_button1_click
  IF main_edit1.text$=""
    ALERT 1,"Please type a name.",1," OK "
  ELSE
    main_label1.text$="Hello, "+main_edit1.text$+"!"
  ENDIF
RETURN
```

| Objects are called FORM_NAME | |
|---|---|
| `.text$` | the text |
| `.value%` | ticked or not, the chosen line (from 0; -1 for none), the number of a slider or spin box, which picture of an image |
| `.line$` | the text of the chosen line |
| `.enabled!`, `.visible!` | TRUE or FALSE |
| `.x%`, `.y%`, `.width%`, `.height%` | its place and size, as in the designer; changing them moves it |
| `.tag%` | your number for it, from the properties |
| `.focus`, `.redraw`, `.range low,high,step` | |
| `ME` | the object the event is about: `ME.text$` |

| Forms | |
|---|---|
| `ask.show` | opens the form and carries on |
| `IF ask.ask` | opens it and waits: the number of the button, 0 for Cancel |
| `ask.close`, `ask.redraw`, `ask.title$="..."` | |

- `ALERT picture,"text",button,"Yes|No",k%`: picture 0 none, 1 !, 2 ?, 3 stop; `k%` gets the number of the chosen button. Long text is folded.
- `SAY "text"` shows a message, `IF YES("Really?")` asks a question, `a$=ASKTEXT$("Your name?","suggestion")` asks for a line of text (empty after Cancel).
- `EVERY 1000,tick` calls the procedure `tick` about once a second; `EVERY 0` stops it.
- `TILE` and `CASCADE` arrange the windows. `APPVERSION$` is the version from the project's settings.
- A Preferences form keeps its contents: `VAL(SETTING$("prefs.sound","1"))`, `SETTING$("prefs.name","")`.
- `FILESELECT #"Title","C:\*.TXT","",f$`: `f$` is empty after Cancel.
- `PRINT` and `INPUT` need the text screen and work only with files here.

### Drawing

These belong in the Draw procedure of a canvas or document. 0,0 is its top left corner; scrolling and other windows are taken care of. To change the picture, change your variables and call `.redraw`, or `REDRAW` in a document.

- `COLOR RED` (`WHITE BLACK RED GREEN BLUE CYAN YELLOW MAGENTA LIGHT_GREY DARK_GREY`), `LINEWIDTH n`, `PATTERN n` (0 solid, 1 to 8 grey), `STYLE n` (1 bold, 2 light, 4 italic, 8 underlined), `FONT 0` or `FONT 1` (fixed width)
- `PLOT x,y`, `LINE x0,y0,x1,y1`, `BOX x0,y0,x1,y1`, `CIRCLE x,y,r`, `ELLIPSE x,y,rx,ry`; filled: `PBOX PCIRCLE PELLIPSE`
- `TEXT x,y,a$` (x,y is the top left corner), `INVERT x,y,w,h`; `TEXTWIDTH(a$)`, `TEXTHEIGHT`
- `AREAX AREAY AREAW AREAH`: the part that is needed now
- In a window's Resize, Front and Iconify procedures: `WINWIDTH` and `WINHEIGHT` (the room inside, in pixels), `WINFRONT`, `WINICON`
- In a Click procedure: `MOUSEX`, `MOUSEY`, `CLICKS`, and `WHILE DRAGGING ... WEND` until the button is let go

### Documents

`DOCUMENT` names the variables of which every open document has its own. Which document is meant is always clear: it is the one the event is about.

```basic
DOCUMENT line$(),count%
```

The form's routines are *Open* (a new, empty document: `DIM` the arrays here), *Load* and *Save* (the file is `DOCPATH$`), *Draw*, *Click* and *Key*. The memory is given back when the document is closed.

- `DOCSIZE w,h`: how big the document is, in pixels; `DOCSTEP w,h`: how far an arrow scrolls
- `CHANGED`: there is something to save
- `REDRAW x,y,w,h` or just `REDRAW`; `DOCSHOW x,y,w,h` scrolls until that can be seen
- `KEY$`, `KEYCODE`; `KEYUSED` says that the key was yours. Otherwise the arrows scroll
- `DOCERROR "why"` in Load and Save

*Several documents* or *Single document* in *New project* makes a complete example.

### Together with C and assembler

```basic
DECLARE FUNCTION half%(n%)
DECLARE PROCEDURE beep
```

`EXPORT` offers a routine of the BASIC file to the others. Its types have to be written out:

```basic
EXPORT FUNCTION greeting$(name$,n%)
  RETURN "Hello "+name$+STR$(n%)
ENDFUNC
```

C finds it in `EXPORTS.H` (which `FORMS.H` includes), assembler as `_greeting`. The callbacks of a form can each be written in any of the languages; see the manual.

The other language sees 32-bit numbers, `double` for fractions, and text as `const char *`. Text that BASIC returns is good for the next three calls of the same function: copy it if you keep it. A program can have one BASIC file and as many others as you like.

## When something goes wrong

A running program stops with a message (an alert, if it has forms) and the line number for an index outside its array, a division by zero, a missing file and the like. `OPTION CHECK OFF` leaves out the checks of indexes and divisors, which makes loops over arrays faster. Whole numbers that grow beyond their limits are not noticed.

## Differences from GFA-BASIC that matter

- `LOCAL` variables can't be seen by the procedures that are called from there.
- `AND` is stronger than `OR` and `XOR`.
- There is no `ON ERROR`, `DEFFN`, `FIELD`, `INLINE`, `PEEK` or `POKE`. GFA's own window, menu and dialog commands are replaced by the forms above, and there are no drawing commands for programs without forms.
- `TEXT` counts from the top of the letters, not from their baseline.
- `+=` and its like, `EXIST()`, `OPTION EXPLICIT`, `OPTION CHECK` and calling a function without `@` are accepted whether or not a GFA version has them.
