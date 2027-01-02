# spasm, spcc and SpIDE from the command line
#
#   make                 everything: the tools for this computer (bin/) and the Atari programs (atari/)
#   make tools           bin/spasm, bin/spcc and bin/spform only
#   make atari           the Atari programs only; or one of them: make spide, make spasm-ttp, make spcc-ttp
#   make atari CPU=68030 the same for another processor, in atari-68030/ (68030, 68882 or 68040)
#   make project PRJ=dir/NAME.PRJ [DEBUG=1]     any SpIDE project, as Build in SpIDE does it: dir/NAME.PRG or .TOS
#   WITH=keyboard,looks WITHOUT=themes   with spide or project: parts of the form library that go into the program, or not, whatever the
#                        project says (hints, keyboard, themes, looks, glass, svg)
#   make spide-mac       SpIDE for SpriNTtoMac, in atari-mac/: for the 68030, with keyboard control and the looks of other systems,
#                        which would be too much for a small ST. The sources are the same
#   make test            all the tests (needs python3)
#   make install         copies the tools and the library below PREFIX (/usr/local)
#   make clean

CC      ?= cc
CFLAGS  ?= -O2
PREFIX  ?= /usr/local
CPU     ?= 68000

FLAGS_68000 :=
FLAGS_68030 := -m68030
FLAGS_68882 := -m68030 -m68882
FLAGS_68040 := -m68040
CPUFLAGS    := $(FLAGS_$(CPU))
ifeq ($(filter $(CPU),68000 68030 68882 68040),)
$(error CPU is 68000, 68030, 68882 or 68040)
endif
OUT := atari$(if $(filter-out 68000,$(CPU)),-$(CPU))
TMP := build/$(CPU)
PARTS := $(if $(WITH),-with=$(WITH)) $(if $(WITHOUT),-without=$(WITHOUT))

