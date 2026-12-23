# spasm, spcc and SpIDE

68000 development for the Atari ST, on a Mac and on the Atari itself. MIT licence, and AI projects are explicitly
welcome (AI-WELCOME.md).

| | |
|---|---|
| **spasm** | a 68000-68060 assembler with the options and source syntax of `vasmm68k_mot` |
| **spcc** | a small, portable C compiler that writes assembly for spasm |
| **SpIDE** | a GEM development environment for the Atari: editor, form designer, build, debugger |

    make                  builds bin/ (Mac or Linux) and atari/ (copy that folder to the Atari)
    make spide            one Atari program: spide, spasm-ttp or spcc-ttp
    make atari CPU=68030  the Atari programs for another processor, in atari-68030/
    make project PRJ=dir/NAME.PRJ    any project made with SpIDE, without SpIDE
    make test             runs all the tests (needs python3)
    make install          copies the tools to /usr/local/bin

It needs only a C compiler (on a Mac: `xcode-select --install`). The Atari programs are built by spcc and spasm.

## spasm

    spasm -Ftos -o PROG.PRG prog.s          like vasmm68k_mot; -h lists the options

Output: `bin tos hunk hunkexe elf srec test`. With `-no-opt` instructions are left as written. With optimisation the
result is correct but not promised to be byte for byte what vasm gives. Not there: vasm's other CPUs and syntaxes, its
vobj, a.out and other formats. Unknown options and directives are reported, not ignored.

It was written from the 68000 family's public documentation and the observed behaviour of an assembler already installed
here; vasm's source was not opened. It was written by an AI model (Claude), whose training data may have included
vasm's source, so this is not a formal clean-room development.

## spcc

    spcc -Llib -o prog.s prog.c more.s && spasm -align -Ftos -o PROG.TOS prog.s

C99 without bit-fields, variable-length arrays and designated initialisers. `int` is 32 bits, `short`
16, `long long` 64, `float` 32 and `double` 64. C `name` is assembly `_name`; arguments are on the stack as longs, the result is in d0, and
d3-d7/a2-a6 are kept. Only what a program uses gets into it. After changing a C file in `lib`, run `make`
again: the `.lib` files next to them are the same modules ready compiled.

### Processors

| option | machine | whole numbers | `float` and `double` |
|---|---|---|---|
| (none) | every Atari | 68000 code | by the library |
| `-m68030` | TT, Falcon | 68020 instructions: 32-bit multiply and divide, scaled indexes | by the library |
| `-m68030 -m68882` | with a 68881 or 68882 | the same | by the FPU, `sin` and so on too |
| `-m68040` | 68040 | the same | by the FPU; `sin` and so on in software, since a 68040 has no instructions for them |

The assembler gets the choice from the compiler, so it needs no option. A program for a 68030 or more looks at the machine
first and says so if it is not good enough. Compiled code uses nothing that a 68020 lacks. The library itself is 68000
code, apart from the mathematics on an FPU.

All targets give the same results: IEEE doubles, rounded to nearest, and `float` calculated as `double` and rounded when
it is stored. With an FPU a double is returned in fp0 and fp2-fp7 are kept; without one it is returned in d0-d1. On a
68040, results too small for a normal double need the system's FPU support software, as in any 68040 program.

## SpIDE

`ide/SPIDE.TXT` is its manual. Projects are assembler, C or both, each with or without forms. Project (`.PRJ`) and form
(`.FRM`) files are plain text, and `spform` turns them into program source on the Mac too:

    make project PRJ=tests/gui/DEMO.PRJ       # with DEBUG=1 for the debugger; or step by step:
    spform -Llib DEMO.PRJ && spcc @BUILD.RSP && spasm -align -Ftos -o DEMO.PRG BUILD.S

Programs made with it are friendly to MultiTOS and other multitasking systems. Dialogs, alerts and file selectors can be
ordinary windows, waiting or not, and `app_poll` keeps a program alive during long work. Besides the GEM objects there are
combo boxes, spin boxes, sliders, progress bars and tabs (`lib/widget.c`). All are drawn by the VDI and AES, inside the
window's visible rectangles, never straight to the screen. Sizes follow the system's font, proportional ones included.

The look follows the style guides in the Atari Compendium and tos.hyp. Where they differ (closing a window), SpIDE uses
Control-U to close and Control-W for the next window, as most later programs do.

## What has been tested, and where

The tests run on a 68000 interpreter with simulated GEMDOS and GEM (`tests/emu`), with several system fonts and
a mode that fails any program that stops the others with an alert, a dialog or the file selector, including the assembler and compiler
rebuilding themselves there, bit for bit, and the compiler's tests run for all four processors. The simulated FPU
calculates with doubles, so a real 68882's own functions have not been measured. **Not yet tried on Hatari or on a real Atari.** Try these first there:
windowed dialogs, file selector and alerts under MultiTOS, system fonts other than 8 x 16 and 8 x 8, redrawing and window handling with a real AES, building in the background under MiNT, the debugger's exception
handling (above all with memory protection and on a 68030 or 68040), programs with the FPU, and the 4-colour screen.

A small program with one form takes about 85 million instructions to build: some two minutes on an 8 MHz ST
(estimated), much less on anything faster. It needs about 1.5 MB.
