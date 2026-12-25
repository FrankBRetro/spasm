;bas - what BASIC programs do with every letter of a text. Copyright (c) 2026 Francis C Bullen. MIT licence.
	section	text
; const char *b_scan(const char *p, const char *end, int c): where the first c is, or end
_b_scan:	move.l	4(sp),a0
	move.l	8(sp),d0
	sub.l	a0,d0
	bls.s	.end
	move.l	12(sp),d2
	subq.l	#1,d0
	move.l	d0,d1
	swap	d1
.l:	cmp.b	(a0)+,d2
	dbeq	d0,.l
	beq.s	.here
	dbra	d1,.l
.end:	move.l	8(sp),d0
	rts
.here:	subq.l	#1,a0
	move.l	a0,d0
	rts
; void b_case(char *to, const char *from, int n, int first, int last): n is at least 1
_b_case:	move.l	d3,-(sp)
	move.l	8(sp),a0
	move.l	12(sp),a1
	move.l	16(sp),d3
	move.l	20(sp),d1
	move.l	24(sp),d2
.l:	move.b	(a1)+,d0
	cmp.b	d1,d0
	blo.s	.p
	cmp.b	d2,d0
	bhi.s	.p
	bchg	#5,d0
.p:	move.b	d0,(a0)+
	subq.l	#1,d3
	bne.s	.l
	move.l	(sp)+,d3
	rts
