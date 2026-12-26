; for lib/port.c: long _port_trap(int which, const short *words, int n): pushes n words, the first of them last, and calls GEMDOS (1), the BIOS (13) or the XBIOS (14)
	section	text
__port_trap:
	movem.l	d2-d3/a2-a3,-(sp)
	move.l	20(sp),d3
	move.l	24(sp),a0
	move.l	28(sp),d0
	move.l	sp,a3
	add.l	d0,d0
	lea	0(a0,d0.l),a1
.push:	cmp.l	a0,a1
	bls.s	.go
	move.w	-(a1),-(sp)
	bra.s	.push
.go:	cmp.w	#13,d3
	beq.s	.bios
	cmp.w	#14,d3
	beq.s	.xbios
	trap	#1
	bra.s	.back
.xbios:	trap	#14
	bra.s	.back
.bios:	trap	#13
.back:	move.l	a3,sp
	movem.l	(sp)+,d2-d3/a2-a3
	rts
