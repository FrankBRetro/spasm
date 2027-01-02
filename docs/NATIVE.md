# Native programs

SpriNTtoMac can run programs for the computer's own processor, as processes of SpriNT beside those for the 68030. (SpriNTtoMac's
`doc/NATIVE-PROGRAMS.txt` describes how.) SpIDE makes such programs from the same project. **One file holds both versions**: an Atari
runs the one for the 68000, SpriNTtoMac takes the native one.

SpIDE has no code generator for ARM64. The native version comes from the computer's own C compiler, through `native/ncc.sh` of SpriNTtoMac.

## How to make one

**With `make`**, in spasm's folder on the Mac:

    make project PRJ=dir/NAME.PRJ NATIVE=../SpriNTtoMac/native

The project can have any Atari target. `NATIVE` adds the native version behind the 68k program, in the same file.

**In SpIDE**, under SpriNTtoMac. Once, on the Mac:

    make native-tool NATIVE=../SpriNTtoMac/native

This puts three files into `atari/`; they belong beside `SPIDE.PRG`:

| File | What it is |
|---|---|
| `NATIVE.TTP` | the tool that SpIDE starts; a native program itself, so SpriNTtoMac has to allow those |
| `NATIVE.SH` | the script that calls `ncc.sh` |
| `NATIVE.CFG` | its first line is where `ncc.sh` is, with the Mac's name for it |

Then choose *Project, Settings, Runs on: Native, on SpriNTtoMac*. Build compiles and assembles the 68000 version as always, and the native one
after it. Errors of the computer's compiler are in the output window like the others.

The first native build also makes the library (`libspide.a`, in the computer's temporary folder), again only when a file of it has changed.

## What to watch in your own C

A pointer and a `long` have 64 bits in the native version, an `int` 32 (16 on the 68000).

- Use `int32_t` and `uint32_t` from `stdint.h` wherever a size is fixed: files, shared memory, structures of the system.
- A pointer that has to be a number goes into an `intptr_t`, never into a `long` or `int`. `spcc -w64` warns of each such cast: *a pointer
  is stored in a long or int*. SpIDE switches it on for the target Native; for other targets it stays quiet, because there the
  cast is right and GEM programs are full of it. (A pointer put into a number without a cast has always had a warning.)
- Numbers in files that are written as they are in memory have the other byte order.
- An address for another program (in a message, or a structure in shared memory) has 32 bits always. `addr.h` has `ADDR_OF(p)` and
  `PTR_AT(a)` for it, and `GET_W`, `GET_L`, `SET_W`, `SET_L` for what is in shared memory. Only memory from `Malloc` or `Mxalloc` has such an
  address. On an Atari they cost nothing.
- `__SPRINT64__` is defined in the native version only.
- A file `NAME.S` is for the 68000. The native version takes `NAME.C64` instead, the same in C; without it the build says so.

## What does not work in a native version yet

BASIC files, full-screen programs (`FULL.H`, `BLIT.H`), and SpIDE's debugger, which debugs the 68000 version. The library's sound, threads
and a desktop's own drawing compile, but have not been tried.

## What the library needs from SpriNTtoMac

The library calls GEM through one function, which SpriNTtoMac's `native/lib` has to supply:

    int gemtrap(void *pb, int which);       /* which: 200 for the AES, 0x73 for the VDI */

`pb` is an array of pointers, as the parameter block on an Atari, but native ones: for the AES *control, global, intin, intout, addrin, addrout*;
for the VDI *control, intin, ptsin, intout, ptsout*, and for raster copies the two `MFDB`s in `pb[5]` and `pb[6]`. Addresses in
*addrin* are native pointers as well. All numbers are in the computer's own byte order. The result is *intout[0]* for the AES and the handle for the VDI.

These calls of `tos.h` were not in `native/lib` when this was written, with their structures in the computer's byte order: `Prenice`, `Psetpgrp`,
`Pwaitpid`, `Psignal`, `Fxattr`, `Dpathconf`, `Fsetdta`, `Fgetdta`, `Fsfirst`, `Fsnext`, `Fdatime`, `Finstat`, `Fdup`, `Fforce`, `Dosound`.
The linker names what a program lacks. Text programs that need none of them build and run as they are.

## Tests

`make testnative` compiles the library with 64 bits and the compiler's checks for addresses and undefined behaviour, and runs
example programs against a small stand-in for SpriNT (`tests/native/mock.c`). That is not SpriNTtoMac, and not an ARM processor.
