; setjmp and longjmp for spcc: the registers that a function keeps, the stack and where to go back to
	section	text
_setjmp:
	move.l	4(sp),a0
	move.l	(sp),(a0)+
	movem.l	d2-d7/a2-a7,(a0)
	ifd	__FPU
	fmovem.x	fp2-fp7,48(a0)
	endc
	moveq	#0,d0
	rts
_longjmp:
	move.l	4(sp),a0
	move.l	8(sp),d0
	bne.s	.ok
	moveq	#1,d0
.ok:	move.l	(a0)+,a1
	ifd	__FPU
	fmovem.x	48(a0),fp2-fp7
	endc
	movem.l	(a0),d2-d7/a2-a7
	move.l	a1,(sp)
	rts
