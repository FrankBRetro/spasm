; for blit.c. Copyright (c) 2026 Francis C Bullen. MIT licence.
;
; The blitter: one routine for each width, and what is the same for all sprites is set once for the whole list. Nothing is shifted
; beforehand: the skew does it, and the end masks cut. A line reads one word more than a sprite has; the last end mask hides it.
;
; Who else uses the blitter? The VDI, in supervisor mode, where no program is interrupted by another. In a screen of its own (full.h) a
; program can be, though, so for each sprite the level is 4: SpriNT does not change to another program then, and the keyboard and the
; timers, at 6, go on. Between two sprites others may come and use the blitter, so each sets all registers that differ. In an interrupt
; the blitter must not be used.
	section	text
	xdef	__blit_list,__blit_count,__blit_top,__blit_cache,__blit_super,__blit_plain

SRCXINC	equ	$ffff8a20
SRCYINC	equ	$ffff8a22
SRC	equ	$ffff8a24
MASK1	equ	$ffff8a28
DSTXINC	equ	$ffff8a2e
DST	equ	$ffff8a32
XCOUNT	equ	$ffff8a36
YCOUNT	equ	$ffff8a38
HOP	equ	$ffff8a3a
STATUS	equ	$ffff8a3c
; all from YCOUNT, which is written most often
b_srcx	equ	SRCXINC-YCOUNT
b_mask	equ	MASK1-YCOUNT
b_dstx	equ	DSTXINC-YCOUNT
b_dst	equ	DST-YCOUNT
b_xcnt	equ	XCOUNT-YCOUNT
b_hop	equ	HOP-YCOUNT
b_stat	equ	STATUS-YCOUNT

; one plane: a2 is SRC, a3 is DST, a4 is STATUS, a5 is YCOUNT; d0 the source, d1 the page, d2 lines, d3 what starts it: BUSY and HOG, with the skew
plane	macro
	move.l	d0,(a2)
	move.l	d1,(a3)
	move.w	d2,(a5)
	move.w	d3,(a4)
	nop					; the blitter needs a moment to take the bus
	endm

; \1 words wide
sprite	macro
	move.l	#$00020000+(\1*8),b_srcx(a5)	; to the next word, and from the last one that is read to the next line
	move.l	#$00080000+(160-\1*8),b_dstx(a5)
	move.w	#\1+1,b_xcnt(a5)
	move.w	10(a0),d4			; the shift
	move.w	d4,d3
	moveq	#-1,d5
	lsr.w	d4,d5
	move.w	d5,b_mask(a5)
	not.w	d5
	move.w	#-1,b_mask+2(a5)
	move.w	d5,b_mask+4(a5)
	or.w	#$c000,d3
	move.l	(a0),d1				; the page
	move.l	4(a0),d0			; the picture: the mask comes first
	move.w	8(a0),d2
	move.w	#$0204,b_hop(a5)		; the source; not source and destination: a hole
	plane
	addq.l	#2,d1
	plane
	addq.l	#2,d1
	plane
	addq.l	#2,d1
	plane
	subq.l	#6,d1
	move.b	#7,b_hop+1(a5)			; or: the sprite into it
	add.l	#\1*2,d0
	plane
	add.l	#\1*2,d0
	addq.l	#2,d1
	plane
	add.l	#\1*2,d0
	addq.l	#2,d1
	plane
	add.l	#\1*2,d0
	addq.l	#2,d1
	plane
	endm

; \1 words wide, and one more; all four planes at once
wipe	macro
	move.l	#$00020000+(160-\1*8-6),b_dstx(a5)
	move.w	#(\1+1)*4,b_xcnt(a5)
	moveq	#-1,d5
	move.l	d5,b_mask(a5)
	move.w	d5,b_mask+4(a5)
	clr.w	b_hop(a5)
	move.l	(a0),(a3)
	move.w	8(a0),(a5)
	move.w	#$c000,(a4)
	nop
	endm

; the same from another page that has the background
back	macro
	move.l	#$00020000+(160-\1*8-6),b_srcx(a5)
	move.l	#$00020000+(160-\1*8-6),b_dstx(a5)
	move.w	#(\1+1)*4,b_xcnt(a5)
	moveq	#-1,d5
	move.l	d5,b_mask(a5)
	move.w	d5,b_mask+4(a5)
	move.w	#$0203,b_hop(a5)
	move.l	d0,(a2)
	move.l	(a0),(a3)
	move.w	8(a0),(a5)
	move.w	#$c000,(a4)
	nop
	endm

