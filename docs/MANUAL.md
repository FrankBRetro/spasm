# The SpIDE manual

SpIDE is a development environment for the Atari ST, STE, TT and Falcon. You draw a program's windows and dialogs, write
what they do in C or assembler, and build, run and debug the program without leaving it. It works under plain TOS and,
better, under MultiTOS.

![The widget demo, built by SpIDE](images/widgets.png)

*The widget demo that comes with SpIDE, running under MultiTOS.*

New to it? The [tutorial](TUTORIAL.md) makes a small program of every kind, step by step. This manual explains the rest.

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
11. [Programs for PC GEM](#11-programs-for-pc-gem)
12. [Known limits](#12-known-limits)

*About the pictures: those of dialogs, the widget demo, the editor and the build were taken by FCap under MultiTOS in the
Hatari emulator. Those marked "simulated" come from the project's own test simulator, which draws title bars and scroll
arrows a little differently.*

## 1. Installing

SpIDE needs 80 columns (ST medium or high resolution, or better) and about 2 MB of free memory (2.6 MB with a background, 3 MB for `examples/desktop`) to build a program with
forms.

**On an Atari:** copy the `atari` folder to the hard disk, under any name. These belong together:

| | |
|---|---|
| `SPIDE.PRG` | SpIDE itself |
| `SPCC.TTP` | the C compiler |
| `SPASM.TTP` | the assembler |
| `LIB` | the library and its headers |
| `SPIDE.TXT` | a short help text, which the Help key shows |

Start `SPIDE.PRG` from that folder: it looks for the other files in the current one. A project or source files dropped on its icon are opened.

**On a Hatari drive, from a Mac:**

    scripts/install-spide.command [DRIVE]          DRIVE: the folder that is C:
    scripts/run-spide.command [mono|rgb] [DRIVE]

The first puts SpIDE in `C:\APPS\SPIDE`, with the widget demo in `WIDGETS`. Run it again to update: your projects are left
alone. The second starts Hatari with that drive. Their first lines list the settings.

## 2. A first program

It asks for a name and greets it.

**1. Make a project.** Choose *File > New project*, type `HELLO` and press Return.

![New project](images/new-project.png)

Return again accepts the place. SpIDE makes a folder `HELLO` there and keeps everything that belongs to the project in it. The form designer opens with an empty window.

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

A project is a `.PRJ` file and the files it names, normally all in one folder: a new project gets a folder with its own name. Both `.PRJ` and `.FRM` (form) files are
plain text.

*File > New project* asks for:

- **Name**: up to 8 letters and digits, starting with a letter.
- **Kind of program**: what you start with.
  - *Text program*: writes to the text screen, without GEM.
  - *One form*: a window with objects, a menu bar, and as many more forms as you add.
  - *Single document*: a window that scrolls, for one file at a time. Closing it ends the program.
  - *Several documents*: the same with a window for each file.
  - *Window + background*: an empty window, and an empty background to put icons on or draw on; see
    [Backgrounds](#backgrounds-icons-and-folders).
  - *GEM by hand*: a program with its own event loop, without the form library.
  - *Desk accessory*: a form that is opened from the first menu. The `.ACC` file also runs as a program if it is started like one.
- **Written in**: assembler, C, BASIC, which has [a page of its own](BASIC.md), or *Mixed*: a file in each of them, that call one another.
- **Runs on**: the least the program needs. *Every Atari* is plain 68000 code. The others are faster, but refuse to start
  on a lesser machine, with a message. `float` and `double` work with all four.
- **Multitasking**: dialogs, alerts and file selectors are ordinary windows, so other programs carry on beside them.

*Project > Settings* changes the language, the processor and *Multitasking* later. *Also in the program* there has parts of the library that a program can do without:
[Hints](#hints), [Keyboard for all](#keyboard-for-all), [Themes](#themes) [Other systems' looks](#the-looks-of-other-systems) and [See-through windows](#see-through-windows-on-sprinttomac). It also has the version, a
button for the About box, and a routine to call *at start* instead of opening the first form.

The **Project window** lists the files; double-click one to open it. *Project > Add file* and *Remove file* change the list.
Removing leaves the file on the disk.

File selectors look like this when SpIDE runs under a multitasking system. The sign at the left marks folders.

![The file selector](images/file-selector.png)

You can also type where to go in *Name*: a folder (`TEXT`, `..`), a file with its path (`TEXT\TEXT.PRJ`, `D:\WORK\A.C`), or a mask (`*.S`).

Under plain TOS SpIDE uses the system's own file selector and alerts.

### The menu bar

*Project > Menu bar* edits your program's menu.

![The menu editor (simulated)](images/menu-editor.png)

*(simulated)*

Choose *Title*, *Entry* or *Line*, fill in the text and click *Add*. An entry has:

- a **Shortcut**, such as `^O` for Control-O;
- **Opens**: a form of the project;
- **Routine**: what it calls. `app_quit` is built in and ends the program. If the entry opens a form too, the routine is called
  after that, and gets the form as `f`. When the form is modal it has been closed by then, and `f->result` says how;
- **Greyed** and **Ticked**: how it starts. `menu_enable` and `menu_check` change that later.

*Change* takes over what you have typed for the entry that is chosen. *Code...* goes to its routine, and makes it if there is
none. When you press OK, SpIDE adds all routines that do not exist yet.

An AES up to version 4 has room for a menu of a quarter of the screen, and one that is bigger crashes it. So a menu that does not fit loses its lines first, then its
shortcuts, which still work, and at last the ends of its words. In ST low that happens from about 10 entries on: there several short menus are better than one long one.

### The About box and preferences

A new project has the form `ABOUT.FRM`: double-click it in the Project window and change it like any other dialog. The first
entry of the first menu opens it. `{name}` and `{version}` in the texts of any form become the project's name and version. An
older project gets the form with *Project > About box*, from the text it had. In a program the version is `APP_VERSION` (C) or
`APPVERSION$` (BASIC).

*Project > New form*, *Preferences*, makes a dialog that keeps its contents by itself: they are read when it opens and
written when it closes, unless it is cancelled. It gets an entry in the first menu too. Your program only asks for them, by the names of the form and
the object:

```c
if (setting_number("prefs.sound", 1)) ...            /* 1: if it was never set */
strcpy(user, setting_text("prefs.name", "nobody"));
```

In BASIC that is `VAL(SETTING$("prefs.sound","1"))`. *Keep its contents* in the form's properties does this for any form.

### Examples

The folder `examples` has whole projects to look into and to start from:

| | |
|---|---|
| `calc` | a calculator: many buttons with one routine, told apart by their tags, and the keyboard |
| `clock` | a clock: drawing in a window that can be sized, and `app_every` |
| `calendar` | a month, notes on days, a dialog, and a file |
| `desktop` | a background with icons, windows with folders, drag and drop |
| `bricks` | a game with GEM alone: in a window or over the whole screen, at any resolution, without flicker |
| `meteors` | a game with a screen of its own: sprites, joystick, sound, and back to its window |
| `balloons` | sprites over a background, with the blitter or with the processor, and a second of painting |
| `quartet` | four threads fill and empty a quarter of the screen each; how quickly is a matter of their priorities |
| `basic` | two text programs in BASIC |

![The calculator (simulated)](images/calc.png) ![The clock (simulated)](images/clock.png)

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

### The Inspector

*Window > Inspector*, or F10, opens a window beside the form that shows whatever you click in it, as in Delphi. Leave it open: SpIDE remembers it.

![The Inspector (simulated)](images/inspector.png)

*(simulated)*

- At the top you can choose the form or any of its objects. A click on an object in the form does the same; on a small screen F10 brings the Inspector back to the front.
- **Properties**: click a line, type the new value below the list and press Return. With *yes* and *no* or a few choices a double-click is enough. The form
  changes at once, and Undo takes it back.
- **Events**: double-click one to go to its routine; it is made if there is none yet. You can also type the name of a routine that is there
  already, so that several objects share it.

### Containers

A form contains objects, and a box, tabs or pages contain what you put inside them. SpIDE goes by the place: an object that is completely inside a box
belongs to it. If you move the box, everything in it goes along, and `ctl_hide` and `ctl_move` in a program do the same. *Project > Structure* shows what lies in what:

![Structure (simulated)](images/structure.png)

### Properties

![Properties of an image (simulated)](images/properties.png)

*(simulated)*

- **Name**: how the program knows it. Object `button1` of form `main` is `main_button1` in C and `_main_button1` in
  assembler.
- **Text**: what it shows. In a list, combo box or tabs, `|` starts a new line.
- **Routines**: what is called for each event. Double-clicking the object fills in the main one, and *Events...* shows them all.
- **Default**: Return presses this button. **Cancel**: Undo presses it, and closes the form. **Closes form** speaks for
  itself.
- **Max.**: the most letters in a text field; in a combo box, anything above 0 lets the user type in it.
- **Page**: which page of the tabs it is on, from 1; 0 means all of them.
- **Hidden**, **Disabled**: how it starts. The program can change both.
- **Anchors**: click the sides that it keeps to, see [below](#layout).
- **See-through** (in the Inspector): whether SpriNTtoMac shows what is below its background, see [See-through windows](#see-through-windows-on-sprinttomac).
- **For a password** (in the Inspector; `secret` in the `.FRM`): a text field that shows stars. `ctl_text(c)` gives what was typed. Scripts only see the stars, and it is never kept with a form's settings.
- **No frame** (in the Inspector; `small` in the `.FRM`): a canvas without a frame. Its Draw routine has to draw all of it, the background too. At the top of a document it leaves no gap below.
- **Hint** (in the Inspector): a few words that are shown when the mouse rests on it, see [Hints](#hints).
- **Tag**: a number of your own. Several objects can share one routine, and the tag tells them apart.

### Events

*Project > Events*, or the button in the properties, lists every event of the form or of an object, when it happens, and the
routine for it with its language. At the top you choose the form, one of its objects, or the menu bar.

![The events of a window (simulated)](images/events.png)

*(simulated)*

Click an event to go to its routine. If there is none yet, it is made, with a comment that says when it is called and what
its parameters are:

```c
/* Click of main_button1 (button): when it is pressed
   f: the form it belongs to
   c: the button, here &main_button1 */
void main_button1_click(FORM *f, CONTROL *c)
```

**Its routine in** chooses the language, for each event on its own: C, assembler or BASIC. If the project has no file in that
language, it gets one. If the routine is there in another language, SpIDE offers to write it anew: the old one stays, as
`NAME_old`, until you delete it. *As it is* goes to a routine wherever it is.

### What can a routine do?

*Edit > Insert action*, or Shift-Help, answers that in plain words: *Show a form*, *Ask yes or no*, *Hide an object*, *Change the text of an
object* and some forty more.

![Insert action (simulated)](images/actions.png)

*(simulated)*

- At the top it says when the routine at the cursor is called, and what it finds there: here the icon's note.
- **Find** looks for a word, such as `show` or `file`. Things that only make sense in this event come first: in a Draw routine
  that is drawing.
- **For** is the form or object that it is about; those of the routine's own form come first.
- At the right you see the code. **Insert** writes it at the cursor, in the language of the file, with the `#include` it needs. Where there is something
  to fill in, the cursor waits there.

In the form designer Shift-Help goes to the routine of the chosen object's main event first. So to open a window with an icon: click the icon, press Shift-Help,
*Show a form*, choose the form, *Insert*.

The actions are in `LIB\ACTIONS.TXT`, and you can add your own. *Look up* (Help) knows every routine; this is the short way to the most common ones.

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
| Image | Click | its files: `RED.IMG\|GREEN.IMG` | which of them shows, from 0; -1 for none |
| Combo | Change | the choices | the chosen line, or -1 |
| Spin box, Slider | Change | lowest, highest and step: `0 100 5` | the number |
| Progress | | the same | the number |
| Tabs | Change | the pages | the page from 0 |
| Pages | | the pages' names, for you | the page from 0 |
| Icon | Click is a double-click; Change: it is picked | the caption, then its pictures | which picture, from 0 |
| Table | Click is a double-click; Change | its columns: `Name:14\|Size:8>` | the row from 0, or -1 |
| Files | the same | the folder it starts with | the row from 0, or -1 |
| Toolbar | Click | its buttons | the button from 0 |
| Date | Change; Click is a double-click | the first date, `2026-12-24`; nothing is today | the day, as a number |
| Grid | Change: another cell | rows, columns and their width: `100 26 9`, or columns as a table has them | the row from 0 |

Every object that can be seen has two more events: *Over*, when the mouse comes or goes (`f->over` is 1 or 0), and *Drop*, when
something is dropped on it.

The radio buttons inside one box belong together: choosing one turns the others off.

To work on a page of the tabs, click it in the designer. What you draw there belongs to that page.

![The second page of the tabs](images/widgets-page2.png)

*The demo again: the second page, with a ticked check box.*

*Pages* is like tabs without the tabs: only one page shows, and the program chooses which, with `ctl_set`. Put a table on the
first page and icons on the second, and a button switches between them. Pages may lie on a page of others.

### Tool bars

A *Toolbar* has a line for each button, with `|` between them in its text:

| | |
|---|---|
| `Save` | a button |
| `=SAVE.IMG` | a button with a picture |
| `=SAVE.IMG ~Save the file` | the same, and the words appear when the mouse rests on it |
| `=SAVE.IMG Save` | with a small caption below the picture |
| `Bold!` | stays down until the next click |
| `Pen?\|Line?\|Box?` | stays down until one of its neighbours is pressed |
| `Style:Plain;Bold;Italic` | opens a menu |
| `-` | a gap |

The folder `icons` of the spasm project has some eighty pictures for tool bars that go together: `NEW`, `OPEN`, `SAVE`, `CUT`, `UNDO`, `PLAY` and so
on. Copy those that you need beside your project. In ST medium, where dots are twice as high as wide, they are drawn half as high.

Higher than one row, it is a grid of tools. Its Click routine finds the number of the button in `ctl_value(c)`, counted from 0
with the gaps, and the entry of a menu with `toolbar_choice(c)`:

```c
void main_bar_click(FORM *f, CONTROL *c)
{
    switch (ctl_value(c))
    {
    case 0: save(); break;
    case 1: bold = toolbar_down(c, 1); break;
    case 2: style = toolbar_choice(c); break;
    }
}
```

### Tables

The text of a table names its columns: `Name:14|Size:8>|Date:10`. The number is the width in letters; `>` puts the column to
the right and sorts it by number. A click on a column's head sorts, a second one turns it round. Shift or Control picks several rows.

```c
table_add(&main_list, "Pear\t100", BLACK, 0);          /* \t: the next column; then the pen, and a number of your own */
table_add(&main_list, "Apple\t9", RED, 0);
ctl_redraw(&main_list);
for (i = table_picked(c, -1); i >= 0; i = table_picked(c, i)) ...
```

After cells have changed, `table_refresh(c)` draws only the rows that look different now. In a list that is measured again and again, such as TaskMan's, that is much less work than `ctl_redraw(c)`.

Money is sorted as such, also when it is written `£1,234.50`. A coloured box at the beginning of a cell shows what a row belongs to, as in the list of
EdCounts: `strcpy(table_swatch(cell, RED, SOLID), "Food")`.

In BASIC, `main_list.text$` sets all rows at once, with `CHR$(9)` between the columns and `CHR$(10)` between the rows. `ME.line$` is
the chosen row.

### Grids

A *Grid* is for spreadsheets, timetables and data sheets. It keeps no texts, but asks your routine for each cell that it draws, so it can have
thousands of rows:

```c
void cell(CONTROL *c, int row, int col, GRIDCELL *g) { sprintf(g->text, "%d", row * col); }
int store(CONTROL *c, int row, int col, const char *text) { return put_away(row, col, text); }

void main_opened(FORM *f, CONTROL *c) { grid_source(&main_grid1, cell, store); }
```

With a store routine cells can be changed: typing replaces one, F2 or a double-click changes what is there. A cell can have its own colours, style
and alignment. The scroll bars are the window's. If there are text fields in the window too, a click into the grid gives it the keys, and so does `ctl_focus`. `GRID.H` explains the rest.

### Dates

A *Date* object is a month to click in. Drawn only a row or two high, it is a field that opens a small month when it is clicked.
The arrow keys move by days and weeks, with Shift by months.

![The calendar example (simulated)](images/calendar.png)

*`examples/calendar`: a small calendar, with a month, notes on its days and a dialog with a date field (simulated).*

A day is a plain number, so tomorrow is `date_today() + 1` and the days between two dates are their difference:

```c
char b[60];
long day = ctl_value(&main_date);
date_format(day, "%A %d %B %y, week %W", b, 60);        /* Thursday 24 December 2026, week 52 */
calendar_note(&main_date, date_make(2026, 12, 25), "Christmas", RED);
ctl_redraw(&main_date);
```

Notes show as text if the days are high enough, otherwise as a small mark. They are not kept: write them to a file, as the example does.
*Change* also comes when another month is shown, and `calendar_shown(c)` is its first day. In a Drop routine `calendar_at(c)` is the day
that something was dropped on. In BASIC `ME.text$` is the day as `2026-12-24`, and `ME.value%` its number.
`date_names` changes the names of months and days, and whether weeks begin on Monday or Sunday.

### Backgrounds, icons and folders

A form of the kind *Background* takes the place of the desktop while your program is in front; under a multitasking system each program
has its own. It opens by itself when the program starts. Objects on it: icons, images and labels. Its properties add:

- **Fill**: a colour and a pattern, `11,7`. Colours are 0 to 15, patterns 0 (none) to 7 (solid).
- **Palette**: an `.IMG` file whose colours the screen gets while your program is in front.
- *Draw*, in its events: draw on it yourself, below the icons. The system calls it, also while other programs run, so it should be
  short and only draw.

![The desktop example (simulated)](images/desktop.png)

*`examples/desktop`: icons for the drives, and windows that show folders (simulated).*

An **Icon** has its caption in the first line, then its pictures: `Trash|*trash|*trash_full`. Its value says which one
shows. `A.IMG>B.IMG` shows `B.IMG` while it is picked; without that it gets darker. `COLOUR.IMG/MONO.IMG/LOW.IMG` gives one for black
and white screens and one for screens with 200 lines. `*disk`, `*folder`, `*program`, `*file`, `*trash` and `*trash_full` are always there.

Draw an icon once, hidden, and make as many like it as you need while the program runs:

```c
void desk_open(FORM *f, CONTROL *c)
{
    int i; char s[4]; CONTROL *d;
    for (i = 0; i < 26; i++) if (drive_there(i))
    {
        sprintf(s, "%c:", 'A' + i);
        d = icon_add(&desk_drive, s, -1, -1);           /* -1, -1: the next free place */
        icon_set_note(d, s);                            /* what it stands for */
    }
}
```

Icons, tables and files can be dragged. Whoever has a *Drop* routine gets them: an object, or the window or background. There
`drop_text()` has a line for each thing, a file's whole path or an icon's note; `f->x`, `f->y` is the place; `drop_from()` is the object it
comes from. A table with a Drop routine gets its own rows, too: that is how something is moved into a folder that it shows. A Files object without a Drop routine copies what is
dropped on it. For now this works inside one program, not between two.

The **Files** object shows a folder and opens the folders in it by itself. `files_show(c, "C:\\")`, `files_up(c)` and `files_view(c, 1)`
(as icons) do the rest. `FOLDER.H` also reads, copies, moves, renames and deletes files and folders, and starts programs.
Dates, colours and columns of your own: use `folder_read` and a Table.

Two routines of your own can take part, which is enough for a whole desktop:

    int look(const char *folder, const FILEINFO *f, const PICTURE **icon)
    {
        if (f->name[0] == '.')
        {
            return 0;               /* leave it out */
        }
        return 1;                   /* show it; *icon = &my_picture gives it another picture */
    }

    files_look = look;              /* in the project's Init routine */

`folder_step` is called before each file that is copied, moved or deleted, also those in folders. It can show how far the work is, and
stops it by returning 0. In a Drop routine `table_at(c, f->x, f->y)` tells which row something was dropped on.

For several windows of a kind, `form_new(&frm_lister)` makes another one like the form. In its routines use `f`, `c` and
`form_control(f, "files")`, because `&lister_files` is only the first.

### Pictures

*Image* in the toolbox asks for a GEM `.IMG` file, black and white or with up to 256 colours, and shows it in the form. The
build puts the picture into the program. Colours become the nearest ones that the screen has; with two colours, greys become dots.

There are two kinds of colour `.IMG` files, which number their colours differently, and nothing in the file says which it is. The library compares how
the picture would look both ways. If one ever comes out in the wrong colours, please save it from another program.

An image can have several files, with `|` between them; its value says which one shows. An LED that goes from red to green
is an image with `RED.IMG|GREEN.IMG` and `ctl_set(&main_led, 1)`, in BASIC `main_led.value%=1`. To let it blink:

```c
void blink(FORM *f, CONTROL *c) { ctl_set(&main_led, !ctl_value(&main_led)); }
...
app_every(500, blink);
```

**A program that also works without windows.** A line `early NAME` in the project's file (after `init`) names a C routine, `void NAME(void)`, that runs before
the program tells GEM about itself. It can look at `_argv`, do some work, and end with `exit()`; if it returns, the program goes on as always. FMUSE starts itself
like that with `task_start`, once for each processor, to convert songs.

**SVG for SpriNTtoMac.** If *Project > Settings* has *SVG for pictures* ticked (`with svg` in the project's file), and there is a `SAVE.SVG` in the same folder as
`SAVE.IMG`, both go into the program. SpriNTtoMac shows the SVG, as sharp as the Mac's display is, in the place and size of the `.IMG`; all others show the `.IMG`. This is
for images, icons, and the pictures of buttons and tool bars. The colour `currentColor` is that of the letters.

`ctl_set_text(&main_led, "OTHER.IMG")` loads another file while the program runs. `IMAGE.H` has `image_load` and `draw_image` for Draw routines.

*Project > Picture...*, or *Change the picture* in the Inspector, opens the picture editor: pictures and icons up to 64 dots wide in 16 colours, with pens,
boxes and fill.

### Layout

When a window gets bigger, the **Anchors** of each object say what happens to it. In its properties you see it in the middle of what contains it: the form, or the
box, tabs or pages that it lies in. Click a side to tie it to that side, or to let it go:

| Tied to | |
|---|---|
| left, or top | it stays where it is |
| right, or bottom | it keeps its distance from that side |
| both sides | it grows |
| neither | it stays in the middle |

**Shares the width** and **Shares the height** are for objects beside each other that all grow: each takes its part. Two file views in a box:
the box is tied to all four sides, and both views share the width and are tied to top and bottom.

In the Inspector the same is called *Across* and *Down*: left, centre, right, stretch or share. The designer shows a dotted line from the chosen object to each
side that it is tied to, once it is not the usual left and top.

### Windows and dialogs

A form is a window, a dialog, a document or a [background](#backgrounds-icons-and-folders); *Project > New form* asks which, and has a tool window, an About box and preferences ready made. The form's properties add:

- **Modal**: while it is open, the program's other windows can be moved and scrolled, but nothing in them answers. Without it, it is a window beside the others.
- **Window**: which parts it has. The designer draws them around the form.
  - *Title bar*, *Close box*, *Full box*, *Icon box*.
  - *Can be sized*: the user can change its size, but never make it smaller than you drew it. On a screen that is
    too small for the form (ST low), what goes with the edges (*Across*, *Down*) gets smaller, as long as all of it still has room.
  - *Scrolls down*, *Scrolls across*: scroll bars. Then the window can also be smaller than the form, and a form that is bigger than the screen
    can be used. The cursor keys scroll if there is no text field, and the Tab key brings the next field into view.
- **Tool**: a small window with tools beside the others. It answers to the first click without coming to the front, if the system
  can do that, as MultiTOS can.
- **Open**, **Close**, **Key**, **Done**: routines for the whole form. *Done* is called after it has closed.
  What *Open* changes, and what your program changes right after `form_show`, is drawn once, with the rest of the window. Only if that
  takes longer than three seconds is it drawn meanwhile.

*Project > Events* has more for windows and documents. They come however it happened: by the mouse, by the system or by your program.

| Event | When | What the routine finds |
|---|---|---|
| *Resize* | once when the window opens, then each time its size changes | `f->wide`, `f->high`: the room inside it, in pixels |
| *Move* | the window has been moved | `form_where(f, &r)` tells where it is |
| *Front* | it comes to the front, or another window does | `f->in_front` is 1 or 0 |
| *Iconify* | it becomes an icon, or a window again | `f->iconified` is 1 or 0 |

In BASIC these are `WINWIDTH`, `WINHEIGHT`, `WINFRONT` and `WINICON`. For most windows *Across* and *Down* do the work and no Resize routine is
needed. The user can only change the size with *Can be sized*, or if it is a document. For something of your own, for example an
object that only shows when there is room for it:

```c
void main_resize(FORM *f, CONTROL *c)
{
    ctl_hide(&main_list1, f->wide < 300);
}
```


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
| Help | look up the name at the cursor |
| Control-S, W, U | save, next window, close the window |

Control-J and Control-Y know C, assembler, headers and forms. The list from Control-Y goes to the output window;
double-click a line to go there. With 4 colours or more, comments, strings, words of the language, directives and numbers
have their own colours; *Window > Syntax colours* turns that off.

After a `{` and after `case` the next line goes further in; the `}` and the next `case` come back out. A file keeps the line ends it has, CR LF or LF alone;
new ones get CR LF.

Copy and paste use the GEM clipboard, so text can go to and from other programs.

### Looking things up

Help shows what a routine does, what each parameter means and what comes back. It knows the library, the AES and VDI, TOS, C
and, in a BASIC file, BASIC.

![Looking up draw_line (simulated)](images/look-up.png)

*(simulated)*

Type a part of a name, or a word such as `scroll`: the descriptions are searched too. **Insert** writes a call into your program,
with its parameters explained above it, in the language of the file:

```c
    /* Draws a line.
       x0,y0: where it starts
       x1,y1: where it ends */
    draw_line(x0, y0, x1, y1);
```

Put your own values where the names are. In assembler it writes the pushes, each with its comment, the `jsr` and the
correction of the stack. If the name is in a line with other things, only the comment is added above it. **Declaration** goes to the header.

### Braces

*File > Preferences* chooses the style for C:

| Below each other | K&R |
|---|---|
| <pre>if (a > 5)<br>{<br>    b = 0;<br>}</pre> | <pre>if (a > 5) {<br>    b = 0;<br>}</pre> |

The first is what you get if you choose nothing. It counts for what SpIDE writes, new example programs included, and for typing: after `{` and Return the
next line is indented, the `{` goes to a line of its own if that is the style, and a `}` goes below its partner. *Edit > Apply brace style* changes the
file, or the marked lines; Undo takes it back. Functions have their braces on lines of their own in both styles, as K&R has it, and
`{ ... }` within a line is left alone.

## 6. Building and running

| | |
|---|---|
| Control-B | builds |
| Control-T | builds and runs |
| Control-D | builds for the debugger and runs |

All three save every file first. The output window comes to the front and shows what the compiler and the assembler say. Double-click an error to go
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
| `ctl_enable(c, on)`, `ctl_hide(c, hide)` | greys it; hides it |
| `ctl_move(c, x, y)`, `ctl_size(c, w, h)` | as in the designer; `c->x`, `c->y`, `c->w`, `c->h` tell where it is |
| `c->tag` | your number for it |
| `ctl_focus(c)`, `ctl_redraw(c)` | |

A routine changes its own object through `c`, and any other by its name. Several objects can have the same routine: a Help dialog, say, that
shows another picture and text depending on the button that opened it. Give each Help button its tag and all of them this routine:

```c
void help(FORM *f, CONTROL *c)
{
    static char *const text[] = { "How to open a file...", "How to print..." };
    ctl_set(&help_icon, c->tag);                /* an image with one file for each subject */
    ctl_set_text(&help_text, text[c->tag]);
    form_show(&frm_help);
}
```

### Forms, alerts and files

```c
form_show(&frm_ask);                                    /* opens it and goes on */
if (form_modal(&frm_ask)) ...                           /* waits; 0 is Cancel */
if (form_wait(&frm_ask)) ...                            /* waits too, but the other windows go on working */

if (app_alert(1, "[2][Delete it?][Yes|No]") == 1) ...

char path[130] = "C:\\";
if (file_pick(path, "Open", "*.TXT")) ...               /* waits for the choice */
if (folder_pick(path, "Add a folder")) ...              /* a folder: the one that is shown, or picked. Ends with a \ */
file_ask("C:\\", "Open", "*.TXT", opened);              /* goes on; calls opened(path), NULL for Cancel */
```

After a form has closed, `f->result` is 0 for Cancel, or else the number of the button.

### Long file names

Programs made with SpIDE take long names wherever the system has them. The library tells the AES so when the program starts, reads
folders with long names, and keeps to 8.3 names on TOS drives and under plain TOS. What is left for you:

- A whole path has at most 126 letters: `char path[140]` has room for any of them. If you call `fsel_exinput` yourself, the path and the name need 256
  letters each.
- The extension is what follows the last dot of the name, if there is one, and can be longer than three letters. `strrchr(file_name(path), '.')` finds it.
  Compare without regard to case, with `stricmp`.
- Before you make up a name, such as `report.txt.bak`, ask `file_name_max(path)`: 12 means 8.3 names only. `file_name_fit(path)` shortens
  a name if the drive needs it.
- `folder_read` gives long names; `Fsfirst` never does.
- In a text program every `argv[i]` is one whole word, also with spaces: in quotation marks, or passed by the ARGV method.

A program with its own event loop (*GEM by hand*) has to tell the AES itself, after `appl_init`:
`if (aes_version >= 0x400) shel_write(9, 0x0100, 0, "", "");`, or `0x0101` if it also ends when it gets `AP_TERM`. Never without the
question for the version.

### Long work

`work_start` does long work without holding the program up. Windows, menus and dialogs answer while it goes on:

```c
#include <work.h>
static WORK w;

static long count(WORK *w)                      /* the work */
{
    long i, n = 0;
    for (i = 0; i < 1000000; i++)
    {
        n += good(i);
        if (!(i & 255) && !work_report(w, (int)(i / 10000)))
        {
            break;                              /* it is to stop */
        }
    }
    return n;
}
static void show(WORK *w)                       /* now and then */
{
    ctl_set(&main_bar, w->percent);
}
static void ready(WORK *w)                      /* once, after it */
{
    if (!w->stop)
    {
        app_say(w->value ? "Found" : "Nothing found");
    }
}

work_start(&w, count, show, ready, my_data);
```

`w->data` is what you gave it, `w->value` what the work has returned. `work_stop(&w)` asks it to end; `ready` is called then, too,
so it is the place to free what the work used. When the program ends, all work is stopped first.

With SpriNT the work is a thread, on an ST as on SpriNTtoMac. MultiTOS and TOS have none: there `work_start` comes back when the work is done,
and `work_report` looks after the windows about ten times a second. The program is the same for all, if it keeps to three rules:

- The work uses no windows, objects, dialogs or pictures, and calls neither AES nor VDI. `show` and `ready` may.
- It calls `work_report` a few times a second at least.
- It does not change what the rest of the program uses at that moment.

If the work has to ask something, `work_call(w, routine, p)` lets the program's first thread call a routine that may use windows, and waits for its answer:
`if (!work_call(w, next_disk, "B")) return -1;`

`malloc`, `sprintf`, `strtod` and opening files are safe in several threads at once. `strtok` and `rand` are not, and one file belongs to one thread.
In a program built for the debugger the work is not a thread, so breakpoints in it are found.

Threads of one program share one processor, on SpriNTtoMac as well, unless the program asks for more (*Several processors* below):
they keep a program alive, they do not make it faster.
`SPRTHRD.H` has SpriNT's own calls, with locks, conditions and semaphores. `examples/primes` is a whole program, and `apps` has two to look at:
*Sort Race* (six threads at the same time, or one after another) and *On Time* (what SpriNT's real time priority is good for).

![Counting primes: one can type, or stop it (simulated)](images/primes.png)

For short work a call of `app_poll()` now and then is enough. It redraws windows and handles events, and returns 0 when the program is to end:

```c
for (i = 0; i < 1000; i++) { work(i); ctl_set(&main_done, i / 10); if (!app_poll()) return; }
```

#### Several processors

SpriNTtoMac can have several processors. `work_all` spreads work over them that falls into pieces of the same kind:

```c
static void row(int y, void *p)                 /* one piece */
{
    draw_row((PICTURE *)p, y);                  /* its own row only: no other piece writes there */
}
static long paint(WORK *w)
{
    work_all(200, row, w->data);                /* row(0) to row(199) in any order; back when all are done */
    return 0;
}

work_parallel = 1;                              /* once, before work_start */
work_start(&w, paint, show, ready, &picture);
```

On an ST, a Falcon or any machine with one processor `work_all` is a plain loop: it starts no thread and costs a function call for each piece.
`work_processors()` says how many there are, 1 on those. Do not choose another way of working by the model of the machine.

- Two pieces must not write to the same place. `x++` is three steps for two processors. If they have to share something, use a `thr_mutex`
  from `<sprthrd.h>`: `thr_lock(&m); sum += mine; thr_unlock(&m);`. Hold it briefly, and never during `work_call`.
- A piece should take a tenth of a millisecond at least. Give a row or a tile, not a dot.
- `malloc`, files, `sprintf` and `work_report` are allowed in a piece. The AES, the VDI and files always run on the first processor:
  pieces that mostly do those are not faster.
- A thread of `work_start` has a slightly lower priority than the windows (`work_nice`, 5). On a busy ST that makes them noticeably quicker. Set it to 0 before
  `work_start` if the work is what matters.
- `work_parallel = 1` lets the work itself run on another processor than the windows. What both use then needs a `thr_mutex`. Leave it at 0
  for a program that has none.

A program that starts threads itself, with `spr_thread`, calls `work_threads()` before the first one. After that `malloc` and files are safe for all of them.

If it is the drawing that takes long, on an ST easily a second for a window full of text, ask `app_waiting()` after each line. When it says 1, a key, a click or a message waits:
stop, remember what is left, and draw that from a timer (`app_every`). It asks the AES ten times a second at most, and the event comes as usual afterwards. MShell does this
with the output of its programs, and tabs change almost twice as fast on a busy ST.

### A small program for the ST

Themes, looks, see-through windows and hints are for large screens. A version without them is about 55 KB smaller in memory: `spform -without=hints,themes,looks,glass NAME.PRJ`, or in SpIDE under *Project > Properties*.
Their menu entries go with them. The stack is 64 KB in many of our Makefiles; `-DSTACK=32768` is plenty for most programs. `malloc` takes large blocks (16 KB and more) from the system one by one, and `free` gives them back at once,
so a program shrinks again when a document is closed.

### Drawing

A canvas or document calls its *Draw* routine whenever some of it has to be drawn. The library has already dealt with other
windows in front (the rectangle list), clipping, scrolling and the mouse pointer. You only draw; 0,0 is the top left corner:

```c
void area_draw(FORM *f, CONTROL *c)
{
    draw_color(RED); draw_oval(10, 10, 60, 40);
    draw_color(BLACK); draw_line(0, 0, 80, 60);
    draw_text(10, 55, "A red egg");
}
```

| | |
|---|---|
| `draw_color(c)`, `draw_width(n)`, `draw_pattern(p)` | colours are `WHITE BLACK RED GREEN BLUE CYAN YELLOW MAGENTA` and more; a pattern is `SOLID` or 1 (light) to 8 (dark) |
| `draw_line(x0, y0, x1, y1)`, `draw_lines(n, xy)` | |
| `draw_frame(x, y, w, h)`, `draw_box`, `draw_oval` | an outline, a filled box, a filled oval |
| `draw_shape(n, xy)`, `draw_invert(x, y, w, h)` | a filled shape with n corners; black and white exchanged |
| `draw_text(x, y, s)`, `draw_textn(x, y, s, n)` | x, y is the top left corner of the text |
| `draw_font(f)`, `draw_style(s)` | `SYSTEM_FONT` or `FIXED_FONT`; `BOLD`, `LIGHT`, `ITALIC`, `UNDERLINED` |
| `draw_text_width(s)`, `draw_text_height()` | in the font that is set |
| `draw_area(&x, &y, &w, &h)` | the part that is needed now. Drawing more does no harm, but takes time |

Every Draw routine starts with black, thin lines, solid areas and the system's font, so nothing is left over from the last one.
Outside a Draw routine nothing is drawn: change your data, then call `ctl_redraw(c)` or, for a document, `doc_redraw`.

In a *Click* routine `f->x` and `f->y` are the place. `while (form_drag(f)) ...` follows the mouse until the button is let go.

Programs that would rather call the VDI themselves include `<formlow.h>`, which has the handle, `app_vdi`.

### Documents

Files that the program is started with are opened: that happens when somebody drops them on its icon, or gives their names on a command line.
Without any it begins with an empty document. A program with a single document takes the first. If the project has a routine of its own *at start*, `form_show(&frm_main)` in it (`main.show` in BASIC) does this.

A form of the kind *Document* is a pattern: every open file gets a window that is copied from it, with scroll bars. New
project makes a complete example, a small text program. The library does the scrolling, sizing, titles, file selectors and
the question whether changes are to be saved. Your routines, named in the form's properties, do the rest:

| Routine | |
|---|---|
| Open | a new, empty document: set up your data and put it in `f->data` |
| Load, Save | read or write the file `doc_path(f)`; if that fails, `doc_error(f, "why")` |
| Draw | as above, for the whole document; 0,0 is its beginning, not the window's |
| Click, Key | `f->x`, `f->y`; `f->keycode`, which you set to 0 if you have used it. Otherwise arrows and page keys scroll |
| Close | free `f->data` |

| Call | |
|---|---|
| `doc_size(f, w, h)` | how big the document is, in pixels, whenever that changes. The scroll bars follow |
| `doc_step(f, w, h)` | how far an arrow scrolls |
| `doc_changed(f)` | there is something to save |
| `doc_saved(f, path)` | it was written some other way than with *Save*, by a script for example: no `*` any more, and that is its name |
| `doc_redraw(f, x, y, w, h)`, `form_redraw(f)` | draws a part again, or everything |
| `doc_show(f, x, y, w, h)` | scrolls until this can be seen, such as a cursor |
| `doc_fine` | 1: dragging a slider moves by single pixels and not by whole steps, for pictures and pages |
| `doc_moves` | a routine `(FORM *f, int over)` of yours: called before a document scrolls (`over` 0) and after it, for what lies on top of it |
| `doc_new(NULL)`, `doc_open(NULL, path)`, `doc_save(f)`, `doc_close(f)` | for your own code; the menu has them already |
| `doc_top()`, `doc_next(f)` | the document in front; all of them, one after the other |

A document that is opened or saved comes into the list of recent documents on SpriNT's desktop. A program that opens files itself, without a form of the kind
*Document*, calls `app_recent(path)` when the user has opened or saved one. Elsewhere that does nothing.

![Two documents (simulated)](images/documents.png)

*The program that New project makes, with two documents open (simulated).*

Objects that you draw on a document form become a bar at the top that does not scroll. Every window has its own copy, so in
their routines use `c`, or `form_control(f, "name")`, and not the name from `FORMS.H`.

### Desk accessories

The first form opens when the accessory is chosen. It has no menu bar, and closing the form does not end it. Under plain TOS
it can use up to 64 KB with `malloc`, which it sets aside when the computer starts; under a multitasking system there is no
such limit.

### Common jobs

`EASY.H` works in every program:

| | |
|---|---|
| `file_read(path, &size)` | the whole file, to be freed with `free`; `NULL` if it can't be read |
| `file_write(path, data, size)` | 1 if it worked. The old file is only replaced when the new one is complete |
| `setting_text(name, otherwise)`, `setting_number` | what was kept in an earlier run, in `NAME.INF` beside the program |
| `set_setting_text(name, value)`, `set_setting_number` | |

`TEXT.H` has text that grows by itself. It is a `char *`, so the C library's functions take it too:

```c
Text t = NULL;
text_set(&t, "Atari"); text_add(&t, " ST");
text_format(&t, "%s has %d letters", name, text_length(name));
text_replace(&t, "ST", "Falcon"); text_free(&t);
```

In programs with forms there are also:

| | |
|---|---|
| `app_say(text)`, `app_yes(text)` | a message; a question, 1 for Yes. The text is folded to fit |
| `app_ask(question, answer, size)` | a line of text |
| `app_every(ms, routine)` | calls a routine again and again; `app_every(0, NULL)` stops it |
| `win_tile()`, `win_cascade()`, `form_place(f, x, y, w, h)`, `form_where(f, &r)` | windows |

*Remember its place* in a form's properties opens its window where it was the last time.

### Themes

One menu entry gives a program themes:

```
item "Theme..." click=theme_choose
```

The user then chooses among EdWord's colours, from *Aubergine* to *Terracotta*, and among four looks: as the system, bevelled, flat, or round. The choice is for all
programs with such an entry. It is kept in `THEME.INF` in the folder that contains the programs' folders, and those that are running change at once.

![The same dialog with four themes](images/themes.png)

The colours need a screen with 256 colours or more. They go into the pens 250 to 255, which EdWord uses too, and the pens are given back at the end. The looks work on
every screen. Frames of windows, menus and alerts stay the system's.

For drawing of your own `THEME.H` has the pens `app_face`, `app_light`, `app_dark` and `app_ink`. They are right with and without a theme. A program grows by
about 10 KB; one without the menu entry does not grow.

### The looks of other systems

With *Other systems' looks* in the project's settings the *Theme...* window also has Haiku, Windows 95, Amiga 1.3, Amiga 3, the classic Macintosh,
Platinum (Mac OS 8), Aqua, NeXTSTEP, RISC OS, MagiC and PC GEM. Everything in a form is drawn as it was there: buttons, ticks, scroll bars, tabs, sliders, tool bars.

![One form with the default and ten looks](images/looks.png)

`file_pick` and `file_ask` open a file window like the one of that system. The user can make it bigger. In these windows a double click opens a folder, as it did there; those with two lists open one
with a single click.

![The file windows](images/looks-files.png)

On SpriNTtoMac such a program has the theme that the user has chosen for the title bars, in the panel *Themes*, and changes with it. In the *Theme...* window that is
*As SpriNTtoMac*, the last one of the list. If the user chooses another one there, the title bars of SpriNTtoMac's windows go with it, for the programs with a *Theme...*
entry; with one of the coloured themes they get its colour. Programs without the looks do that, too, but do not follow the panel.

Haiku, Platinum and Aqua need 256 colours, the Macintosh works in monochrome too, the others need 16. Where there are too few, the program looks as usual. The pens are 246 to 255.
On SpriNTtoMac with 32 bits for a pixel the looks are drawn with all pixels of the Mac's display: smooth corners, ticks and triangles, gradients, soft
shadows. The parts are as large as before and in the same places. The program finds out by itself, so the same one runs everywhere. It has to be built
for the 68030 or 68040 (*Project > Settings*); one for the 68000 is for the ST and leaves the 18 KB for this out:

![Aqua and Platinum with all pixels (simulated)](images/shapes.png)

*Aqua and Platinum on SpriNTtoMac (simulated, with the Atari's letters).*

The looks add about 22 KB to a program and mean more drawing: they are meant for fast machines and SpriNTtoMac. Building with them in SpIDE takes
memory too: in the simulator our test program needed a machine with 3.4 MB without any options, 3.9 MB with hints, keyboard and themes, and 4 MB with the looks or see-through
windows as well. On a 4 MB ST, whose system needs some of that, build such programs on a Mac or in SpriNTtoMac. The same project can be built with and without them, see
[the command line](#10-without-spide-the-command-line).

### Old sources

C sources that were written for gcc with gemlib and MiNTLib can be used as they are, although their calls have other parameters than those here: there `vr_recfl` takes four numbers,
`wind_create` five, and the specs of objects are a union. Put a file like this one into the project instead of the old one:

```c
#include <port.h>
#include "../tests.c"
```

In this file GEM means gemlib. All other files keep SpIDE's, and both can work on the same windows. `gemx.h`, `osbind.h`, `mintbind.h`, `time.h`, `sys/stat.h`, `dirent.h` and the
like are there, with what old programs use of them. What is missing gives an error when the program is linked.

Even a whole old program can be the inside of a new one. With `portform.h` its alerts and file selectors are SpIDE's, and the forms are looked after while it waits:

```c
#include <port.h>
#include <portform.h>
#define main old_main
#include "../fbench.c"
```

What nothing calls is not linked, so its old menus and windows cost no room. If it has a port made with the STREX kit, leave out `rxsdk.c`: the same calls work on SpIDE's port, and
its script commands stay. FBench's `spide` folder is an example.

Even the windows of the old program can be SpIDE's. Its drawing, its mouse and its keyboard then work in a canvas of a form, and the tool bars, the status line and the dialogs
around it are new. EdWord's `spide` folder is an example: a word processor whose page view, commands and keys are taken in unchanged. This is how it is done there:

- In the files that take in the old sources `wind_get` and `wind_set` are other routines, by a `#define` after `port.h`. When the old source asks for the inside of its window
  (`WF_WORKXYWH`), it gets the canvas. When it asks for the visible parts (`WF_FIRSTXYWH`, `WF_NEXTXYWH`), it gets what they have in common with the canvas. So it draws whenever it
  likes, and never outside.
- The canvas's Draw routine calls the old drawing with the rectangle from `draw_area` and `draw_origin`; its Click routine calls the old one with `_click_x` and `_click_y`.
- `hook_keys` sees every key before the forms, and `hook_first` every message. The old program gets those for its window, above all the scroll bars' (*Scrolls down* and *Scrolls across*
  in the form's properties).
- Old dialogs are routines that return what was chosen. A new one with the same name and parameters opens a form with `form_modal`, or with
  `form_wait` if the old program goes on working behind its dialogs. The old one gets another name by a
  `#define`, and is not linked.
- The menu's routines call the old program's commands. `app_every` does what its main loop did in between.

`FORMLOW.H` has these hooks. Names that both sides have are the thing to look out for: a form `find` with a button `next` is `find_next`, which may be a routine of the old source.
The message at link time tells.

### Shapes of your own, on SpriNTtoMac

`SHAPES.H` has the calls that the looks use. They make a list of boxes, circles, paths, gradients, shadows and SVG, and `shp_draw` draws all of it at once. In a Draw routine:

    static SHAPES s;
    int x, y;
    draw_origin(&x, &y);
    shp_begin(&s, x, y);
    shp_pen(&s, BLUE);
    shp_round(&s, SHP(10), SHP(10), SHP(80), SHP(24), SHP(6));
    if (!shp_draw(app_vdi, &s))
    {
        draw_box(10, 10, 80, 24);
    }

`app_vdi` is in `FORMLOW.H`. Numbers are 16ths of a pixel, and `SHP(0.5)` is half a pixel, which is one of the Mac's. `shp_draw` gives 0 on every other system, and nothing has been
drawn then. *Look Up* explains each call.

### See-through windows, on SpriNTtoMac

With *See-through windows* in the project's settings, or `WITH=glass`, SpriNTtoMac can blend the backgrounds of the program's windows with what is below them. How
solid they are is a preference of SpriNTtoMac, and changes at once in all running programs. In the *Theme...* window the user can choose otherwise for the programs made with
SpIDE: how solid, and whether what is below is blurred. That is kept in `THEME.INF`, and *As SpriNTtoMac* goes back to the preference.

![Four windows over a landscape](images/see-through.png)

*A composed picture: the windows are from the simulator, and the landscape was put behind them the way SpriNTtoMac's notes describe it.*

Every object has **See-through** in the Inspector, and so has the form itself:

| | |
|---|---|
| as usual | the backgrounds of the form, tool bars, boxes and pages are see-through; buttons, fields, lists and texts are solid |
| yes | the object's own background too, such as the paper of a list, a table or a canvas, or the face of a button |
| 85 % ... 40 % | the object has a degree of its own; in the form's file any number from 10 to 99. Lists, tables and fields keep their white paper, and one sees through that |
| no | the object stays solid, with a solid background; for a form, the whole window |

In the form's file that is `glass=yes`, `glass=no` or `glass=70`, and in a program `ctl_glass(&main_list, 70);` or `GLASS_YES`. A form can have a number too, which then
counts instead of the user's. As long as the user has windows solid (100 %), everything is solid. Choosing it in the Inspector also ticks the option in the project.
Up to 60 objects of a window can have a degree of their own. Pages of tabs have no such property. Text stays solid, so it can be read.

It needs a screen with 256 colours or more and layers
turned on in SpriNTtoMac. Elsewhere the program looks as usual. It adds about 3 KB, and uses the pens 244 and 245.

`app_glass(80)` gives all windows of the program 80 %, whatever the user has set for all programs, and `app_glass(0)` goes back to that. It returns 1 if the system can show it, so a
program can grey a menu for it elsewhere: `app_glass(-1)` only asks.

How solid windows are is the slider *Windows* in SpriNTtoMac's *Screens* panel. Programs notice a change at once.

### Windows on whole bytes

On screens with up to 256 colours the inside of a window begins at a multiple of 8 dots, so that letters lie on whole bytes: the VDI draws them faster then. A window
that is let go anywhere else moves by 4 dots at most, and only sideways. With SpriNT's AES it is a setting of the control panel; elsewhere it is always so. Programs need nothing for it.
`form_place` rounds as well.

### Scrolling

The thumbs of the scroll bars that the library draws, in lists, tables and long texts, can be dragged. An outline follows the mouse, and the contents
scroll when it is let go. If the control panel of SpriNT says that windows scroll at once, the contents follow the thumb.

### Hints

Give an object a *Hint* in the Inspector, and a small label shows it when the mouse has rested on the object for a moment. The buttons of a tool bar have theirs in the
lines of the bar (`=SAVE.IMG ~Save`). Longer hints are folded.

The Help key shows the hint of the object that has the keys, or of the one below the mouse, at once. With a menu entry the user can turn the labels off; the Help key still
works then:

```
item "Show hints" click=hints_menu
```

The entry has a tick, and the choice is kept with the program's settings. `HINT.H` has `ctl_hint` for hints that change while the program runs.

### Keyboard for all

With *Keyboard for all* in the project's settings everything in a form can be done without the mouse. A dotted line shows what has the keys.

| | |
|---|---|
| Tab, Shift Tab | to the next object, or back: not only text fields |
| Space | presses a button or a button of a tool bar, ticks a box, opens the list of a combo box |
| cursor keys | choose in a list, table, tabs or a group of radio buttons; move a slider; go along a tool bar |
| a letter | in a list: the next line that begins with it |
| Alternate and an underlined letter | goes to that object and presses it. The letters are given out by themselves |
| Alternate 1 to 9 | in a table: sorts it by that column, and the other way round the second time |
| Control Down | opens the list of a combo box in which one can type |
| F10 | the menus: with the cursor keys and Return |
| Return, Undo | the default button and Cancel, as always |

In a grid and in documents Tab is a key like others. There Control Tab goes on to the next object, a tool bar for example, and Esc back to the document. In a form with a
default button Return presses that one, not the one with the dotted line. If one of your menu entries has F10 as its shortcut, that comes first.

The program needs to do nothing for this. A list or combo box gets its Change event for each line that the cursor keys pass. It adds about 7 KB.

### Working with other programs

| | |
|---|---|
| `clip_clear()`, `clip_put("TXT", data, size)`, `clip_get("TXT", &size)` | the clipboard, one file for each kind: `TXT`, `CSV`, `GEM`, `IMG`, `WAV` |
| `share_files(routine)`, `share_listen(routine)` | files that the desktop or other programs send; the second one for programs with documents |
| `share_open("FSHEET", path)` | opens a file in another program, which is started if necessary |
| `share_changed(path)` | tells the desktop that a file is new |
| `strex_ask("FCONTACT", "ADDRESS Ann", &answer)` | asks another program through its STREX port |
| `contact_address()` | asks the user whose address, and gets it from FContact |

These are in `SHARE.H`, `STREX.H` and `CONTACT.H`. `META.H` writes drawings as GEM metafiles, with the routines of `DRAW.H`, and shows them.

### Charts

`CHART.H` draws into a canvas: a pie, bars with a mark such as a budget, or columns that are made of parts, such as months, with a line through them.
They fit themselves to the room there is, choose a scale, and use patterns where colours are few.

![EdCounts: a pie, and month by month](images/charts.png)

```c
static CHART chart;
static CHARTITEM items[] = { { "Rent", 72500, 75000 }, { "Food", 31520, 35000 } };       /* name, value, mark */

void pie_draw(FORM *f, CONTROL *c)                      /* before that: chart_color(i, &items[i].color, &items[i].pattern) for each */
{
    GRECT r;
    ctl_rect(c, &r);
    chart_pie(&chart, r.w, r.h, items, 2, money);       /* money writes a value; NULL: as a number */
}

void pie_click(FORM *f, CONTROL *c)
{
    int i = chart_at(&chart, (int)f->x, (int)f->y);     /* which one was clicked */
}
```

Between `meta_begin` and `meta_end` the same routine writes a GEM drawing, for the clipboard or a file.

### Sounds

`SOUND.H` reads and writes `.WAV`, `.AVR` and `.AU` files, and plays them while the program goes on: with 8 bits on an STE or TT, with 16 on a Falcon.

```c
SOUND *s = sound_load("BANG.WAV");
sound_play(s, 0, s->frames, 0);
app_every(100, more);                           /* void more(FORM *f, CONTROL *c) { if (sound_at() < 0) app_every(0, NULL); } */
```

`sound_at` tells which place is heard, and gives the sound chip what comes next, so it has to be called now and then.

### Full screen, and games

There are two ways to have the whole screen, and an example for each.

**With GEM alone** (`examples/bricks`): a window without a frame, as big as the screen. The game draws with the VDI, so it runs at every resolution, with 2 colours or 16 million, and other programs simply go on. It makes its picture in memory and copies only what has changed. This is the way for most games, and the only one for screens that the ST never had.

![Bricks (simulated)](images/bricks.png) ![Meteors (simulated)](images/meteors.png)

**With a screen of its own** (`examples/meteors`): `FULL.H` gives a program 320 x 200 dots with 16 colours, 640 x 200 with 4 or 640 x 400 with 2, and it writes into them itself. That is faster on an ST, and only allowed here: between `full_open` and `full_close` no window and no other program is on that screen.

```c
if (!full_open(FULL_LOW)) return;               /* nothing has changed: say so in a window */
full_colours(palette);
while ((steps = full_wait()) != 0)              /* 0: Esc, or the system wants the program to end */
{
    while (steps--) move(full_stick());         /* always 50 a second */
    draw(full_page());                          /* nobody sees this page yet */
    full_show();
}
full_close();
```

| | |
|---|---|
| under SpriNT | the program gets a workspace of its own. Others go on; Control-Alternate-1 shows them, Control-Alternate-Tab comes back |
| under TOS, MultiTOS and others | windows and menus of other programs wait until `full_close`; then the desktop is drawn again |

Three keys work in every program that uses `FULL.H`, without a line of its own:

| | |
|---|---|
| Esc | ends it: `full_wait` returns 0 |
| F9 | back to the desktop, and the program **sleeps**: `full_wait` returns when the user comes back |
| F10 | back to the desktop, and the program **runs on** behind it: `full_wait` returns as usual, and what is drawn into the pages is shown later |

On the desktop a small window says which of the two it is, with *Go back* and *End*. Return and Esc do the same while it is in front. That is the same under TOS, MultiTOS and SpriNT, where one has the choice of Control-Alternate-1, too.
The program's name in its title is `full_name`. A game that needs these keys itself calls `full_keys(KEY_ESC, 0, 0)`, or other keys, and `full_leave(FULL_ASLEEP)` does the same from a menu
of its own. `full_where` says where the program is: `FULL_SHOWN`, `FULL_BEHIND` or `FULL_ASLEEP`.

What makes a game a good neighbour, whichever way it goes:

- **Open the screen first**, when the user has clicked, and compute tables and load files after that. On an 8 MHz ST a second of work is quickly there, and a click that does nothing looks like a crash.
- **Wait asleep**, in `evnt_multi` or `full_wait`, never in a loop that looks at the clock or the monitor.
- **Move by time, not by picture.** `full_wait` says how many fiftieths have gone by, so the game is as fast on an ST as on a Falcon.
- **Do not catch up.** While the user looks at another program the clock goes on. `full_was_away` tells you: make a pause.
- **Take no more than you need.** Meteors never enters supervisor mode, and only the keyboard is its own. `full_close` gives it back, and so does the end of the program, even with bombs.
- **End when you are asked to**: `AP_TERM` in a window, 0 from `full_wait` in full screen.

**A tool in full screen.** What a program with buttons of its own needs, as FTracker does:

- `full_mouse(1)` after `full_open`: `full_mouse_x`, `full_mouse_y`, `full_button` and `full_press(MOUSE_LEFT, &x, &y)`. The pointer is the program's to draw.
- `full_blank(routine)` calls a routine of yours in each vertical blank, 50 times a second, even while the program is busy or another thread computes. FTracker moves its pointer there. It interrupts the program anywhere, so set a flag while you draw, and let the routine do nothing then. No system calls and no blitter in it.
- `full_key()` gives the keys one after the other, and `full_key_with` says what was held when each went down.
- It need not draw everything again: draw one page, call `full_show` once, and go on drawing into that same page, only what has changed.
- `full_raster(2, table, 20, 100, 3)` gives colour 2 twenty other shades from line 100 on, one for each 3 lines. Timer B counts the lines, and the handler holds a running blit for that moment. The first colour of the table is seen above and below; where a machine shows no such changes it is the only one, so choose one that looks right.
- `full_next()` shows the next workspace under SpriNT, for a gadget as the Amiga's screens have.
- `full_lazy = 1`: with F10 `full_wait` waits for the user without waking up, and only the program's threads go on. A thread for sound that is made before `full_open` belongs to no workspace. SpriNT switches the DMA sound off when another workspace is shown: if bit 0 of $FFFF8901 is 0, begin again.

**Threads and a screen of one's own** (`examples/quartet`). Under SpriNT, threads made after `full_open` belong to that screen. They share its time by their nice values, and must not be there when it
changes hands for F9 and F10. The library calls `full_threads(0)` before that and `full_threads(1)` after it, if the program has set it: end them and make them again there. Threads made before
`full_open` go on whatever is shown, on other processors, too; those look at `full_where` and rest while it is `FULL_ASLEEP`.

![Quartet: the tunnel has a high priority, the lava a low one (simulated)](images/quartet.png)

In Quartet each thread fills its quarter with a picture and empties it again, and every cell is the same work: so one sees what a priority does. Keys 1 to 4 choose a quarter, + and - change its priority.
It finds out first how quick the computer is, and gives a cell so much work that a quarter takes about two seconds on an ST as well as on a Mac. What it shows about them:

| nice | a turn | |
|---|---|---|
| -10 | 40 ms | HIGH |
| 0 | 20 ms | NORMAL |
| 5 | 10 ms | LOW |
| 10 | 5 ms | LOWER |
| 20 | when nobody else wants to run | IDLE |

A thread with a nice value below 0 that wakes up from a wait cuts the turn of whoever computes short. That is right for sound. The thread that waits for each fiftieth of a second in `full_wait`
should stay at 0: with -6 it ended all turns after 20 ms at the latest, and the priorities of the others hardly made a difference.

**Sprites and the blitter.** `BLIT.H` draws sprites 16 or 32 dots wide into such a page. The game makes a list, and one call does all of it, with the blitter if the machine has one and the user has it switched on, otherwise with the processor; the pictures are the same.

```c
n = 0;
for (each old place) n = blit_wipe(list, n, page, x, y, 16, 16);
for (each new one) n = blit_sprite(list, n, page, x, y, ship, 16, 16);
blit_run(list, n);
```

![Balloons (simulated)](images/balloons.png)

Over a background (`examples/balloons`) it is `blit_back(list, n, page, background, x, y, 16, 16)` instead of `blit_wipe`: it fetches the piece from another page of 32000 bytes that has nothing else.
That page has to be in ST memory (`Mxalloc(32000, 0)`), or the processor does it. Key B in the example changes between the two, and + and - change how many balloons there are.
`blit_fill(list, n, page, x, y, width, lines, colour)` is a rectangle of any width up to the page's, for bars and graphs; the colour is 0 to 15, as the bits are in the screen's memory (not a pen of the VDI).
Without `FULL.H` the page can be 160 bytes a line of ST memory of your own, that `vro_cpyfm` then copies into a window on a screen of 16 colours.
`full_text` writes capital letters and digits into a page, for a score or a line of help.

A program should not touch the blitter's registers itself: the VDI and other programs use it, too, and nothing in the system keeps two of them apart. `blit_run` does.

Each of the three pages of `FULL.H` still has what was drawn there three pictures ago, so a game remembers for each page (`full_page_number`) what it has to wipe. Between `full_open` and `full_close` there must be no windows, alerts or VDI calls.

### Several languages in one program

A form calls its routines by name, so each of them can be written in C, assembler or BASIC, whichever suits it. If a project has
files in more than one, a double-click on an object asks where its new routine is to go. *Project > Events* chooses the
language too, also for a routine that is there already. The same routine in two files is an error.

They all call each other by name: C and assembler as usual, `DECLARE` in BASIC for routines of the others, `EXPORT` for those
that the others may call. `f->data` belongs to your C or assembler routines; BASIC's `DOCUMENT` variables have a place of their own.

### GEM itself

Nothing is hidden: the library is a layer above GEM, not a wall. `f->win` is the AES's window, and `FORMLOW.H` has `app_vdi`,
the VDI handle, and hooks for events of windows that you open yourself. In a Draw routine `draw_origin(&x, &y)` says where 0,0
is on the screen; after that VDI and `draw_` calls can be mixed. `GEM.H` has the usual AES and VDI calls, and for the others
`aes_call` and `vdi_call`, which take the number of the call and arrays of your own. No global arrays are involved.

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

It is C99 without variable-length arrays; `[n] =` in the list of a global array has to go upwards. `int` is 32 bits. The calls of GEM and TOS
are in `LIB\GEM.H` and `LIB\TOS.H`.

### Names of forms and objects

The form `info` is the global `frm_info` in C, so other routines say `form_show(&frm_info)`. Its object `button1` is `info_button1`. Capitals count: a form
called `CDRIVE` is `frm_CDRIVE`. All of them are declared in `FORMS.H`, which SpIDE writes anew at each build; every C file of the
project needs `#include "FORMS.H"`, and no other header for that.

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
| `THEME`, `THEME name look` | tells or changes the theme, if the program has them |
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
    make project PRJ=dir/NAME.PRJ WITH=keyboard,looks WITHOUT=hints

In SpIDE on the Atari the same choice is in *Project > Settings*: tick or clear the parts, then *Build*. `WITH` and `WITHOUT` decide about parts of the library, whatever the project says: `hints`, `keyboard`, `themes`, `looks`, `glass`, `svg`. So one project gives a small program for an ST
and one with all of them for SpriNTtoMac. Menu entries that need a missing part are left out. With `SPIDE_CPU=68000` in the environment or on the command line, as programs with a version for each processor have it, `spform` leaves out `hints`, `looks`, `glass` and `svg` by itself; the themes stay. `make spide-mac` makes such a SpIDE, in `atari-mac/`.

Or use the tools by themselves:

    spasm -Ftos -o HELLO.TOS hello.s
    spcc -Llib -o build.s prog.c more.s && spasm -align -Ftos -o PROG.TOS build.s

`spasm` takes the options and source syntax of `vasmm68k_mot`; `spasm -h` lists them. `spcc` turns C files into one assembler
file, together with the parts of the library that they use; `.s` files are included. `-m68030`, `-m68030 -m68882` and
`-m68040` choose another processor. The README has the details.

## 11. Programs for PC GEM

The same project can become a program for a PC: for GEM there (GEM/3, FreeGEM, OpenGEM), or for DOS if it is a text program. In *File > New project...* or
*Project > Settings...* choose under *Runs on*:

| | |
|---|---|
| PC GEM, 8086 | every PC; the program has 16-bit code with far calls and must fit into 640 KB, which suits small programs |
| PC GEM, 386 | 32-bit code in protected mode: no such limits. The PC needs a 386 and a DPMI host (Doze has one; on a real PC for example CWSDPMI, which is not ours and not included) |
| PC GEM, 386+387 | the same, with the arithmetic unit for `double` |

In the project's file that is `cpu 8086`, `cpu 386` or `cpu 386+387`. *Build* then uses `SPCC86` and `SPASM86` instead of `SPCC` and `SPASM`, and makes `NAME.APP`, or
`NAME.EXE` if it is a text program. These are programs of their own: the Atari's compiler has not grown by them.

**Trying it in Doze.** Doze, the PC emulator for the Atari, shows a folder as the PC's drive D:. A program for a PC is copied there when it is built: into `DRIVE_D` in the folder `DOZE`
beside SpIDE's, or into the folder that you name under *File > Preferences...*. *Run* starts Doze if the system can run several programs; in OpenGEM open drive D: and then the program.

**What is different there**

- `int` has 32 bits and `short` 16, as on the Atari; numbers in memory have their low byte first. Files with binary numbers need care, `.IMG` pictures are taken care of.
- Assembler is Intel's: `mov eax, [ebx+4]`. A file `NAME.S` of the project is replaced by `NAME.A86` if there is one, or by `NAME.C86`, the same in C.
  For a 386 a routine keeps `ebx`, `esi`, `edi` and `ebp`, and finds its arguments from `[esp+4]` on. For an 8086 it is called far, keeps `si`, `di`, `bp` and `ds`, has its
  arguments from `[bp+6]` on after `push bp` and `mov bp, sp`, and gives its result in `dx:ax`.
- In C `__MSDOS__` is defined, with `__i386__` or `__I86__`. `TICKS200` and `COOKIE_JAR` of `tos.h` do the right thing on both.
- GEMDOS's calls are there, on top of DOS. There are no threads, no MiNT, no sound, no `BLIT.H` and no `FULL.H`, no see-through windows and no SVG. The debugger is for the Atari only.
- Names of files are 8.3.
- The form library looks like FreeGEM's own dialogs (the theme *PC GEM*), if the project has themes.

**SpIDE on the PC.** `make pc` makes the folder `pc`: SpIDE for PC GEM with all four tools, for a 386 with about 16 MB. It builds for the PC and for the Atari, and has built itself.

**From the command line**

```
bin/spcc86 -m32 -Llibpc -Llib -o hello.s hello.c        (-m16 for an 8086, -m387)
bin/spasm86 -Fdos32 -o HELLO.EXE hello.s                (-Fdos16, -Fbin; -stack=bytes, -map=file)
make project PRJ=dir/NAME.PRJ PC=386
```

Everything in such a program is ours and under the MIT licence: the start code, the DPMI loader, the C library and the bindings to GEM were written for it, after the published descriptions
of DOS, DPMI and GEM. Nothing in it comes from DJGPP, Open Watcom or FreeGEM.

### Programs for SpriNTtoDOS

SpriNTtoDOS is SpriNT for a PC, on top of FreeDOS. Its programs have 32 bits, need no DPMI host, and call the same GEMDOS as on the Atari
(processes, pipes, signals and threads included), so the library's own sources for the Atari are used where they can be. There is no target
for it in SpIDE yet, and no GEM; text programs are made with the tools:

    bin/spcc86 -m32 -msprint -Llibpc -Llib -o hello.s hello.c
    bin/spasm86 -Fsprint -Ilibpc -Ilib -o HELLO.TTP hello.s

`-stack=bytes` is the stack, 64 KB without it, and `-flags=number` what is in the program's header. In C, `__SPRINT__` is defined
besides `__MSDOS__`. `-org=address` is for kernels: a program with `-Fdos32` or `-Fbin` is made for that address, and `__image_bss`,
`__image_size` and `__image_all` say where its parts are.

### Native programs for SpriNTtoMac

The target *Native, on SpriNTtoMac* makes the program for the 68000 and, in the same file, one for the computer's own processor. See [NATIVE.md](NATIVE.md).

## 12. Known limits

- **What has been tried where.** Everything runs in the project's own simulator. Under MultiTOS in Hatari (STE, TOS 2.06,
  monochrome, 14 MB), SpIDE's test script passed: dialogs, alerts, file selectors, the editor, a background build and the
  widget demo. **The debugger, bigger system fonts, the colour screen and real hardware are still to be tried.**
- **Memory.** MultiTOS with 4 MB did not start in our tests, before SpIDE came into play, so SpIDE has not been tried there
  yet.
- A project has room for 60 files and a menu of 149 entries, titles and lines included; a form has room for 60 objects.
- An open menu or combo box list holds the screen while it is down, as menus always do.

## Licence

SpIDE, spasm, spcc and this manual are under the [MIT licence](../LICENSE), (c) 2026 Francis C Bullen. The programs you make
with them are yours.
