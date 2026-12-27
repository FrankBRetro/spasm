# Sort Race - Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see ../../LICENSE)
#
#   make            SORTRACE.PRG, for every ST
#   make clean
#
# It is a SpIDE project. The tests are in ../../tests/run_gui_tests.py.

SPASM  ?= ../..
BIN     = $(abspath $(SPASM))/bin
LIB     = $(abspath $(SPASM))/lib
NAME    = SORTRACE
SRC     = $(wildcard *.C *.H *.FRM) $(NAME).PRJ
STACK   = 65536

# another processor, and another place:  make SPIDE_CPU=68030 SPIDE=/some/where/NAME.PRG
SPIDE_CPU = 68000
SPIDE     = $(NAME).PRG

all: $(SPIDE)

# as build-all.sh of package-scripts asks for it
spide: $(SPIDE)

$(SPIDE): $(filter-out FORMS.H,$(SRC)) $(wildcard $(LIB)/*.c $(LIB)/*.h)
	@$(MAKE) -s -C $(SPASM) tools library
	$(BIN)/spform "-L$(LIB)" $(NAME).PRJ
	$(BIN)/spcc -quiet @BUILD.RSP -m$(SPIDE_CPU)
	$(BIN)/spasm -quiet -nosym -DSTACK=$(STACK) -Ftos -tos-flags=7 -o $@ BUILD.S
	@rm -f BUILD.S BUILD.RSP FORMS.S FORMS.H
	@ls -l $@

clean:
	rm -f $(NAME).PRG BUILD.S BUILD.RSP FORMS.S FORMS.H EXPORTS.H

.PHONY: all spide clean
