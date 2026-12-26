; The usual cases of + - * / and comparisons of doubles, without an FPU. What is not usual (zero, very small, infinite, not a
; number) goes to fp.c. Correctly rounded, as there. Copyright (c) 2026 Francis C Bullen. MIT licence.
; Arguments are on the stack, the result is in d0/d1; d0-d2/a0/a1 may be changed.

	section	text
REGS	equ	20			; d3-d7 on the stack

; \1 * \2 to \3:\4. The 68000 multiplies 16 bits at a time
wide	macro
	ifd	__CPU
	move.l	\2,\4
	mulu.l	\1,\3:\4
	else
	move.l	\1,-(sp)
	move.l	\2,-(sp)
	bsr	mul32
	movem.l	(sp)+,\3/\4
	endc
	endm

	ifnd	__CPU
mul32:	movem.l	d0-d4,-(sp)		; 24(sp) * 28(sp): the high part to 24(sp), the low to 28(sp)
	move.l	24(sp),d0
	move.l	28(sp),d1
	move.l	d0,d2
	mulu	d1,d2			; low * low
	move.l	d0,d3
	swap	d3
	mulu	d1,d3			; high * low
	swap	d1
	move.l	d1,d4
	mulu	d0,d4			; low * high
	swap	d0
	mulu	d1,d0			; high * high
	add.l	d4,d3
	bcc.s	.n
	add.l	#$10000,d0
.n:	moveq	#0,d1
	swap	d3
	move.w	d3,d1
	clr.w	d3
	add.l	d3,d2
	addx.l	d1,d0
	move.l	d0,24(sp)
	move.l	d2,28(sp)
	movem.l	(sp)+,d0-d4
	rts
	endc

; ---- the end of all of them: d0:d1 with the leading bit at 63, d2 what is below it (only whether it is 0), a0 the exponent, a1 the
; sign. Leaves the macro at \1 if the result is not usual ----

round	macro
	move.w	d1,d3
	and.w	#$7ff,d3
	add.l	#$400,d1
	bcc.s	.half\@
	addq.l	#1,d0
	bne.s	.half\@
	move.l	#$80000000,d0		; 1.111... became 2
	addq.l	#1,a0
.half\@:	cmp.w	#$400,d3
	bne.s	.pack\@
	tst.l	d2
	bne.s	.pack\@
	and.w	#$f7ff,d1		; exactly between two: the even one
.pack\@:	move.l	a0,d2
	subq.l	#1,d2
	cmp.l	#$7fe,d2
	bcc	\1
	addq.l	#1,d2
	moveq	#11,d4
	lsr.l	d4,d1
	move.l	d0,d3
	moveq	#21,d5
	lsl.l	d5,d3
	or.l	d3,d1
	lsr.l	d4,d0
	and.l	#$fffff,d0
	swap	d2
	lsl.l	#4,d2
	or.l	d2,d0
	move.l	a1,d2
	and.l	#$80000000,d2
	or.l	d2,d0
	movem.l	(sp)+,d3-d7
	rts
	endm

; a (d0:d1) and b (d2:d3) with the leading bits at 63, a0, d4 the exponents. Leaves the macro at \1 if one is not usual
split	macro
	move.l	REGS+4(sp),d0
	move.l	REGS+8(sp),d1
	move.l	REGS+12(sp),d2
	move.l	REGS+16(sp),d3
	move.l	#$7ff00000,d7
	move.l	d0,d4
	and.l	d7,d4
	beq	\1
	cmp.l	d7,d4
	beq	\1
	move.l	d2,d5
	and.l	d7,d5
	beq	\1
	cmp.l	d7,d5
	beq	\1
	swap	d4
	swap	d5
	lsr.w	#4,d4
	lsr.w	#4,d5
	moveq	#11,d7
	lsl.l	d7,d0
	lsl.l	d7,d2
	move.l	d1,d6
	lsl.l	d7,d1
	rol.l	d7,d6
	and.w	#$7ff,d6
	or.w	d6,d0
	move.l	d3,d6
	lsl.l	d7,d3
	rol.l	d7,d6
	and.w	#$7ff,d6
	or.w	d6,d2
	bset	#31,d0
	bset	#31,d2
	endm

; ---- * ----

