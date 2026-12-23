; the GEM trap for lib/gem.c: _gemtrap(parameter block, 200 for the AES or $73 for the VDI)
	section	text
_gemtrap:
	movem.l	d2/a2,-(sp)
	move.l	12(sp),d1
	move.l	16(sp),d0
	trap	#2
	movem.l	(sp)+,d2/a2
	rts
