# Response - Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see ../../LICENSE)
#
#   make            RESPONSE.PRG, for every ST with MultiTOS or SpriNT
#   make clean

SPASM  ?= ../..
BIN     = $(abspath $(SPASM))/bin
LIB     = $(abspath $(SPASM))/lib

RESPONSE.PRG: RESPONSE.C KEYS.S $(wildcard $(LIB)/*.c $(LIB)/*.h)
	@$(MAKE) -s -C $(SPASM) tools library
	$(BIN)/spcc -quiet -L$(LIB) -I$(LIB) -o BUILD.S RESPONSE.C KEYS.S
	$(BIN)/spasm -quiet -nosym -DSTACK=16384 -Ftos -tos-flags=7 -o $@ BUILD.S
	@rm -f BUILD.S
	@ls -l $@

clean:
	rm -f BUILD.S RESPONSE.PRG

.PHONY: clean