; what a rectangle needs: d2 the left mask, d4 the right one, d1 the words less one, d0 from the last word to the next line, d5 the colour
masks	macro
	move.w	14(a0),d0			; the width
	move.w	10(a0),d1
	moveq	#-1,d2
	lsr.w	d1,d2
	add.w	d0,d1
	subq.w	#1,d1				; the last dot
	move.w	d1,d3
	and.w	#15,d3
	move.w	#$7fff,d4
	lsr.w	d3,d4
	not.w	d4
	lsr.w	#4,d1
	bne.s	.two\@
	and.w	d4,d2
.two\@:	move.w	d1,d0
	lsl.w	#3,d0
	neg.w	d0
	add.w	#160,d0
	move.w	12(a0),d5
	lsr.w	#4,d5
	endm

__blit_super:
	movem.l	d2-d7/a2-a5,-(sp)
	lea	YCOUNT.w,a5
	lea	STATUS.w,a4
	lea	DST.w,a3
	lea	SRC.w,a2
	move.l	__blit_list,a0
	move.l	__blit_count,d6
	move.w	sr,d7
.next:	tst.w	8(a0)
	ble	.done
	move.l	4(a0),d0
	beq	.wipe
	cmp.l	__blit_top,d0			; in fast RAM the blitter does not see it
	bcc	.far
	move.w	#$2400,sr
	move.w	12(a0),d1
	subq.w	#1,d1
	beq	.wide
	bpl	.back
	sprite	1
	bra	.free
.wide:	sprite	2
	bra	.free
.back:	subq.w	#1,d1
	bne.s	.back2
	back	1
	bra	.free
.back2:	back	2
	bra	.free
.wipe:	btst	#2,13(a0)
	bne	.fill
	move.w	#$2400,sr
	tst.w	12(a0)
	bne.s	.wipe2
	wipe	1
	bra	.free
.wipe2:	wipe	2
.free:	move.w	d7,sr
.done:	lea	16(a0),a0
	subq.l	#1,d6
	bne	.next
	tst.l	__blit_cache
	beq.s	.end
	dc.w	$4e7a,$0002			; movec cacr,d0: the 68030 forgets what it remembers of the page
	or.w	#$0800,d0
	dc.w	$4e7b,$0002
.end:	movem.l	(sp)+,d2-d7/a2-a5
	moveq	#0,d0
	rts
.fill:	masks
	move.w	#$2400,sr
	move.w	d2,b_mask(a5)
	move.w	#-1,b_mask+2(a5)
	move.w	d4,b_mask+4(a5)
	move.w	#8,b_dstx(a5)
	move.w	d0,b_dstx+2(a5)
	addq.w	#1,d1
	move.w	d1,b_xcnt(a5)
	move.w	8(a0),d2
	move.l	(a0),d1
	moveq	#3,d4
.bits:	lsr.w	#1,d5				; ones or zeros, plane by plane: nothing is read
	scs	d0
	and.w	#15,d0
	move.w	d0,b_hop(a5)
	move.l	d1,(a3)
	move.w	d2,(a5)
	move.w	#$c000,(a4)
	nop
	addq.l	#2,d1
	dbra	d4,.bits
	bra	.free
.far:	tst.l	__blit_cache
	beq.s	.near
	dc.w	$4e7a,$0002
	or.w	#$0800,d0
	dc.w	$4e7b,$0002
.near:	bsr	one
	bra	.done

; ---- the processor ----
__blit_plain:
	movem.l	d2-d7/a2-a5,-(sp)
	move.l	__blit_list,a0
	move.l	__blit_count,d6
.next:	tst.w	8(a0)
	ble.s	.done
	bsr	one
.done:	lea	16(a0),a0
	subq.l	#1,d6
	bne.s	.next
	movem.l	(sp)+,d2-d7/a2-a5
	rts

; a0: the entry, stays; d6, d7 and a2 to a5 too
one:	movem.l	d6-d7/a0/a2,-(sp)
	move.w	8(a0),d7
	subq.w	#1,d7
	move.w	10(a0),d6
	move.w	12(a0),d0
	move.l	4(a0),a1
	move.l	(a0),a2
	cmp.w	#0,a1
	beq	.wipe
	subq.w	#1,d0
	beq	.wide
	bpl	.back
