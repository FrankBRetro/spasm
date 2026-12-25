# SpIDE tutorial

Eight small programs, one for each kind that *File > New project* offers. Each takes a few minutes. They are in C or BASIC, but nearly
everything works the same in both, so follow the ones that interest you, in any order. The first two explain the most.

| | Kind of program | Written in | You learn |
|---|---|---|---|
| [1. A times table](#1-a-times-table) | Text program | BASIC | the editor, running, errors |
| [2. Miles to kilometres](#2-miles-to-kilometres) | One form | C | drawing a window, the Inspector, events |
| [3. Notes](#3-notes) | Single document | C | documents, adding to the menu |
| [4. Many pads](#4-many-pads) | Several documents | BASIC | the same with more windows |
| [5. A board with an icon](#5-a-board-with-an-icon) | Window + background | BASIC | icons, *Insert action*, showing a form |
| [6. Today](#6-today) | Desk accessory | BASIC | an accessory |
| [7. A team of three](#7-a-team-of-three) | Text program | C, BASIC and assembler | languages that call one another |
| [8. GEM by hand](#8-gem-by-hand) | GEM by hand | C | the system's own calls |

[MANUAL.md](MANUAL.md) explains everything in full, [BASIC.md](BASIC.md) the BASIC. The pictures come from the project's simulator. The steps are
part of its tests (`tests/gui/ide/tut1.txt` to `tut8.txt`), so they work as they are written here.

**The same in all of them.** *File > New project* asks for a name and the kind of program. After Return it asks where to put the project: Return
again accepts the place, and SpIDE makes a folder there with the project's name. Control-T saves, builds and runs. Control-Q ends
SpIDE, and most of these programs too. On a machine with an 8 MHz processor a program with forms takes some minutes to build.

## 1. A times table

1. *File > New project*. Type `TABLE`, choose *Text program* and *BASIC*, and press Return twice.
2. The editor shows a program that is there already: `PRINT "Hello!"`. Press Control-T to see it run. A text program has the whole
   screen, or a console window under a multitasking system.
3. Now your own. Press Control-A to select everything, Delete, and type:

```basic
INPUT "Which table";n%
FOR i%=1 TO 10
PRINT i%;" times ";n%;" is ";i%*n%
NEXT i%
```

![The program](images/tut-table.png)

4. Control-T. Type `7` and Return:

```
Which table? 7
1 times 7 is 7
2 times 7 is 14
...
10 times 7 is 70
```

The last character of a name says what it holds: `n%` is a whole number, `n$` would be text, and `n` a number with a fraction.

**Make a mistake on purpose:** write `NEXT` as `NEXTT` and press Control-T. The *Output* window shows what is wrong. Double-click that line and the cursor is there.

**Try:** `FOR i%=1 TO 20`, or a second `INPUT` that asks how far to go.

## 2. Miles to kilometres

A window with a field, a button and an answer.

1. *File > New project*. Type `MILES`. *One form* and *C* are chosen already, so press Return twice. The form designer opens: the kinds of objects at the
   left, your window beside them.
2. Click *Label*, then in the window, near its top left corner. In the same way put an *Edit* below it, then a *Button*, then another *Label*.
3. Click the first label and press F10. The **Inspector** opens. It shows the properties of whatever is chosen in the form.
4. Click the line *Text* in it. The line below the list has the old text: press Esc to clear it, type `Miles:` and press Return.
5. Click the button in the form, press F10 to bring the Inspector to the front if it is behind, and change its *Text* to `Convert`. In the same way
   change the second label's to `?`.

![The Inspector](images/tut-inspector.png)

6. Double-click the button in the form. That makes the routine that is called when somebody clicks it, and puts the cursor inside. Type:

```c
    char b[40];
    double km = atof(ctl_text(&main_edit1)) * 1.609;
    sprintf(b, "%.1f km", km);
    ctl_set_text(&main_label2, b);
```

   `main` is the form's name and `edit1` the object's, so `main_edit1` is the field. *Name* in the Inspector gives it a better one.

7. Control-T. It stops:

![The message](images/tut-needs.png)

   `atof`, which turns text into a number, is described in a header that the file does not have yet. Double-click the message to
   go there, press Home for the top of the file, and add:

```c
#include <stdio.h>
#include <stdlib.h>
```

8. Control-T again. Type `26` and click *Convert*.

![The program](images/tut-miles.png)

**Try:** give the button *Default: yes* in the Inspector, and Return works too. Or choose the form at the top of the Inspector, double-click *Can be
sized*, and set *Across* of the field to *stretch*: then it grows with the window.

**In BASIC** the routine would be one line: `main_label2.text$=STR$(ROUND(VAL(main_edit1.text$)*1.609,1))+" km"`

## 3. Notes

A small text editor that opens and saves files. SpIDE writes most of it.

1. *File > New project*. Type `NOTES`, choose *Single document*, and press Return twice.
2. Control-T, before you change anything. Type a few lines, save them with Control-S, open them again with Control-O. Asking whether to save, the
   scroll bars and the file selector are all there. Control-Q ends it.
3. In `NOTES.C` you see the parts that are yours to change: `main_draw` draws the document, `main_key` gets what is typed, `main_load` and
   `main_save` read and write the file. `Data` is what every document keeps.
4. Now add something to the menu. *Project > Menu bar*, click the entry *Save as...* and change the fields: *Text* `Count lines`, *Shortcut* `^L`,
   *Routine* `count_lines`. Click **Add**, which puts a new entry below the one that is chosen (*Change* would change that one).

![The menu](images/tut-menu.png)

5. Click *Code...*. SpIDE makes the routine and goes there. Type:

```c
    FORM *d = doc_top();
    char b[40];
    if (!d) return;
    sprintf(b, "%ld lines", lines(d->data));
    app_say(b);
```

   `doc_top` gives the document in front, `lines` is a function further up in the file, and `app_say` shows a message.

6. Press Home and add `#include <stdio.h>` at the top. Then Control-T, type two lines and press Control-L.

![Two lines](images/tut-count.png)

**Try:** let the message also tell how many letters there are: `((Data *)d->data)->size`.

## 4. Many pads

1. *File > New project*. Type `PADS`, choose *Several documents* and *BASIC*, and press Return twice.
2. Control-T. Type something, press Control-N for a second window, and type something else there. The *Window* menu arranges them.

![Two documents](images/tut-pads.png)

3. Look at the start of `PADS.BAS`:

```basic
DOCUMENT line$(),count%
```

   `DOCUMENT` names the variables of which each window has its own. Everything else is as for one document: a routine works on the
   document that the event is about.

**Try:** in `PROCEDURE main_draw` put `COLOR RED` before the `FOR`. On a black and white screen use `STYLE 1` instead, for bold letters.

## 5. A board with an icon

Under a multitasking system each program can have a background of its own. This one has an icon that opens a note.

1. *File > New project*. Type `BOARD`, choose *Window + background* and *BASIC*, and press Return twice. There are two forms now: `MAIN.FRM`, a window,
   and `BACK.FRM`, the background.
2. In the window put a *Label*; drag to make it wide enough. Press Return for its properties, and Tab to go to *Text*. Press Esc to clear it, type `Buy some milk` and press Return.
3. Double-click `BACK.FRM` in the Project window. Click *Icon* and then somewhere on the background.
4. Now the icon should show the window. *Project > Events* lists what can happen to it: click *it is double-clicked*. You are in the new routine.
5. You need not know what to write. Press **Shift-Help** (*Edit > Insert action*):

![Insert action](images/tut-action.png)

   At the left is what the routine can do, at the right how it is written. *Show a form* is chosen already, and *For* names the form, `main`. Press Return:

```basic
PROCEDURE back_icon1_click
  main.show
RETURN
```

   In C the same action writes `form_show(&frm_main);`.

6. Control-T. Close the window, and double-click the icon to get it back.

![The board](images/tut-board.png)

**Try:** *File > New form* makes a second note, and another icon shows it. `examples/desktop` goes on from here, with drives, folders and a
trash can.

## 6. Today

1. *File > New project*. Type `TODAY`, choose *Desk accessory* and *BASIC*, and press Return twice.
2. Draw a wide *Label* at the top and put a *Button* below it. Press Return, and Tab to go to *Text*. Press Esc to clear it, type `Now` and press Return.
3. Double-click the button and type:

```basic
main_label1.text$=DATE$+"  "+TIME$
```

4. Control-T. To let you try it, SpIDE starts the accessory like a program.

![Today](images/tut-today.png)

5. To install it, copy `TODAY.ACC` to the top folder of the drive that you start from and restart. It is then in the first menu, whatever program is running.

## 7. A team of three

1. *File > New project*. Type `TEAM`, choose *Text program* and *Mixed: all of them*, and press Return twice.
2. Control-T. It prints:

```
Twice 4 is 8.
Hello Atari, twice 21 is 42.
```

3. Three files did that. Double-click them in the Project window:
   - `TEAM.C` is the main program. It calls the other two.
   - `ROUTINES.S` has `twice`, in assembler. C's `twice` is `_twice` there, its argument is at `4(sp)`, and the result goes back in `d0`.
   - `MORE.BAS` has `greeting$`, in BASIC. `EXPORT` makes it known to the others, and `DECLARE` tells it about `twice`.

**Try:** in `ROUTINES.S` add a second `add.l d0,d0` before `rts`. Both lines of the output change, because C and BASIC use the same routine.

With forms it goes even further: *Project > Events* has a choice of language, so the click of one button can be in BASIC and that of the next in assembler.

## 8. GEM by hand

For those who know GEM or want to: a window without the form library.

1. *File > New project*. Type `BYHAND`, choose *GEM by hand*, and press Return twice.
2. Control-T, and click in the window a few times.

![GEM by hand](images/tut-byhand.png)

3. `BYHAND.C` is the whole program, 60 lines: `main` opens the window and waits for events with `evnt_multi`, `redraw` goes through the rectangle list,
   and `draw` draws with the VDI. In the other kinds of program the library does all that for you.

**Try:** in `draw` add `v_gtext(vdi, work->x + 16, work->y + 64, "Hello");`

You can also mix the two. A program with forms may call the AES and VDI itself wherever it needs to; see *Drawing* in the manual.

## And then

- The Help key on a word in the editor, or *Help > Look up*, explains the library's functions. Shift-Help shows what a routine can do.
- `examples` has a calculator, a clock, a calendar and a desktop to read and change.
- When a program does not do what you expect, *Build > Debug* runs it step by step: see [the debugger](MANUAL.md#7-the-debugger).
