# The SpIDE manual

SpIDE is a development environment for the Atari ST, STE, TT and Falcon. You draw a program's windows and dialogs, write
what they do in C or assembler, and build, run and debug the program without leaving it. It works under plain TOS and,
better, under MultiTOS.

![The widget demo, built by SpIDE](images/widgets.png)

*The widget demo that comes with SpIDE, running under MultiTOS.*

**Contents**

1. [Installing](#1-installing)
2. [A first program](#2-a-first-program)
3. [Projects](#3-projects)
4. [The form designer](#4-the-form-designer)
5. [The editor](#5-the-editor)
6. [Building and running](#6-building-and-running)
7. [The debugger](#7-the-debugger)
8. [Programming with forms](#8-programming-with-forms)
9. [Scripts: the STREX port](#9-scripts-the-strex-port)
10. [Without SpIDE: the command line](#10-without-spide-the-command-line)
11. [Known limits](#11-known-limits)

*About the pictures: those of dialogs, the widget demo, the editor and the build were taken by FCap under MultiTOS in the
Hatari emulator. Those marked "simulated" come from the project's own test simulator, which draws title bars and scroll
arrows a little differently.*

## 1. Installing

SpIDE needs 80 columns (ST medium or high resolution, or better) and about 1.5 MB of free memory to build a program with
forms.

**On an Atari:** copy the `atari` folder to the hard disk, under any name. These belong together:

| | |
|---|---|
| `SPIDE.PRG` | SpIDE itself |
| `SPCC.TTP` | the C compiler |
| `SPASM.TTP` | the assembler |
| `LIB` | the library and its headers |
| `SPIDE.TXT` | a short help text, which the Help key shows |

Start `SPIDE.PRG` from that folder: it looks for the other files in the current one.

**On a Hatari drive, from a Mac:**

    scripts/install-spide.command [DRIVE]          DRIVE: the folder that is C:
    scripts/run-spide.command [mono|rgb] [DRIVE]

The first puts SpIDE in `C:\APPS\SPIDE`, with the widget demo in `WIDGETS`. Run it again to update: your projects are left
alone. The second starts Hatari with that drive. Their first lines list the settings.

## 2. A first program

It asks for a name and greets it.

**1. Make a project.** Choose *File > New project*, type `HELLO` and press Return.

![New project](images/new-project.png)

Return again accepts the folder. The form designer opens with an empty window.

**2. Draw the window.** Click *Edit* in the toolbox, then click in the form: a text field appears. Click *Button*, then
draw a button below it. Click *Label* and draw a wide label below that; the greeting has to fit in it.

**3. Name the button.** Click it and press Return for its properties. Change *Text* to `Greet` and press Return.

![The form designer (simulated)](images/designer.png)

*The form so far (simulated).*

**4. Say what it does.** Double-click the button. SpIDE adds a routine for it to `HELLO.C` and puts the cursor inside.
Type:

```c
    char b[80];
    sprintf(b, "Hello, %s!", ctl_text(&main_edit1));
    ctl_set_text(&main_label1, b);
```

`sprintf` needs its header: go to the top with the Home key and add `#include <stdio.h>` as the first line.

![The routine (simulated)](images/code.png)

*The routine (simulated).*

**5. Run it.** Press Control-T. SpIDE saves everything, compiles, assembles and starts the program.

![The program (simulated)](images/hello.png)

*Type a name and click Greet (simulated).*

## 3. Projects

A project is a `.PRJ` file and the files it names, normally all in one folder. Both `.PRJ` and `.FRM` (form) files are
plain text.

*File > New project* asks for:

- **Name**: up to 8 letters and digits, starting with a letter.
- **Written in**: assembler, C, or both.
- **GEM forms**: off for a program that writes to the text screen.
- **Runs on**: the least the program needs. *Every Atari* is plain 68000 code. The others are faster, but refuse to start
  on a lesser machine, with a message. `float` and `double` work with all four.
- **Multitasking**: dialogs, alerts and file selectors are ordinary windows, so other programs carry on beside them.

*Project > Settings* changes the language, the processor and *Multitasking* later. It also has the text of the About box, and
a routine to call *at start* instead of opening the first form.

The **Project window** lists the files; double-click one to open it. *Project > Add file* and *Remove file* change the list.
Removing leaves the file on the disk.

File selectors look like this when SpIDE runs under a multitasking system. The sign at the left marks folders.

![The file selector](images/file-selector.png)

Under plain TOS SpIDE uses the system's own file selector and alerts.

### The menu bar

*Project > Menu bar* edits your program's menu.

![The menu editor (simulated)](images/menu-editor.png)

*(simulated)*

Choose *Title*, *Entry* or *Line*, fill in the text and click *Add*. An entry can have a shortcut, such as `^O` for
Control-O, and names the routine it calls. When you press OK, SpIDE adds the routines that do not exist yet. `app_quit` is
built in and ends the program.

## 4. The form designer

| | |
|---|---|
| Toolbox | choose an object, then click or draw in the form |
| Drag an object | moves it |
| Drag its lower right corner | sizes it |
| Double-click it | opens the routine for its main event |
| Return | its properties |
| Arrows, Tab | the next object; Control with an arrow moves it |
| Delete, Control-C, X, V, Undo | as in the editor |
| Esc | chooses the form itself; then Return gives the form's properties |

Positions snap to a grid of 8. Sizes are for a letter of 8 x 16 and follow the system's font: a bigger font gives a bigger
form.

### Properties

![Properties of a button (simulated)](images/properties.png)

*(simulated)*

- **Name**: how the program knows it. Object `button1` of form `main` is `main_button1` in C and `_main_button1` in
  assembler.
- **Text**: what it shows. In a list, combo box or tabs, `|` starts a new line.
- **Routines**: what is called for each event. Double-clicking the object fills in the main one.
- **Default**: Return presses this button. **Cancel**: Undo presses it, and closes the form. **Closes form** speaks for
  itself.
- **Max.**: the most letters in a text field; in a combo box, anything above 0 lets the user type in it.
- **Page**: which page of the tabs it is on, from 1; 0 means all of them.

### The objects

| Object | Main event | Its text | Its value |
|---|---|---|---|
| Button | Click | the caption | |
| Check, Radio | Click | the caption | 0 or 1 |
| Label | Click | what it shows | |
| Edit | Change | what is typed | |
| Box | | the title | |
| List | Change; Click is a double-click | the lines | the chosen line from 0, or -1 |
| Canvas | Draw | | |
| Combo | Change | the choices | the chosen line, or -1 |
| Spin box, Slider | Change | lowest, highest and step: `0 100 5` | the number |
| Progress | | the same | the number |
| Tabs | Change | the pages | the page from 0 |

The radio buttons inside one box belong together: choosing one turns the others off.

To work on a page of the tabs, click it in the designer. What you draw there belongs to that page.

![The second page of the tabs](images/widgets-page2.png)

*The demo again: the second page, with a ticked check box.*

### Windows and dialogs

A form is a window or a dialog; *Project > New form* asks which. The form's properties add:

- **Modal**: while it is open, the program's other windows do not answer. Without it, it is a window beside the others.
- **Open**, **Close**, **Key**, **Done**: routines for the whole form. *Done* is called after it has closed.

![A dialog beside its window](images/dialog.png)

*A dialog that is not modal: the window behind it still works.*

## 5. The editor

![The editor](images/editor.png)

*The project's files at the left, the editor, and the output below. The star in the title means unsaved changes.*

| Key | |
|---|---|
| Control-arrow | a word |
| Shift-arrow | start or end of the line; a page up or down |
| Home, Shift-Home | start and end of the text |
| Shift-click, drag | mark text |
| Shift-Delete | deletes the line |
| Undo | up to 40 steps |
| Control-C, X, V, A | copy, cut, paste, mark everything |
| Control-F, G, R | find, find the next, replace |
| Control-L | go to a line |
| Control-J | go to where the name at the cursor is declared |
| Control-Y | list every place that declares or uses it |
| Control-S, W, U | save, next window, close the window |

Control-J and Control-Y know C, assembler, headers and forms. The list from Control-Y goes to the output window;
double-click a line to go there. With 4 colours or more, comments, strings, words of the language, directives and numbers
have their own colours; *Window > Syntax colours* turns that off.

Copy and paste use the GEM clipboard, so text can go to and from other programs.

## 6. Building and running

| | |
|---|---|
| Control-B | builds |
| Control-T | builds and runs |
| Control-D | builds for the debugger and runs |

All three save every file first. The output window shows what the compiler and the assembler say. Double-click an error to go
to its line.

![Building in the background](images/building.png)

*Under MultiTOS the build runs in the background, and you can go on working.*

The first form with real code takes patience on a small machine. The widget demo took two minutes on an emulated STE at 32
MHz; at 8 MHz expect about eight (estimated). On a Mac the same project takes a moment: see
[the command line](#10-without-spide-the-command-line).

## 7. The debugger

Click in the margin at the left of a line, or press Control-P, to set a breakpoint; a `*` marks it. Then press Control-D.
When the program reaches the line, it stops and the debugger opens.

![The debugger (simulated)](images/debugger.png)

*Stopped at line 7, after looking at the variable `main_info` (simulated).*

From the top: why it stopped, the registers, the source, memory, and the answer to the last command.

| Button | |
|---|---|
| Step | to the next line, into calls |
| Over | to the next line, over calls |
| Go on | to the next breakpoint |
| Quit | ends the program |

Or type a command and press Return:

| Command | |
|---|---|
| `b 12`, `b name` | a breakpoint on a line or a routine, on or off |
| `v name` | a variable's value |
| `m name`, `m 1F000` | memory there |
| `i` | one machine instruction |
| `f` | the FPU's registers |

Local and static variables have no names here; look for them in the registers. The debugger also opens if the program crashes
in its own code. It is part of the debug build, so other programs carry on while yours stands still.

## 8. Programming with forms

`LIB\FORM.H` is the full reference. A routine for an event always looks like this:

```c
void main_button1_click(FORM *f, CONTROL *c)
```

`f` is the form, `c` the object. SpIDE writes `FORMS.H` at each build, with a name for every form (`frm_main`), object
(`main_button1`) and menu entry (`menu_show_ask`).

### Objects

| | |
|---|---|
| `ctl_text(c)`, `ctl_set_text(c, s)` | the text |
| `ctl_value(c)`, `ctl_set(c, n)` | the value from the table above |
| `ctl_line(c, buf, size)` | the chosen line of a list or combo box |
| `ctl_range(c, low, high, step)` | for a spin box, slider or progress bar |
| `ctl_enable(c, on)`, `ctl_hide(c, hide)` | |
| `ctl_focus(c)`, `ctl_redraw(c)` | |

### Forms, alerts and files

```c
form_show(&frm_ask);                                    /* opens it and goes on */
if (form_modal(&frm_ask)) ...                           /* waits; 0 is Cancel */

if (app_alert(1, "[2][Delete it?][Yes|No]") == 1) ...

char path[130] = "C:\\";
if (file_pick(path, "Open", "*.TXT")) ...               /* waits for the choice */
file_ask("C:\\", "Open", "*.TXT", opened);              /* goes on; calls opened(path), NULL for Cancel */
```

After a form has closed, `f->result` is 0 for Cancel, or else the number of the button.

### Long work

Call `app_poll()` often. It redraws windows and handles events, and returns 0 when the program is to end:

```c
for (i = 0; i < 1000; i++) { work(i); ctl_set(&main_done, i / 10); if (!app_poll()) return; }
```

### Drawing

A canvas calls its *Draw* routine whenever some of it has to be drawn; SpIDE has already clipped to the visible part. Use the
VDI with the handle `app_vdi`:

```c
void area_draw(FORM *f, CONTROL *c)
{
    GRECT r; ctl_rect(c, &r);
    vsf_interior(app_vdi, 1); vsf_color(app_vdi, 1);
    v_ellipse(app_vdi, r.x + r.w / 2, r.y + r.h / 2, r.w / 3, r.h / 3);
}
```

`app_text` writes in the system's font and `app_text_width` measures it. In the canvas's *Click* routine, `f->mx` and `f->my`
are the place inside it.

### Assembler

A C name has an underscore in front in assembler. Arguments are on the stack as longs, the result is in d0, and d3-d7 and
a2-a6 must be kept:

```
; int half(int n)
        section text
_half:  move.l  4(sp),d0
        asr.l   #1,d0
        rts
```

An event's routine gets `f` at `4(sp)` and `c` at `8(sp)`.

### The C compiler

It is C99 without bit-fields, variable-length arrays and designated initialisers. `int` is 32 bits. The calls of GEM and TOS
are in `LIB\GEM.H` and `LIB\TOS.H`.

## 9. Scripts: the STREX port

STREX is a REXX interpreter for the Atari. Under a multitasking system, with its `REXXD.PRG` running, a script can drive
SpIDE and the programs made with it.

```rexx
/* MAKE.REX - builds a project in SpIDE and starts it */
parse arg project .
options results
options failat 30
address 'SPIDE.1'
'OPEN' project
if rc = 0 then 'BUILD'
if rc > 0 then do
    'OUTPUT'
    say result
    exit 10
end
'RUN'
```

`RC` is 0 if all went well, 10 if the command failed, 20 if there is no such command. `ERROR` then tells why.

**SpIDE's own commands**

| | |
|---|---|
| `OPEN file` | a project or any other file, with its full path |
| `BUILD` | answers when it is done; RC 10 if there were errors |
| `BUILD NOWAIT`, `STATUS` | answers at once; then ask: `COMPILING`, `ASSEMBLING`, `DONE` or `FAILED` |
| `BUILD DEBUG` | for the debugger |
| `RUN` | starts what was built |
| `OUTPUT` | the output window's text |
| `PROJECT`, `WINDOWS` | the open project; the open windows |
| `SAVE` | everything |
| `TEXT`, `LINE n`, `CURSOR` | of the editor in front |
| `GOTO n`, `BREAK n` | the cursor there; a breakpoint on or off |
| `HOME folder` | where SpIDE finds its tools |

**Every program with a port**

| | |
|---|---|
| `FORMS`, `CONTROLS` | the open forms; the objects of the one in front, with their state |
| `GET object` | its text, number or chosen line |
| `SET object value` | as if the user had done it |
| `CLICK object` | by name or by the text on it |
| `KEY name`, `TYPE text` | `KEY Return`, `KEY ^S`, `KEY Shift-Up` |
| `MENU entry` | by its text |
| `VERSION`, `ERROR`, `QUIT` | |

Your own program gets a port with one call, in the first form's *Open* routine:

```c
#include <strex.h>
void main_opened(FORM *f, CONTROL *c) { strex_open("MYPROG", NULL); }
```

Scripts find it as `MYPROG.1`. Without a multitasking system the call does nothing. `LIB\STREX.H` explains how to add
commands of your own.

That makes a program testable. `SPTEST.REX`, which the install script puts in SpIDE's `TEST` folder, tests SpIDE and the
widget demo this way, and logs what it finds:

![SpIDE and the widget demo, driven by a script](images/two-programs.png)

*In the middle of the test: a dialog of SpIDE in front of the widget demo.*

## 10. Without SpIDE: the command line

`make` builds the same tools for a Mac or Linux in `bin`. Any SpIDE project can be built there:

    make project PRJ=dir/NAME.PRJ             the program appears beside the project
    make project PRJ=dir/NAME.PRJ DEBUG=1     for the debugger

Or use the tools by themselves:

    spasm -Ftos -o HELLO.TOS hello.s
    spcc -Llib -o build.s prog.c more.s && spasm -align -Ftos -o PROG.TOS build.s

`spasm` takes the options and source syntax of `vasmm68k_mot`; `spasm -h` lists them. `spcc` turns C files into one assembler
file, together with the parts of the library that they use; `.s` files are included. `-m68030`, `-m68030 -m68882` and
`-m68040` choose another processor. The README has the details.

## 11. Known limits

- **What has been tried where.** Everything runs in the project's own simulator. Under MultiTOS in Hatari (STE, TOS 2.06,
  monochrome, 14 MB), SpIDE's test script passed: dialogs, alerts, file selectors, the editor, a background build and the
  widget demo. **The debugger, bigger system fonts, the colour screen and real hardware are still to be tried.**
- **Memory.** MultiTOS with 4 MB did not start in our tests, before SpIDE came into play, so SpIDE has not been tried there
  yet.
- A project has room for 40 files, a form for 60 objects.
- An open menu or combo box list holds the screen while it is down, as menus always do.

## Licence

SpIDE, spasm, spcc and this manual are under the [MIT licence](../LICENSE), (c) 2026 Francis C Bullen. The programs you make
with them are yours.
