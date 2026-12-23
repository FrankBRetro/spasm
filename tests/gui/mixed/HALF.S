; int half(int n)
	section	text
_half:	move.l	4(sp),d0
	asr.l	#1,d0
	rts

	section	text
_name_change:	move.l	8(sp),-(sp)	; a callback in assembler
	jsr	_ctl_text
	move.l	d0,(sp)
	pea	_main_echo
	jsr	_ctl_set_text
	addq.l	#8,sp
	rts
