# Native programs

SpriNTtoMac can run programs for the computer's own processor, as processes of SpriNT beside those for the 68030. (SpriNTtoMac's
`doc/NATIVE-PROGRAMS.txt` describes how.) SpIDE makes such programs from the same project. **One file holds both versions**: an Atari
runs the one for the 68000, SpriNTtoMac takes the native one.

SpIDE has no code generator for ARM64. The native version comes from the computer's own C compiler: SpriNTtoMac's `native/spide/build.sh` makes it from the
project, with this library and its own part for GEM and the system's calls.

## How to make one

**With `make`**, in spasm's folder on the Mac:

    make project PRJ=dir/NAME.PRJ NATIVE=../SpriNTtoMac/native

The project can have any Atari target. `NATIVE` adds the native version behind the 68k program, in the same file.

**In SpIDE**, under SpriNTtoMac. Once, on the Mac:

    make tools
    make native-tool NATIVE=../SpriNTtoMac/native

This puts three files into `atari/`; they belong beside `SPIDE.PRG`:

| File | What it is |
|---|---|
| `NATIVE.TTP` | the tool that SpIDE starts; a native program itself, so SpriNTtoMac has to allow those |
| `NATIVE.SH` | the script that calls `build.sh` (`scripts/native.sh`) |
| `NATIVE.CFG` | two lines, with the Mac's own names: SpriNTtoMac's folder `native`, and spasm's folder |

Then choose *Project, Settings, Runs on: Native, on SpriNTtoMac*. Build compiles and assembles the 68000 version as always, and the native one
after it. Errors of the computer's compiler are in the output window like the others.

## What to watch in your own C

A pointer and a `long` have 64 bits in the native version, an `int` 32.

- Use `int32_t` and `uint32_t` from `stdint.h` wherever a size is fixed, and `big.h` for what belongs to the system or to a file of an Atari: a `NUM32`,
  with `BIG32()` and `BIG16()` for the order of its bytes and `SYSTEM_ADDRESS()` for an address that another program is to see. On an Atari they do nothing.
- A pointer that has to be a number goes into an `intptr_t`, never into a `long` or `int`. `spcc -w64` warns of each such cast: *a pointer
  is stored in a long or int*. SpIDE switches it on for the target Native; for other targets it stays quiet, because there the
  cast is right and GEM programs are full of it. (A pointer put into a number without a cast has always had a warning.)
- `__LP64__` and `__SPRINT64__` are defined in the native version only.
- A file `NAME.S` is for the 68000. The native version takes `NAME.C64` instead, the same in C.

## What does not work in a native version

BASIC files, programs that draw on the whole screen themselves (`FULL.H`, `BLIT.H`), ported C with `PORT.H`, and SpIDE's debugger, which debugs the
68000 version.