.line:	moveq	#0,d1
	move.w	(a1)+,d1
	swap	d1
	lsr.l	d6,d1
	not.l	d1
	move.w	d1,d2				; what stays in the right word
	swap	d1				; and in the left one
	rept	4
	moveq	#0,d3
	move.w	(a1)+,d3
	swap	d3
	lsr.l	d6,d3
	and.w	d2,8(a2)
	or.w	d3,8(a2)
	swap	d3
	and.w	d1,(a2)
	or.w	d3,(a2)+
	endr
	lea	152(a2),a2
	dbra	d7,.line
	bra	.out
.wide:	move.l	(a1)+,d1			; 32 dots: three words
	move.l	d1,d2
	lsr.l	d6,d1
	not.l	d1
	swap	d2
	clr.w	d2
	lsr.l	d6,d2
	not.w	d2
	rept	4
	move.l	(a1)+,d3
	move.l	d3,d4
	lsr.l	d6,d3
	swap	d4
	clr.w	d4
	lsr.l	d6,d4
	and.w	d2,16(a2)
	or.w	d4,16(a2)
	and.w	d1,8(a2)
	or.w	d3,8(a2)
	swap	d1
	swap	d3
	and.w	d1,(a2)
	or.w	d3,(a2)+
	swap	d1
	endr
	lea	152(a2),a2
	dbra	d7,.wide
	bra	.out
.back:	subq.w	#1,d0
	bne.s	.back2
.b1:	move.l	(a1)+,(a2)+
	move.l	(a1)+,(a2)+
	move.l	(a1)+,(a2)+
	move.l	(a1)+,(a2)+
	lea	144(a1),a1
	lea	144(a2),a2
	dbra	d7,.b1
	bra	.out
.back2:	move.l	(a1)+,(a2)+
	move.l	(a1)+,(a2)+
	move.l	(a1)+,(a2)+
	move.l	(a1)+,(a2)+
	move.l	(a1)+,(a2)+
	move.l	(a1)+,(a2)+
	lea	136(a1),a1
	lea	136(a2),a2
	dbra	d7,.back2
	bra	.out
.wipe:	btst	#2,13(a0)
	bne	.fill
	moveq	#0,d1
	tst.w	d0
	bne.s	.wipe2
.w1:	move.l	d1,(a2)+
	move.l	d1,(a2)+
	move.l	d1,(a2)+
	move.l	d1,(a2)+
	lea	144(a2),a2
	dbra	d7,.w1
	bra	.out
.wipe2:	move.l	d1,(a2)+
	move.l	d1,(a2)+
	move.l	d1,(a2)+
	move.l	d1,(a2)+
	move.l	d1,(a2)+
	move.l	d1,(a2)+
	lea	136(a2),a2
	dbra	d7,.wipe2
	bra	.out
.fill:	masks
	moveq	#3,d6
.plane:	move.l	a2,a1
	move.w	8(a0),d7
	subq.w	#1,d7
	lsr.w	#1,d5
	bcc.s	.zeros
.on:	or.w	d2,(a1)
	move.w	d1,d3
	beq.s	.on2
.on1:	addq.l	#8,a1
	subq.w	#1,d3
	beq.s	.onr
	move.w	#-1,(a1)
	bra.s	.on1
.onr:	or.w	d4,(a1)
.on2:	add.w	d0,a1
	dbra	d7,.on
	bra.s	.nextp
.zeros:	not.w	d2
	not.w	d4
.off:	and.w	d2,(a1)
	move.w	d1,d3
	beq.s	.off2
.off1:	addq.l	#8,a1
	subq.w	#1,d3
	beq.s	.offr
	clr.w	(a1)
	bra.s	.off1
.offr:	and.w	d4,(a1)
.off2:	add.w	d0,a1
	dbra	d7,.off
	not.w	d2
	not.w	d4
.nextp:	addq.l	#2,a2
	dbra	d6,.plane
.out:	movem.l	(sp)+,d6-d7/a0/a2
	rts

	section	bss
__blit_list:	ds.l	1
__blit_count:	ds.l	1
__blit_top:	ds.l	1
__blit_cache:	ds.l	1
	section	text
