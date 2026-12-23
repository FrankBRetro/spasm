	section	text
; twice: doubles
_twice:	move.l	4(sp),d0
	add.l	d0,d0
.x:	cmp.l	#$20,d0
	beq.s	.x	; never
	rts
