; for full.c: the keyboard's interrupt while the screen is the program's own. Copyright (c) 2026 Francis C Bullen. MIT licence.
	section	text
	xdef	__full_nap
; long _full_nap(long ms): Fselect with nothing to wait for
__full_nap:
	move.l	4(sp),d0
	movem.l	d2/a2,-(sp)
	clr.l	-(sp)
	clr.l	-(sp)
	clr.l	-(sp)
	move.w	d0,-(sp)
	move.w	#$11d,-(sp)
	trap	#1
	lea	16(sp),sp
	movem.l	(sp)+,d2/a2
	rts
	xdef	__full_irq,__full_term,__full_down,__full_hits,__full_sticks,__full_old,__full_oldterm
	dc.b	"XBRASPID"
__full_old:	dc.l	0
__full_irq:
	movem.l	d0-d1/a0,-(sp)
.again:	btst	#7,$fffffc00.w
	beq	.midi
	moveq	#0,d0
	move.b	$fffffc02.w,d0
	tst.b	left
	beq	.first
	subq.b	#1,left			; the rest of a packet
	tst.b	stick
	bmi.s	.moved
	lea	__full_sticks,a0
	tst.b	stick
	beq.s	.port0
	addq.l	#1,a0
.port0:	move.b	d0,(a0)
	bra	.midi
; the mouse: first x, then y. It stays on the screen
.moved:	tst.b	mouse
	beq	.midi
	ext.w	d0
	lea	_full_mouse_x,a0
	tst.b	left
	bne.s	.x
	addq.l	#2,a0
	sf	mouse
.x:	add.w	(a0),d0
	bpl.s	.low
	moveq	#0,d0
.low:	cmp.w	4(a0),d0
	ble.s	.high
	move.w	4(a0),d0
.high:	move.w	d0,(a0)
	bra	.midi
.first:	cmp.w	#$f6,d0
	bcc	.packet
	lea	__full_down,a0
	bclr	#7,d0
	seq	(a0,d0.w)
	bne	.midi
	moveq	#1,d1				; and what was held with it: 2 Shift, 4 Control, 8 Alternate
	tst.b	42(a0)
	bne.s	.shift
	tst.b	54(a0)
	beq.s	.plain
.shift:	addq.w	#2,d1
.plain:	tst.b	29(a0)
	beq.s	.noctrl
	addq.w	#4,d1
.noctrl:
	tst.b	56(a0)
	beq.s	.noalt
	addq.w	#8,d1
.noalt:	lea	__full_hits,a0
	move.b	d1,(a0,d0.w)
	bra	.midi
.packet:
	lea	lengths(pc),a0
	sub.w	#$f6,d0
	move.b	(a0,d0.w),left
	subq.w	#8,d0			; $fe and $ff: the joysticks. Others have a bit 7 here
	move.b	d0,stick
	addq.w	#6,d0			; $f8 to $fb: the mouse, with its buttons
	cmp.w	#3,d0
	bhi	.midi
	st	mouse
	move.b	__full_buttons,d1
	move.b	d0,__full_buttons
	not.b	d1
	and.b	d0,d1			; those that were up before
	beq	.midi
	or.b	d1,__full_presses
	move.l	_full_mouse_x,__full_where	; both: where it was then
.midi:	btst	#7,$fffffc04.w
	beq.s	.more
	move.b	$fffffc06.w,d0		; or it would ask for ever
.more:	btst	#4,$fffffa01.w
	beq	.again
	move.b	#$bf,$fffffa11.w
	movem.l	(sp)+,d0-d1/a0
	rte
lengths:
	dc.b	7,5,2,2,2,2,6,2,1,1	; what follows $f6 to $ff
	even

; when the program ends without full_close, even with bombs: the keyboard is the system's again
	dc.b	"XBRASPID"
__full_oldterm:	dc.l	0
__full_term:
	move.l	__full_old,d0
	beq.s	.done
	move.l	d0,$118.w
	clr.l	__full_old
.done:	bsr	__full_unhook
	move.l	__full_oldterm,d0
	beq.s	.end
	move.l	d0,-(sp)
.end:	rts

; ---- a colour that changes on the way down the screen ----
; The timer counts lines (its event mode), so nothing is computed about where the beam is. In each blank __full_vbl begins again: it is in the
; system's list of such routines, so a workspace that is not shown has none of it.
; The interrupt can come late: a kernel that changes from one thread to another keeps all of them off for a while, and of those that would have come
; meanwhile only one is left. So behind each count the timer has a long one, LONG lines. What is gone of that says how many lines too late we are; the
; colours for them are left out, and the next count is so much shorter. Everything below is where it belongs again.
LONG	equ	200
	xdef	__full_blank,__full_vbl,__full_unhook,__full_slot,__full_rgb,__full_reg,__full_from,__full_step,__full_count,__full_blit
