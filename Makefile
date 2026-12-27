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
LIB_C   := $(wildcard lib/*.c)
LIB_PRE := $(LIB_C:.c=.lib)
LIB_ALL := $(filter-out %.lib,$(wildcard lib/*)) $(LIB_PRE)
IDE_ALL := $(wildcard ide/*)
LIBDIR  := $(CURDIR)/lib
TOS     := bin/spasm -quiet -nosym -Ftos -tos-flags=7

.PHONY: all tools library atari spide spide-mac spasm-ttp spcc-ttp atari-files project test install clean
all: tools atari

# ---- for this computer ----
tools: bin/spasm bin/spcc bin/spform
bin/spasm: $(SPASM_C) $(wildcard src/*.h)
	@mkdir -p bin
	$(CC) -std=c99 $(CFLAGS) -o $@ $(SPASM_C)
bin/spcc: $(SPCC_C) cc/cc.h $(FPLIB)
	@mkdir -p bin
	$(CC) -std=c99 $(CFLAGS) -o $@ $(SPCC_C)
bin/spform: ide/spform.c ide/proj.c ide/proj.h
	@mkdir -p bin
	$(CC) -std=c99 $(CFLAGS) -o $@ ide/spform.c ide/proj.c

# ---- the library's C modules, ready compiled ----
library: $(LIB_PRE)
lib/%.lib: lib/%.c bin/spcc $(wildcard lib/*.h)
	bin/spcc -quiet -Llib -mklib $(notdir $<)

# ---- the Atari programs ----
atari: spide spasm-ttp spcc-ttp atari-files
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

# ---- any project made with SpIDE ----
PRJDIR := $(dir $(PRJ))
PRJOUT = $(basename $(PRJ)).$(shell grep -q "^kind accessory" "$(PRJ)" && echo ACC || { grep -Eq "^(forms 1|kind gem)" "$(PRJ)" && echo PRG || echo TOS; })
project: tools $(LIB_ALL)
	@test -f "$(PRJ)" || { echo 'usage: make project PRJ=dir/NAME.PRJ [DEBUG=1]'; exit 1; }
	bin/spform "-L$(LIBDIR)" $(PARTS) $(if $(DEBUG),-g) "$(PRJ)"
	bin/spcc "@$(PRJDIR)BUILD.RSP"
	bin/spasm -quiet -align -Ftos $(if $(DEBUG),"-dbg=$(PRJDIR)BUILD.DBG") -o "$(PRJOUT)" "$(PRJDIR)BUILD.S"
	@ls -l "$(PRJOUT)"

# ---- tests, all of them on the simulated Atari; the compiler's for every processor ----
build/emu68: $(wildcard tests/emu/*.c) $(wildcard tests/emu/*.h)
	@mkdir -p build
	$(CC) -std=gnu99 -O2 -w -o $@ $(wildcard tests/emu/*.c) -lm
test: tools $(LIB_PRE) build/emu68
	python3 -W ignore tests/run_tests.py bin/spasm
	for c in 68000 68030 68030fpu 68040; do echo "spcc for the $$c:"; SPCC_TARGET=$$c python3 -W ignore tests/run_cc_tests.py bin/spcc bin/spasm build/emu68 && SPCC_TARGET=$$c python3 -W ignore tests/run_bas_tests.py bin/spcc bin/spasm build/emu68 || exit 1; done
	python3 -W ignore tests/run_gui_tests.py bin/spasm bin/spcc bin/spform build/emu68

install: tools $(LIB_PRE)
	mkdir -p "$(PREFIX)/bin" "$(PREFIX)/share/spasm/lib"
	cp bin/spasm bin/spcc bin/spform "$(PREFIX)/bin/"
	cp lib/* "$(PREFIX)/share/spasm/lib/"
	@echo "The library is in $(PREFIX)/share/spasm/lib: spcc -L$(PREFIX)/share/spasm/lib"
clean:
	rm -rf bin build atari-68030 atari-68882 atari-68040
