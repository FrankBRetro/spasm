; for full.c: the keyboard's interrupt while the screen is the program's own. Copyright (c) 2026 Francis C Bullen. MIT licence.
	section	text
	xdef	__full_nap
; long _full_nap(long ms): Fselect with nothing to wait for
__full_nap:
	move.l	4(sp),d0
	movem.l	d2/a2,-(sp)
	clr.l	-(sp)
	clr.l	-(sp)
	clr.l	-(sp)
	move.w	d0,-(sp)
	move.w	#$11d,-(sp)
	trap	#1
	lea	16(sp),sp
	movem.l	(sp)+,d2/a2
	rts
	xdef	__full_irq,__full_term,__full_down,__full_hits,__full_sticks,__full_old,__full_oldterm
	dc.b	"XBRASPID"
__full_old:	dc.l	0
__full_irq:
	movem.l	d0/a0,-(sp)
.again:	btst	#7,$fffffc00.w
	beq	.midi
	moveq	#0,d0
	move.b	$fffffc02.w,d0
	tst.b	left
	beq.s	.first
	subq.b	#1,left			; the rest of a packet
	tst.b	stick
	bmi.s	.midi
	lea	__full_sticks,a0
	tst.b	stick
	beq.s	.port0
	addq.l	#1,a0
.port0:	move.b	d0,(a0)
	bra.s	.midi
.first:	cmp.w	#$f6,d0
	bcc.s	.packet
	lea	__full_down,a0
	bclr	#7,d0
	seq	(a0,d0.w)
	bne.s	.midi
	lea	__full_hits,a0
	st	(a0,d0.w)
	bra.s	.midi
.packet:
	lea	lengths(pc),a0
	sub.w	#$f6,d0
	move.b	(a0,d0.w),left
	subq.w	#8,d0			; $fe and $ff: the joysticks. Others have a bit 7 here
	move.b	d0,stick
.midi:	btst	#7,$fffffc04.w
	beq.s	.more
	move.b	$fffffc06.w,d0		; or it would ask for ever
.more:	btst	#4,$fffffa01.w
	beq	.again
	move.b	#$bf,$fffffa11.w
	movem.l	(sp)+,d0/a0
	rte
lengths:
	dc.b	7,5,2,2,2,2,6,2,1,1	; what follows $f6 to $ff
	even

; when the program ends without full_close, even with bombs: the keyboard is the system's again
	dc.b	"XBRASPID"
__full_oldterm:	dc.l	0
__full_term:
	move.l	__full_old,d0
	beq.s	.done
	move.l	d0,$118.w
	clr.l	__full_old
.done:	move.l	__full_oldterm,d0
	beq.s	.end
	move.l	d0,-(sp)
.end:	rts

	section	bss
__full_down:	ds.b	128
__full_hits:	ds.b	128
__full_sticks:	ds.b	2
left:	ds.b	1
stick:	ds.b	1
	even
	section	text
