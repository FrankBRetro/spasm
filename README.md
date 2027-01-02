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
    make spide-mac        SpIDE for SpriNTtoMac: keyboard control, other systems' looks and see-through windows, in atari-mac/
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

C99 without variable-length arrays; `[n] =` in the list of a global array has to go upwards. `int` is 32 bits, `short`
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

spcc also compiles BASIC in the style of GFA-BASIC, with forms and documents (new, and so far only tested in the simulator): see [docs/BASIC.md](docs/BASIC.md) and `examples/basic`.

## SpIDE

[docs/TUTORIAL.md](docs/TUTORIAL.md) walks through a small program of every kind, [docs/MANUAL.md](docs/MANUAL.md) is the manual, with pictures; `ide/SPIDE.TXT` is the short one that comes with it. Projects are assembler, C or both, each with or without forms. Project (`.PRJ`) and form
(`.FRM`) files are plain text, and `spform` turns them into program source on the Mac too:

    make project PRJ=tests/gui/DEMO.PRJ       # with DEBUG=1 for the debugger; or step by step:
    spform -Llib DEMO.PRJ && spcc @BUILD.RSP && spasm -align -Ftos -o DEMO.PRG BUILD.S

Programs made with it are friendly to MultiTOS and other multitasking systems. Dialogs, alerts and file selectors can be
ordinary windows, waiting or not, and `app_poll` keeps a program alive during long work. Besides the GEM objects there are
combo boxes, spin boxes, sliders, progress bars and tabs (`lib/widget.c`), tables, tool bars, dates and pages. A program can have a
background of its own with icons, and windows that show folders, with drag and drop: *New project*,
*Window + background*. `examples` has a calculator, a clock, a calendar and a small desktop, and [apps](apps/README.md) shows what SpriNT's threads and
priorities are good for. All are drawn by the VDI and AES, inside the
window's visible rectangles, never straight to the screen. Sizes follow the system's font, proportional ones included.

SpIDE has a STREX port, `SPIDE.1`, for REXX scripts: they can open, build and run projects and work the dialogs. Any program made
with it can have one too (`lib/strex.h`), which makes it testable by script.

The look follows the style guides in the Atari Compendium and tos.hyp. Where they differ (closing a window), SpIDE uses
Control-U to close and Control-W for the next window, as most later programs do.

## PC GEM

SpIDE also builds its projects for PCs with GEM (GEM/3, FreeGEM, OpenGEM): 16-bit programs for every PC and 32-bit ones for a 386 with a DPMI host. `spcc86` and `spasm86` are programs of their own for
that, and `libpc` has what the library needs there. SpIDE itself runs on PC GEM, too (`make pc`), and has built itself there. See the manual, chapter 11.

## Native programs

A project can have a 64-bit version for the computer's own processor in the same file, which SpriNTtoMac runs beside its 68030 programs. SpriNTtoMac's `native/spide/build.sh` and the
computer's own compiler make it; see [docs/NATIVE.md](docs/NATIVE.md).

## What has been tested, and where

`tests/strex/SPTEST.REX` tests SpIDE and the widget demo on a real AES: `scripts/install-spide.command` puts it on a Hatari
drive, then run it there with STREX's `RX.PRG`. `tests/strex/bridge.py RX` runs the same script on the simulated Atari, with
the interpreter from STREX's host build.

The tests run on a 68000 interpreter with simulated GEMDOS and GEM (`tests/emu`), with several system fonts and
a mode that fails any program that stops the others with an alert, a dialog or the file selector, including the assembler and compiler
rebuilding themselves there, bit for bit, and the compiler's tests run for all four processors. The simulated FPU
calculates with doubles, so a real 68882's own functions have not been measured.

On 23 December 2026 `SPTEST.REX` passed all its 79 checks under MultiTOS (MiNT 1.0, a patched MINTNP.PRG) with TOS 2.06 in
Hatari, a 14 MB STE at 32 MHz in monochrome: windowed dialogs, alerts and file selectors, two programs beside each other, the
editor, and a build in the background, during which SpIDE answered within half a second. **Not yet tried there or on a real
Atari:** the debugger's exception handling (above all with memory protection and on a 68030 or 68040), system fonts other than
8 x 16, the 4-colour screen, 4 MB or less with MultiTOS, and programs with the FPU. Nor the look-up, the list of
events, the brace styles, About and Preferences as forms, menu entries that open forms, pictures, forms that can be sized, and everything about
backgrounds, icons, tables, folders, tool bars, dates and tool windows, long file names, the Inspector, *Insert action*, window events, and forms that scroll: those are newer than that run.

The widget demo in `tests/gui/widgets` takes about 250 million instructions to build, four fifths of them in the assembler:
two minutes on that 32 MHz machine, so some eight minutes on an 8 MHz ST (estimated). It needs about 2 MB. `examples/desktop`
needs 3 MB to build.

## Licence

MIT, (c) 2026 Francis C Bullen: see [LICENSE](LICENSE). It covers everything here, the manual and its pictures included. The
programs you make with these tools are yours; the small part of the library that ends up in them is under the same licence.
