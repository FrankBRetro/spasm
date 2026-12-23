; 32-bit multiply and divide for spcc: d0 op d1 -> d0; d1 is lost, everything else is kept
	section	text
	xdef	__udivrem,__mulsi,__divsi,__udivsi,__modsi,__umodsi
__mulsi:
	movem.l	d2-d3,-(sp)
	move.l	d0,d2
	move.l	d0,d3
	swap	d2
	mulu	d1,d2			; high 0 * low 1
	mulu	d1,d0			; low 0 * low 1
	swap	d1
	mulu	d3,d1			; low 0 * high 1
	add.w	d1,d2
	swap	d2
	clr.w	d2
	add.l	d2,d0
	movem.l	(sp)+,d2-d3
	rts

__udivsi:
	bsr.s	__udivrem
	rts
__umodsi:
	bsr.s	__udivrem
	move.l	d1,d0
	rts
__divsi:
	tst.l	d1
	bmi.s	.dn
	tst.l	d0
	bpl.s	__udivrem			; both positive
	neg.l	d0
	bsr.s	__udivrem
	neg.l	d0
	rts
.dn:	neg.l	d1
	tst.l	d0
	bmi.s	.both
	bsr.s	__udivrem
	neg.l	d0
	rts
.both:	neg.l	d0
	bra.s	__udivrem
__modsi:				; the remainder has the sign of the number divided
	tst.l	d1
	bpl.s	.p
	neg.l	d1
.p:	tst.l	d0
	bmi.s	.m
	bsr.s	__udivrem
	move.l	d1,d0
	rts
.m:	neg.l	d0
	bsr.s	__udivrem
	move.l	d1,d0
	neg.l	d0
	rts

__udivrem:					; unsigned d0 / d1 -> d0, the rest d1
	movem.l	d2-d4,-(sp)
	cmp.l	#$ffff,d1
	bhi.s	.long
	move.l	d0,d2			; a 16-bit divisor: two DIVUs (0 traps as it should)
	clr.w	d0
	swap	d0
	divu	d1,d0
	move.l	d0,d3
	swap	d0			; high quotient on top
	move.w	d2,d3
	divu	d1,d3
	move.w	d3,d0
	clr.w	d3
	swap	d3
	move.l	d3,d1
	movem.l	(sp)+,d2-d4
	rts
.long:	moveq	#0,d2			; else bit by bit; the quotient fits 16 bits
	move.w	d0,d3
	clr.w	d0
	swap	d0
	exg	d0,d2			; d2 rest so far (the high word), d0 quotient
	moveq	#15,d4
.b:	add.w	d3,d3
	addx.l	d2,d2
	add.w	d0,d0
	cmp.l	d1,d2
	blo.s	.n
	sub.l	d1,d2
	addq.w	#1,d0
.n:	dbra	d4,.b
	move.l	d2,d1
	movem.l	(sp)+,d2-d4
	rts
