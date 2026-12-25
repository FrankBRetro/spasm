; for sound.c: any XBIOS call. long _xbios_call(const short *words, int n) puts n words on the stack, the first one last
	section	text
	xdef	__xbios_call
__xbios_call:
	movem.l	d2-d3/a2,-(sp)
	move.l	16(sp),a0
	move.l	20(sp),d0
	move.l	sp,d3
	add.l	d0,d0
	add.l	d0,a0
	lsr.l	#1,d0
.word:	subq.l	#1,d0
	bmi.s	.go
	move.w	-(a0),-(sp)
	bra.s	.word
.go:	trap	#14
	move.l	d3,sp
	movem.l	(sp)+,d2-d3/a2
	rts

; void _snd_fill(char *out, const void *in, int n, long step, int part, int kind): n frames for the sound chip. step: 65536 is one frame of the
; sound; part: 0 to 65535 of a frame where it begins. kind: 1 the sound has 16 bits, 2 it is stereo, 4 for the Falcon: always 16 bits and stereo
	xdef	__snd_fill
__snd_fill:
	movem.l	d2-d5/a2,-(sp)
	move.l	24(sp),a1
	move.l	28(sp),a0
	move.l	32(sp),d2
	subq.w	#1,d2
	move.l	36(sp),d1
	swap	d1			; the part is in the high word, whole frames are in the low one
	move.l	40(sp),d0
	swap	d0
	clr.w	d0
	moveq	#0,d5
	move.l	44(sp),d4
	add.w	d4,d4
	move.w	.table(pc,d4.w),d4
	jmp	.table(pc,d4.w)
.table:	dc.w	.0-.table,.1-.table,.2-.table,.3-.table,.4-.table,.5-.table,.6-.table,.7-.table

.0:	move.b	(a0,d0.w),(a1)+
	add.l	d1,d0
	addx.w	d5,d0
	dbra	d2,.0
	bra	.end
.1:	move.w	d0,d3
	add.w	d3,d3
	move.b	(a0,d3.w),(a1)+
	add.l	d1,d0
	addx.w	d5,d0
	dbra	d2,.1
	bra	.end
.2:	move.w	d0,d3
	add.w	d3,d3
	move.b	(a0,d3.w),(a1)+
	move.b	1(a0,d3.w),(a1)+
	add.l	d1,d0
	addx.w	d5,d0
	dbra	d2,.2
	bra	.end
.3:	move.w	d0,d3
	add.w	d3,d3
	add.w	d3,d3
	move.b	(a0,d3.w),(a1)+
	move.b	2(a0,d3.w),(a1)+
	add.l	d1,d0
	addx.w	d5,d0
	dbra	d2,.3
	bra	.end
.4:	move.b	(a0,d0.w),d3
	lsl.w	#8,d3
	move.w	d3,(a1)+
	move.w	d3,(a1)+
	add.l	d1,d0
	addx.w	d5,d0
	dbra	d2,.4
	bra	.end
.5:	move.w	d0,d3
	add.w	d3,d3
	move.w	(a0,d3.w),d3
	move.w	d3,(a1)+
	move.w	d3,(a1)+
	add.l	d1,d0
	addx.w	d5,d0
	dbra	d2,.5
	bra	.end
.6:	move.w	d0,d3
	add.w	d3,d3
	move.b	(a0,d3.w),(a1)+
	clr.b	(a1)+
	move.b	1(a0,d3.w),(a1)+
	clr.b	(a1)+
	add.l	d1,d0
	addx.w	d5,d0
	dbra	d2,.6
	bra	.end
.7:	move.w	d0,d3
	add.w	d3,d3
	add.w	d3,d3
	move.l	(a0,d3.w),(a1)+
	add.l	d1,d0
	addx.w	d5,d0
	dbra	d2,.7
.end:	movem.l	(sp)+,d2-d5/a2
	rts
