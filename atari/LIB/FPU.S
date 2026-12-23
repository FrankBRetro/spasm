; the 68040 cannot round towards zero in one instruction
	section	text
__ftoi:	fmove.l	fpcr,d1
	moveq	#$10,d0
	or.l	d1,d0
	fmove.l	d0,fpcr
	fmove.l	fp0,d0
	fmove.l	d1,fpcr
	rts