__full_vbl:
	move.l	a0,-(sp)
	move.l	d0,-(sp)
	clr.b	$fffffa1b.w
	move.w	__full_count,d0
	beq.s	.none
	move.w	d0,count
	lea	__full_rgb,a0
	move.w	(a0)+,d0
	move.l	a0,next
	move.l	__full_reg,a0
	move.w	d0,(a0)
	move.b	__full_from,$fffffa21.w
	move.b	#$fe,$fffffa0b.w	; one that was left of the last picture
	move.b	#8,$fffffa1b.w
	move.b	#LONG,$fffffa21.w
.none:	move.l	__full_blank,d0		; the program's own
	beq.s	.no
	move.l	d0,a0
	movem.l	d1-d7/a1-a6,-(sp)
	jsr	(a0)
	movem.l	(sp)+,d1-d7/a1-a6
.no:	move.l	(sp)+,d0
	move.l	(sp)+,a0
	rts
__full_line:
	move.l	a0,-(sp)
	move.l	a1,-(sp)
	move.l	d0,-(sp)
	move.l	d1,-(sp)
	tst.b	__full_blit		; somebody else's blit holds us up: it has to wait
	beq.s	.free
	move.b	$ffff8a3c.w,d0
	bclr	#7,$ffff8a3c.w
.free:	move.l	next,a0
	clr.b	$fffffa1b.w
	moveq	#LONG-256,d1
	sub.b	$fffffa21.w,d1		; so many lines too late
	beq.s	.now
.late:	cmp.b	__full_step,d1
	blo.s	.now
	sub.b	__full_step,d1
	addq.l	#2,a0
	subq.w	#1,count
	bne.s	.late
	subq.l	#2,a0			; all of them are over: the last one stays
	addq.w	#1,count
.now:	move.l	__full_reg,a1
	move.w	(a0)+,(a1)
	move.l	a0,next
	subq.w	#1,count
	beq.s	.over
	neg.b	d1
	add.b	__full_step,d1
	move.b	d1,$fffffa21.w		; it stands, so this counts at once
	move.b	#8,$fffffa1b.w
	move.b	#LONG,$fffffa21.w
.over:	tst.b	__full_blit
	beq.s	.out
	tst.b	d0
	bpl.s	.out
	move.b	d0,$ffff8a3c.w
.out:	move.b	#$fe,$fffffa0f.w
	move.l	(sp)+,d1
	move.l	(sp)+,d0
	move.l	(sp)+,a1
	move.l	(sp)+,a0
	rte
	xdef	__full_hook
__full_hook:				; in supervisor mode. d0: 0, there is no place in the list
	tst.l	__full_slot
	bne.s	.yes
	move.l	$456.w,a0
	move.w	$454.w,d0
	bra.s	.next
.look:	tst.l	(a0)+
	beq.s	.this
.next:	dbra	d0,.look
	moveq	#0,d0
	rts
.this:	subq.l	#4,a0
	move.w	sr,-(sp)
	or.w	#$700,sr
	clr.b	$fffffa1b.w
	move.l	$120.w,oldline
	move.l	#__full_line,$120.w
	bset	#0,$fffffa07.w
	bset	#0,$fffffa13.w
	move.l	a0,__full_slot
	move.l	#__full_vbl,(a0)
	move.w	(sp)+,sr
.yes:	moveq	#1,d0
	rts
__full_unhook:
	move.l	__full_slot,d0
	beq.s	.no
	move.l	d0,a0
	move.w	sr,-(sp)
	or.w	#$700,sr
	clr.b	$fffffa1b.w
	bclr	#0,$fffffa07.w
	bclr	#0,$fffffa13.w
	clr.l	(a0)
	move.l	oldline,$120.w
	clr.l	__full_slot
	move.w	(sp)+,sr
.no:	rts

	section	bss
	xdef	_full_mouse_x,_full_mouse_y,__full_limit,__full_buttons,__full_presses,__full_where
_full_mouse_x:	ds.w	1
_full_mouse_y:	ds.w	1
__full_limit:	ds.w	2		; the last place of each: they are here after the two above
__full_where:	ds.w	2
__full_slot:	ds.l	1
__full_blank:	ds.l	1
__full_reg:	ds.l	1
next:		ds.l	1
oldline:	ds.l	1
__full_count:	ds.w	1		; how many changes, without the first colour
count:		ds.w	1
__full_rgb:	ds.w	101
__full_from:	ds.b	1
__full_step:	ds.b	1
__full_blit:	ds.b	1
__full_buttons:	ds.b	1
__full_presses:	ds.b	1
mouse:		ds.b	1
	even
__full_down:	ds.b	128
__full_hits:	ds.b	128
__full_sticks:	ds.b	2
left:	ds.b	1
stick:	ds.b	1
	even
	section	text
