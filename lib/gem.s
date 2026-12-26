; the GEM trap for lib/gem.c: _gemtrap(parameter block, 200 for the AES or $73 for the VDI)
	section	text
_gemtrap:
	movem.l	d2/a2,-(sp)
	move.l	12(sp),d1
	move.l	16(sp),d0
	trap	#2
	movem.l	(sp)+,d2/a2
	rts
; is there a GDOS?
_vq_gdos:
	movem.l	d2/a2,-(sp)
	moveq	#-2,d0
	trap	#2
	moveq	#0,d1
	cmp.w	#-2,d0
	beq.s	.no
	moveq	#1,d1
.no:	move.l	d1,d0
	movem.l	(sp)+,d2/a2
	rts
; which GDOS: -2 none, _FSM, _SPD, _FNT or another number
_vq_vgdos:
	movem.l	d2/a2,-(sp)
	moveq	#-2,d0
	trap	#2
	movem.l	(sp)+,d2/a2
	rts
