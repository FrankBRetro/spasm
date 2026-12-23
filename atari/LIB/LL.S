; long long for spcc: d0 (high) d1 (low) op the pair at 4(sp) -> d0 d1. d2 is lost, everything else is kept
	section	text
__llmul:
	movem.l	d3-d6,-(sp)		; the second number is at 20(sp)
	move.l	24(sp),d2		; low of the second
	move.l	d1,d3			; low of the first
	move.l	d0,d4
	move.l	d2,d0			; high parts: only their low 32 bits count
	move.l	d4,d1
	bsr.s	ll_m32
	move.l	d0,d6			; high1 * low2
	move.l	20(sp),d0
	move.l	d3,d1
	bsr.s	ll_m32
	add.l	d0,d6			; + low1 * high2
	move.l	d3,d0			; low1 * low2, all 64 bits
	move.l	d2,d1
	move.w	d0,d4
	mulu	d1,d4			; l*l
	move.l	d0,d5
	swap	d5
	mulu	d1,d5			; h1*l2
	swap	d1
	move.w	d0,d3
	mulu	d1,d3			; l1*h2
	swap	d0
	mulu	d1,d0			; h1*h2
	swap	d4
	moveq	#0,d1
	move.w	d4,d1			; the carry out of the low word
	moveq	#0,d2
	move.w	d5,d2
	add.l	d2,d1
	move.w	d3,d2
	add.l	d2,d1
	move.w	d1,d4
	swap	d4			; low long done
	clr.w	d1
	swap	d1
	add.l	d1,d0
	clr.w	d5
	swap	d5
	add.l	d5,d0
	clr.w	d3
	swap	d3
	add.l	d3,d0
	add.l	d6,d0
	move.l	d4,d1
	movem.l	(sp)+,d3-d6
	rts
ll_m32:	move.l	d0,d4			; d0 * d1, 32 bits
	move.l	d0,d5
	swap	d5
	mulu	d1,d5
	mulu	d1,d0
	swap	d1
	mulu	d4,d1
	add.w	d1,d5
	swap	d5
	clr.w	d5
	add.l	d5,d0
	rts

; unsigned: d0 d1 / d2 d3 -> d0 d1, the rest d4 d5
ll_udm:	tst.l	d0
	bne.s	.slow
	tst.l	d2
	bne.s	.slow
	move.l	d1,d0			; both fit 32 bits
	move.l	d3,d1
	jsr	__udivrem
	move.l	d1,d5
	moveq	#0,d4
	move.l	d0,d1
	moveq	#0,d0
	rts
.slow:	moveq	#0,d4
	moveq	#0,d5
	moveq	#63,d6
.bit:	add.l	d1,d1
	addx.l	d0,d0
	addx.l	d5,d5
	addx.l	d4,d4
	cmp.l	d2,d4
	bhi.s	.sub
	blo.s	.no
	cmp.l	d3,d5
	blo.s	.no
.sub:	sub.l	d3,d5
	subx.l	d2,d4
	addq.b	#1,d1			; (the bit shifted in is 0)
.no:	dbra	d6,.bit
	rts
divide	macro				; sign of what comes back in d7: \1 = 1 quotient, 0 rest; \2 = 1 signed
	movem.l	d3-d7,-(sp)
	movem.l	24(sp),d2-d3
	moveq	#0,d7
	ifne	\2
	tst.l	d0
	bpl.s	.a\@
	not.w	d7
	neg.l	d1
	negx.l	d0
.a\@:	tst.l	d2
	bpl.s	.b\@
	ifne	\1
	not.w	d7
	endc
	neg.l	d3
	negx.l	d2
.b\@:
	endc
	bsr	ll_udm
	ifeq	\1
	move.l	d4,d0
	move.l	d5,d1
	endc
	tst.w	d7
	beq.s	.c\@
	neg.l	d1
	negx.l	d0
.c\@:	movem.l	(sp)+,d3-d7
	rts
	endm
__lldiv:	divide	1,1
__lludiv:	divide	1,0
__llmod:	divide	0,1
__llumod:	divide	0,0

__llshl:
	move.l	8(sp),d2
	and.w	#63,d2
	cmp.w	#32,d2
	blo.s	.less
	move.l	d1,d0
	moveq	#0,d1
	sub.w	#32,d2
	lsl.l	d2,d0
	rts
.less:	move.l	d3,-(sp)
	move.l	d1,d3
	lsl.l	d2,d1
	lsl.l	d2,d0
	neg.w	d2
	add.w	#32,d2			; the bits that cross over (a shift by 32 gives 0)
	lsr.l	d2,d3
	or.l	d3,d0
	move.l	(sp)+,d3
	rts
__llushr:
	move.l	8(sp),d2
	and.w	#63,d2
	cmp.w	#32,d2
	blo.s	.less
	move.l	d0,d1
	moveq	#0,d0
	sub.w	#32,d2
	lsr.l	d2,d1
	rts
.less:	move.l	d3,-(sp)
	move.l	d0,d3
	lsr.l	d2,d0
	lsr.l	d2,d1
	neg.w	d2
	add.w	#32,d2
	lsl.l	d2,d3
	or.l	d3,d1
	move.l	(sp)+,d3
	rts
__llshr:
	move.l	8(sp),d2
	and.w	#63,d2
	cmp.w	#32,d2
	blo.s	.less
	move.l	d0,d1
	sub.w	#32,d2
	asr.l	d2,d1
	add.l	d0,d0			; all sign
	subx.l	d0,d0
	rts
.less:	move.l	d3,-(sp)
	move.l	d0,d3
	asr.l	d2,d0
	lsr.l	d2,d1
	neg.w	d2
	add.w	#32,d2
	lsl.l	d2,d3
	or.l	d3,d1
	move.l	(sp)+,d3
	rts

__llcmp:				; -> d0: -1, 0, 1
	cmp.l	4(sp),d0
	blt.s	ll_less
	bgt.s	ll_more
	bra.s	ll_low
__llucmp:
	cmp.l	4(sp),d0
	blo.s	ll_less
	bhi.s	ll_more
ll_low:	cmp.l	8(sp),d1
	blo.s	ll_less
	bhi.s	ll_more
	moveq	#0,d0
	rts
ll_less:	moveq	#-1,d0
	rts
ll_more:	moveq	#1,d0
	rts