__fp_mul:
	movem.l	d3-d7,-(sp)
	split	.odd
	move.l	REGS+4(sp),d6
	move.l	REGS+12(sp),d7
	eor.l	d7,d6
	move.l	d6,a1
	add.w	d5,d4
	ext.l	d4
	sub.l	#1022,d4
	move.l	d4,a0
	wide	d1,d3,d4,d5		; low * low
	tst.l	d5
	beq.s	.none
	or.b	#1,d4			; there is room for this: the low halves end with 11 zeros
.none:	wide	d0,d3,d6,d7
	add.l	d7,d4
	moveq	#0,d3
	addx.l	d3,d6			; cannot overflow
	wide	d1,d2,d5,d7
	add.l	d7,d4
	addx.l	d5,d6
	addx.l	d3,d3
	wide	d0,d2,d5,d7
	add.l	d6,d7
	addx.l	d3,d5
	move.l	d5,d0
	move.l	d7,d1
	move.l	d4,d2
	tst.l	d0
	bmi.s	.top
	add.l	d2,d2
	addx.l	d1,d1
	addx.l	d0,d0
	subq.l	#1,a0
.top:	round	.odd
.odd:	movem.l	(sp)+,d3-d7
	jmp	__fp_mul_c

; ---- + and - ----

__fp_sub:
	move.l	#$7ff00000,d0
	and.l	12(sp),d0
	cmp.l	#$7ff00000,d0
	beq.s	.odd
	bchg	#7,12(sp)		; it is our copy
	movem.l	d3-d7,-(sp)
	bra.s	add
.odd:	jmp	__fp_sub_c

__fp_add:
	movem.l	d3-d7,-(sp)
add:	split	.odd
	move.l	REGS+4(sp),d6
	move.l	d6,a1
	move.l	REGS+12(sp),d7
	eor.l	d6,d7			; d7: are the signs different?
	cmp.w	d5,d4
	bhi.s	.sorted
	bcs.s	.swap
	cmp.l	d2,d0
	bhi.s	.sorted
	bcs.s	.swap
	cmp.l	d3,d1
	bcc.s	.sorted
.swap:	exg	d0,d2
	exg	d1,d3
	exg	d4,d5
	move.l	REGS+12(sp),a1
.sorted:
	move.w	d4,a0
	sub.w	d5,d4			; so many bits further down
	lsr.l	#1,d1			; room for the sum
	bclr	#0,d0
	beq.s	.r1
	bset	#31,d1
.r1:	lsr.l	#1,d0
	lsr.l	#1,d3
	bclr	#0,d2
	beq.s	.r2
	bset	#31,d3
.r2:	lsr.l	#1,d2
	cmp.w	#32,d4
	bcs.s	.few
	cmp.w	#64,d4
	bcs.s	.many
	moveq	#0,d2
	moveq	#1,d3
	bra.s	.there
.many:	tst.l	d3
	beq.s	.m1
	bset	#0,d2
.m1:	move.l	d2,d3
	moveq	#0,d2
	sub.w	#32,d4
	move.l	d3,d5
	lsr.l	d4,d3
	neg.w	d4
	add.w	#32,d4
	lsl.l	d4,d5
	tst.l	d5
	beq.s	.there
	bset	#0,d3
	bra.s	.there
.few:	tst.w	d4
	beq.s	.there
	move.l	d3,d5
	move.l	d2,d6
	lsr.l	d4,d3
	lsr.l	d4,d2
	neg.w	d4
	add.w	#32,d4
	lsl.l	d4,d6
	or.l	d6,d3
	lsl.l	d4,d5
	tst.l	d5
	beq.s	.there
	bset	#0,d3
.there:	addq.l	#1,a0			; the leading bit would now be at 63 for the next exponent
	tst.l	d7
	bmi.s	.minus
	add.l	d3,d1
	addx.l	d2,d0
	bra.s	.lead
.minus:	sub.l	d3,d1
	subx.l	d2,d0
	bne.s	.lead
	tst.l	d1
	bne.s	.low
	movem.l	(sp)+,d3-d7		; nothing left: +0
	moveq	#0,d0
	rts
.low:	move.l	d1,d0
	moveq	#0,d1
	lea	-32(a0),a0
.lead:	tst.l	d0
	bmi.s	.top
	swap	d0
	tst.w	d0
	beq.s	.w16
	swap	d0
	bra.s	.one