SPASM_C := $(wildcard src/*.c)
SPCC_C  := $(wildcard cc/*.c)
FPLIB   := lib/fp.c lib/fpconv.c
LIB_C   := $(filter-out lib/nativert.c,$(wildcard lib/*.c))
LIB_PRE := $(LIB_C:.c=.lib)
LIB_ALL := $(filter-out %.lib,$(wildcard lib/*)) $(LIB_PRE)
IDE_ALL := $(wildcard ide/*)
LIBDIR  := $(CURDIR)/lib
TOS     := bin/spasm -quiet -nosym -Ftos -tos-flags=7

.PHONY: all tools pctools pc library atari spide spide-mac spasm-ttp spcc-ttp atari-files project test testpc install clean
all: tools pctools atari

# ---- for this computer ----
# spcc86 and spasm86 make programs for PCs: spcc's front end with another back end, and an assembler of their own
CC86_C  := cc/cc.c cc/pp.c cc/parse.c cc/bas.c cc/fp.c $(wildcard cc86/*.c)
LIBPC   := $(wildcard libpc/*)
pctools: bin/spasm86 bin/spcc86
bin/spasm86: src86/asm86.c
	@mkdir -p bin
	$(CC) -std=c99 $(CFLAGS) -o $@ src86/asm86.c
bin/spcc86: $(CC86_C) cc/cc.h cc86/gen86.h $(FPLIB)
	@mkdir -p bin
	$(CC) -std=c99 $(CFLAGS) -DSPCC86 -o $@ $(CC86_C)
tools: bin/spasm bin/spcc bin/spform
bin/spasm: $(SPASM_C) $(wildcard src/*.h)
	@mkdir -p bin
	$(CC) -std=c99 $(CFLAGS) -o $@ $(SPASM_C)
bin/spcc: $(SPCC_C) cc/cc.h $(FPLIB)
	@mkdir -p bin
	$(CC) -std=c99 $(CFLAGS) -o $@ $(SPCC_C)
bin/spform: ide/spform.c ide/proj.c ide/proj.h
	@mkdir -p bin
	$(CC) -std=c99 $(CFLAGS) -DNATIVE_PROGRAMS -o $@ ide/spform.c ide/proj.c

# ---- the library's C modules, ready compiled ----
library: $(LIB_PRE)
lib/%.lib: lib/%.c bin/spcc $(wildcard lib/*.h)
	bin/spcc -quiet -Llib -mklib $(notdir $<)

# ---- the Atari programs ----
atari: spide spasm-ttp spcc-ttp pc-ttp atari-files
spide: $(OUT)/SPIDE.PRG
spide-mac:
	$(MAKE) spide atari-files CPU=68030 WITH=hints,keyboard,themes,looks,glass OUT=atari-mac TMP=build/mac
spasm-ttp: $(OUT)/SPASM.TTP
spcc-ttp: $(OUT)/SPCC.TTP
$(OUT)/SPASM.TTP: $(SPASM_C) $(wildcard src/*.h) $(LIB_ALL) bin/spasm bin/spcc
	@mkdir -p $(OUT) $(TMP)
	bin/spcc -quiet -Llib $(CPUFLAGS) -o $(TMP)/spasm.s $(SPASM_C)
	$(TOS) -DSTACK=49152 -o $@ $(TMP)/spasm.s
$(OUT)/SPCC.TTP: $(SPCC_C) cc/cc.h $(LIB_ALL) bin/spasm bin/spcc
	@mkdir -p $(OUT) $(TMP)
	bin/spcc -quiet -Llib $(CPUFLAGS) -o $(TMP)/spcc.s $(SPCC_C)
	$(TOS) -DSTACK=49152 -o $@ $(TMP)/spcc.s
pc-ttp: $(OUT)/SPASM86.TTP $(OUT)/SPCC86.TTP
$(OUT)/SPASM86.TTP: src86/asm86.c $(LIB_ALL) bin/spasm bin/spcc
	@mkdir -p $(OUT) $(TMP)
	bin/spcc -quiet -Llib $(CPUFLAGS) -o $(TMP)/spasm86.s src86/asm86.c
	$(TOS) -DSTACK=49152 -o $@ $(TMP)/spasm86.s
$(OUT)/SPCC86.TTP: $(CC86_C) cc/cc.h cc86/gen86.h $(LIB_ALL) bin/spasm bin/spcc
	@mkdir -p $(OUT) $(TMP)
	bin/spcc -quiet -Llib $(CPUFLAGS) -DSPCC86 -Icc -Icc86 -o $(TMP)/spcc86.s $(CC86_C)
	$(TOS) -DSTACK=49152 -o $@ $(TMP)/spcc86.s
# SpIDE is a SpIDE project: a copy with the file names an Atari would show
$(OUT)/SPIDE.PRG: $(IDE_ALL) $(LIB_ALL) bin/spasm bin/spcc bin/spform $(TMP)/parts
	@mkdir -p $(OUT) $(TMP)/ide
	@for f in ide/*; do n=$$(basename $$f); case $$n in *.c) n=$$(echo $$n | tr a-z A-Z);; esac; cp $$f $(TMP)/ide/$$n; done
	bin/spform "-L$(LIBDIR)" $(PARTS) $(TMP)/ide/SPIDE.PRJ
	bin/spcc $(CPUFLAGS) @$(TMP)/ide/BUILD.RSP
	$(TOS) -DSTACK=24576 -o $@ $(TMP)/ide/BUILD.S
# changes when other parts are wanted
$(TMP)/parts: FORCE
	@mkdir -p $(TMP); echo "$(PARTS)" | cmp -s - $@ || echo "$(PARTS)" > $@
FORCE:
atari-files: $(LIB_ALL)
	@mkdir -p $(OUT)/LIB
	@cp ide/SPIDE.TXT LICENSE $(OUT)/
	@for f in lib/*; do cp $$f $(OUT)/LIB/$$(basename $$f | tr a-z A-Z); done
	@mkdir -p $(OUT)/LIBPC
	@for f in libpc/*; do cp $$f $(OUT)/LIBPC/$$(basename $$f | tr a-z A-Z); done

# ---- SpIDE and all tools for PC GEM: a 386 and a DPMI host. The folder pc is what the PC needs ----
PCOUT := pc
PCCC = bin/spcc86 -quiet -m32 -Llibpc -Llib
PCAS = bin/spasm86 -quiet -Fdos32 -stack=262144 -Ilibpc -Ilib
pc: tools pctools
	@mkdir -p $(PCOUT)/LIB $(PCOUT)/LIBPC $(TMP)/pc $(TMP)/pcide
	$(PCCC) -o $(TMP)/pc/spasm86.s src86/asm86.c
	$(PCAS) -o $(PCOUT)/SPASM86.EXE $(TMP)/pc/spasm86.s
	$(PCCC) -DSPCC86 -Icc -Icc86 -o $(TMP)/pc/spcc86.s $(CC86_C)
	$(PCAS) -o $(PCOUT)/SPCC86.EXE $(TMP)/pc/spcc86.s
	$(PCCC) -Isrc -o $(TMP)/pc/spasm.s $(SPASM_C)
	$(PCAS) -o $(PCOUT)/SPASM.EXE $(TMP)/pc/spasm.s
	$(PCCC) -Icc -o $(TMP)/pc/spcc.s $(SPCC_C)
	$(PCAS) -o $(PCOUT)/SPCC.EXE $(TMP)/pc/spcc.s
	@for f in ide/*; do n=$$(basename $$f); case $$n in *.c) n=$$(echo $$n | tr a-z A-Z);; esac; cp $$f $(TMP)/pcide/$$n; done
	$(MAKE) project PRJ=$(TMP)/pcide/SPIDE.PRJ PC=386
	@cp $(TMP)/pcide/SPIDE.APP ide/SPIDE.TXT LICENSE $(PCOUT)/
	@for f in lib/*; do cp $$f $(PCOUT)/LIB/$$(basename $$f | tr a-z A-Z); done
	@for f in libpc/*; do cp $$f $(PCOUT)/LIBPC/$$(basename $$f | tr a-z A-Z); done
	@ls -l $(PCOUT)

# ---- NATIVE.TTP, with which SpIDE makes native programs: it is one itself. NATIVE: SpriNTtoMac's folder native. See docs/NATIVE.md ----
native-tool:
	@test -f "$(NATIVE)/ncc.sh" || { echo 'usage: make native-tool NATIVE=../SpriNTtoMac/native'; exit 1; }
	@mkdir -p $(OUT)
	sh "$(NATIVE)/ncc.sh" $(OUT)/NATIVE.TTP native/native.c ide/proj.c -D_GNU_SOURCE -DNATIVE_PROGRAMS -w
	cp scripts/native.sh $(OUT)/NATIVE.SH
	@echo "$(abspath $(NATIVE))/ncc.sh" > $(OUT)/NATIVE.CFG
	@ls -l $(OUT)/NATIVE.*
.PHONY: native-tool

# ---- any project made with SpIDE ----
# PC=8086, 386 or 386+387: for PC GEM, whatever the project says
# NATIVE=../SpriNTtoMac/native: with a version for this computer's own processor in the same file, see docs/NATIVE.md
PRJDIR := $(dir $(PRJ))
PRJPC = $(basename $(PRJ)).$(shell grep -Eq "^(forms 1|kind gem)" "$(PRJ)" && echo APP || echo EXE)
PRJOUT = $(basename $(PRJ)).$(shell grep -q "^kind accessory" "$(PRJ)" && echo ACC || { grep -Eq "^(forms 1|kind gem)" "$(PRJ)" && echo PRG || echo TOS; })
ifeq ($(origin PC),default)
PC :=                                            # make knows one of its own, the Pascal compiler
endif
ifneq ($(strip $(PC)),)
project: tools pctools $(LIB_ALL)
	@test -f "$(PRJ)" || { echo 'usage: make project PRJ=dir/NAME.PRJ PC=386'; exit 1; }
	bin/spform "-L$(LIBDIR)" $(PARTS) -cpu=$(PC) "$(PRJ)"
	bin/spcc86 "@$(PRJDIR)BUILD.RSP"
	bin/spasm86 -quiet $(if $(filter 8086,$(PC)),-Fdos16 -stack=20480,-Fdos32 -stack=65536) "-I$(PRJDIR)" -o "$(PRJPC)" "$(PRJDIR)BUILD.S"
	@ls -l "$(PRJPC)"
else
project: tools $(LIB_ALL)
	@test -f "$(PRJ)" || { echo 'usage: make project PRJ=dir/NAME.PRJ [DEBUG=1]'; exit 1; }
	bin/spform "-L$(LIBDIR)" $(PARTS) $(if $(DEBUG),-g) $(if $(NATIVE),-native) "$(PRJ)"
	bin/spcc "@$(PRJDIR)BUILD.RSP"
	bin/spasm -quiet -align -Ftos $(if $(DEBUG),"-dbg=$(PRJDIR)BUILD.DBG") -o "$(PRJOUT)" "$(PRJDIR)BUILD.S"
	$(if $(NATIVE),sh scripts/native.sh "$(NATIVE)/ncc.sh" "$(LIBDIR)" "$(PRJDIR)" "$(PRJOUT)" "$(PRJOUT)")
	@ls -l "$(PRJOUT)"
endif

# ---- tests, all of them on the simulated Atari; the compiler's for every processor ----
build/emu68: $(wildcard tests/emu/*.c) $(wildcard tests/emu/*.h)
	@mkdir -p build
	$(CC) -std=gnu99 -O2 -w -o $@ $(wildcard tests/emu/*.c) -lm
test: tools $(LIB_PRE) build/emu68
	python3 -W ignore tests/run_tests.py bin/spasm
	for c in 68000 68030 68030fpu 68040; do echo "spcc for the $$c:"; SPCC_TARGET=$$c python3 -W ignore tests/run_cc_tests.py bin/spcc bin/spasm build/emu68 && SPCC_TARGET=$$c python3 -W ignore tests/run_bas_tests.py bin/spcc bin/spasm build/emu68 || exit 1; done
	python3 -W ignore tests/run_gui_tests.py bin/spasm bin/spcc bin/spform build/emu68

# the library as the computer's own compiler makes it, 64 bits, with sanitizers and a small stand-in for SpriNTtoMac's library
testnative: tools
	python3 -W ignore tests/run_native_tests.py

# the PC's tools. DOZE: the folder of Doze's sources, whose PC runs what the compiler has made (built with its tests/build.sh)
DOZE ?= ../Doze
testpc: pctools
	python3 -W ignore tests/run_asm86_tests.py bin/spasm86
	for c in pc32 pc387 pc16; do echo "spcc86, $$c:"; DOZE="$(abspath $(DOZE))" SPCC_TARGET=$$c python3 -W ignore tests/run_cc_tests.py bin/spcc86 bin/spasm86 tests/pcrun.py || exit 1; done

install: tools $(LIB_PRE)
	mkdir -p "$(PREFIX)/bin" "$(PREFIX)/share/spasm/lib"
	cp bin/spasm bin/spcc bin/spform "$(PREFIX)/bin/"
	cp lib/* "$(PREFIX)/share/spasm/lib/"
	@echo "The library is in $(PREFIX)/share/spasm/lib: spcc -L$(PREFIX)/share/spasm/lib"
clean:
	rm -rf bin build pc atari-68030 atari-68882 atari-68040
