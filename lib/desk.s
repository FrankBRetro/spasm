; the AES draws the background, whichever program is running: our Draw routine gets a stack of its own. The parameter block is at 4(sp)
	section	text
__desk_glue:
	move.l	4(sp),d0
	movem.l	d1-d7/a0-a6,-(sp)
	tst.w	.busy
	bne.s	.no
	move.w	#1,.busy
	move.l	sp,.old
	lea	.stack+8192,sp
	move.l	d0,-(sp)
	jsr	__desk_paint
	move.l	.old,sp
	clr.w	.busy
.no:	movem.l	(sp)+,d1-d7/a0-a6
	moveq	#0,d0
	rts
	section	bss
.old:	ds.l	1
.busy:	ds.w	1
.stack:	ds.b	8192
