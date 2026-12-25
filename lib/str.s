; the string routines that programs lean on most
	section	text
_strlen:	move.l	4(sp),a0
.l:	tst.b	(a0)+
	bne.s	.l
	move.l	a0,d0
	sub.l	4(sp),d0
	subq.l	#1,d0
	rts
_strcpy:	move.l	4(sp),a0
	move.l	8(sp),a1
	move.l	a0,d0
.l:	move.b	(a1)+,(a0)+
	bne.s	.l
	rts
_strcmp:	move.l	4(sp),a0
	move.l	8(sp),a1
	moveq	#0,d0
	moveq	#0,d1
.l:	move.b	(a0)+,d0
	beq.s	.e
	cmp.b	(a1)+,d0
	beq.s	.l
	subq.l	#1,a1
.e:	move.b	(a1),d1
	sub.l	d1,d0
	rts
_strncmp:	move.l	4(sp),a0
	move.l	8(sp),a1
	move.l	12(sp),d2
	moveq	#0,d0
	moveq	#0,d1
.l:	subq.l	#1,d2
	bcs.s	.same
	move.b	(a0)+,d0
	beq.s	.e
	cmp.b	(a1)+,d0
	beq.s	.l
	subq.l	#1,a1
.e:	move.b	(a1),d1
	sub.l	d1,d0
	rts
.same:	moveq	#0,d0
	rts
_strchr:	move.l	4(sp),a0
	move.b	11(sp),d1
.l:	move.b	(a0)+,d0
	cmp.b	d1,d0
	beq.s	.f
	tst.b	d0
	bne.s	.l
	moveq	#0,d0
	rts
.f:	move.l	a0,d0
	subq.l	#1,d0
	rts
_memcmp:	move.l	4(sp),a0
	move.l	8(sp),a1
	move.l	12(sp),d2
	moveq	#0,d0
	moveq	#0,d1
.l:	subq.l	#1,d2
	bcs.s	.same
	move.b	(a0)+,d0
	cmp.b	(a1)+,d0
	beq.s	.l
	move.b	-1(a1),d1
	sub.l	d1,d0
	rts
.same:	moveq	#0,d0
	rts
_memmove:	move.l	4(sp),a0
	move.l	8(sp),a1
	cmp.l	a1,a0
	bls.s	_memcpy
	move.l	12(sp),d1
	move.l	a1,d0
	add.l	d1,d0
	cmp.l	d0,a0
	bhs.s	_memcpy
	add.l	d1,a0
	add.l	d1,a1
	move.l	a0,d0
	move.l	a1,d2
	or.l	d1,d0
	or.l	d0,d2
	btst	#0,d2
	bne.s	.l			; all even: long words
.q:	subq.l	#4,d1
	bcs.s	.w
	move.l	-(a1),-(a0)
	bra.s	.q
.w:	addq.l	#4,d1
.l:	subq.l	#1,d1
	bcs.s	.x
	move.b	-(a1),-(a0)
	bra.s	.l
.x:	move.l	4(sp),d0
	rts
_memcpy:	move.l	4(sp),a0
	move.l	8(sp),a1
	move.l	12(sp),d1
	move.l	a0,d0
	move.l	a1,d2
	or.l	d0,d2
	btst	#0,d2
	bne.s	.b
	move.l	d1,d2
	lsr.l	#4,d2
	beq.s	.w
.q:	move.l	(a1)+,(a0)+
	move.l	(a1)+,(a0)+
	move.l	(a1)+,(a0)+
	move.l	(a1)+,(a0)+
	subq.l	#1,d2
	bne.s	.q
	and.w	#15,d1
	and.l	#15,d1
.w:	subq.l	#4,d1
	bcs.s	.r
	move.l	(a1)+,(a0)+
	bra.s	.w
.r:	addq.l	#4,d1
	beq.s	.x
.r1:	move.b	(a1)+,(a0)+
	subq.l	#1,d1
	bne.s	.r1
.x:	rts
.b:	move.l	d1,d2			; from or to an odd place: eight letters at a time
	lsr.l	#3,d2
	beq.s	.b2
.b1:	move.b	(a1)+,(a0)+
	move.b	(a1)+,(a0)+
	move.b	(a1)+,(a0)+
	move.b	(a1)+,(a0)+
	move.b	(a1)+,(a0)+
	move.b	(a1)+,(a0)+
	move.b	(a1)+,(a0)+
	move.b	(a1)+,(a0)+
	subq.l	#1,d2
	bne.s	.b1
.b2:	and.l	#7,d1
	bne.s	.r1
	rts
_memset:	move.l	4(sp),a0
	move.b	11(sp),d0
	move.l	12(sp),d1
	moveq	#12,d2
	cmp.l	d2,d1
	blo.s	.b
	move.l	a0,d2
	btst	#0,d2
	beq.s	.e
	move.b	d0,(a0)+
	subq.l	#1,d1
.e:	move.b	d0,d2
	lsl.w	#8,d2
	move.b	d0,d2
	move.w	d2,a1
	swap	d2
	move.w	a1,d2
	move.l	d1,a1
	lsr.l	#4,d1
	beq.s	.t
.q:	move.l	d2,(a0)+
	move.l	d2,(a0)+
	move.l	d2,(a0)+
	move.l	d2,(a0)+
	subq.l	#1,d1
	bne.s	.q
.t:	move.w	a1,d1
	btst	#3,d1
	beq.s	.t4
	move.l	d2,(a0)+
	move.l	d2,(a0)+
.t4:	btst	#2,d1
	beq.s	.t2
	move.l	d2,(a0)+
.t2:	and.l	#3,d1
.b:	subq.l	#1,d1
	bcs.s	.x
	move.b	d0,(a0)+
	bra.s	.b
.x:	move.l	4(sp),d0
	rts
