; for RESPONSE.C: notes when a byte from the keyboard arrives. Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see ../../LICENSE)
	section	text
	xdef	_keys_irq,_keys_old,_keys_ring,_keys_in,_now
	dc.b	"XBRARSPN"
_keys_old:	dc.l	0
; before the system's own routine for the keyboard, in the interrupt
_keys_irq:
	movem.l	d0-d2/a0,-(sp)
	bsr.s	time
	move.w	_keys_in,d1
	and.w	#63,d1
	lsl.w	#2,d1
	lea	_keys_ring,a0
	move.l	d0,(a0,d1.w)
	addq.w	#1,_keys_in
	movem.l	(sp)+,d0-d2/a0
	move.l	_keys_old,-(sp)
	rts
; long now(void), with Supexec
_now:	move.w	sr,-(sp)
	or.w	#$700,sr
	bsr.s	time
	move.w	(sp)+,sr
	rts
; d0: the time in steps of 26 microseconds: timer C counts 192 to 1 for each of the 200 in a second
time:	move.l	$4ba.w,d0
	moveq	#0,d1
	move.b	$fffffa23.w,d1
	btst	#5,$fffffa0d.w			; it has begun again, and nobody has counted that yet
	beq.s	.has
	moveq	#0,d1				; read again: this one is certain to be after it
	move.b	$fffffa23.w,d1
	addq.l	#1,d0
.has:	neg.w	d1
	add.w	#192,d1
	move.l	d0,d2				; times 192
	add.l	d0,d0
	add.l	d2,d0
	lsl.l	#6,d0
	ext.l	d1
	add.l	d1,d0
	rts
	section	bss
_keys_ring:	ds.l	64
_keys_in:	ds.w	1
