; int half(int n)
	section	text
_half:	move.l	4(sp),d0
	asr.l	#1,d0
	rts