.w16:	swap	d1			; 16 at once
	move.w	d1,d0
	clr.w	d1
	lea	-16(a0),a0
	tst.l	d0
	bmi.s	.top
.one:	subq.l	#1,a0
	add.l	d1,d1
	addx.l	d0,d0
	bpl.s	.one
.top:	moveq	#0,d2
	round	.odd
.odd:	movem.l	(sp)+,d3-d7
	move.l	12(sp),d0		; something and 0
	add.l	d0,d0
	or.l	16(sp),d0
	bne.s	.hard
	move.l	4(sp),d0
	move.l	d0,d1
	and.l	#$7ff00000,d1
	beq.s	.hard
	cmp.l	#$7ff00000,d1
	beq.s	.hard
	move.l	8(sp),d1
	rts
.hard:	jmp	__fp_add_c

; ---- / ----

__fp_div:
	ifd	__CPU
	movem.l	d3-d7,-(sp)
	split	.odd
	move.l	REGS+4(sp),d6
	move.l	REGS+12(sp),d7
	eor.l	d6,d7
	move.l	d7,a1
	sub.w	d5,d4
	ext.l	d4
	add.l	#1023,d4
	move.l	d4,a0
	lsr.l	#1,d1			; half of a is less than b
	bclr	#0,d0
	beq.s	.r1
	bset	#31,d1
.r1:	lsr.l	#1,d0
	divu.l	d2,d0:d1		; d1: the first 32 bits, d0 what is left; then b's low half
	move.l	d1,d4
	mulu.l	d3,d5:d1		; d5:d1 to be taken from d0:0
	neg.l	d1
	subx.l	d5,d0
	bcc.s	.q1
.less1:	subq.l	#1,d4
	add.l	d3,d1
	addx.l	d2,d0
	bcc.s	.less1
.q1:	cmp.l	d2,d0			; d0:d1 is left, less than b
	bcc	.odd			; rare: fp.c does it
	divu.l	d2,d0:d1
	move.l	d1,d6
	mulu.l	d3,d5:d1
	neg.l	d1
	subx.l	d5,d0
	bcc.s	.q2
.less2:	subq.l	#1,d6
	add.l	d3,d1
	addx.l	d2,d0
	bcc.s	.less2
.q2:	move.l	d0,d2
	or.l	d1,d2
	move.l	d4,d0
	move.l	d6,d1
	tst.l	d0
	bmi.s	.top
	add.l	d1,d1			; only now: whether something is left is still in d2
	addx.l	d0,d0
	subq.l	#1,a0
.top:	round	.odd
.odd:	movem.l	(sp)+,d3-d7
	endc
	jmp	__fp_div_c

; ---- comparisons: -1, 0, 1 in d0 ----

compare	macro
	move.l	4(sp),d0
	move.l	12(sp),d1
	move.l	#$7ff00000,d2
	move.l	d0,a0
	and.l	d2,d0
	cmp.l	d2,d0
	beq.s	.odd\@
	and.l	d1,d2
	cmp.l	#$7ff00000,d2
	beq.s	.odd\@
	move.l	a0,d0
	move.l	d0,d2
	and.l	d1,d2
	bmi.s	.minus\@
	cmp.l	d1,d0
	blt.s	.less\@
	bgt.s	.more\@
	move.l	8(sp),d0
	cmp.l	16(sp),d0
	bcs.s	.lesst\@
	bhi.s	.moret\@
	moveq	#0,d0
	rts
.minus\@:	cmp.l	d1,d0			; both less than 0: the other way round
	bcs.s	.moret\@
	bhi.s	.lesst\@
	move.l	8(sp),d0
	cmp.l	16(sp),d0
	bcs.s	.moret\@
	bhi.s	.lesst\@
	moveq	#0,d0
	rts
.less\@:
.more\@:	move.l	d0,d2			; 0 and -0 are the same
	or.l	d1,d2
	add.l	d2,d2
	or.l	8(sp),d2
	or.l	16(sp),d2
	beq.s	.same\@
	cmp.l	d1,d0
	blt.s	.lesst\@
.moret\@:	moveq	#1,d0
	rts
.lesst\@:	moveq	#-1,d0
	rts
.same\@:	moveq	#0,d0
	rts
.odd\@:
	endm

__fp_cmpl:
	compare
	jmp	__fp_cmpl_c
__fp_cmpg:
	compare
	jmp	__fp_cmpg_c
