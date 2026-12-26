;start - program start-up for spcc: gives back unused memory, splits the command line, calls main
	ifnd	STACK
STACK	equ	32768
	endc
	section	text
	xdef	__exit,__basepage
	ifd	ACC
	move.l	a0,d0			; started as an accessory: a0 is the base page, there is no stack
	beq.s	.prog			; and all the memory is ours already
	move.l	d0,a5
	lea	__accstack+12288,sp
	move.l	a5,__basepage
	move.w	#1,__isacc
	bra.s	.loaded
.prog:
	endc
	move.l	4(sp),a5		; the base page
	move.l	$c(a5),d0
	add.l	$14(a5),d0
	add.l	$1c(a5),d0
	add.l	#$100+STACK,d0		; + the base page and the stack
	move.l	a5,d1
	add.l	d0,d1
	and.w	#-4,d1
	move.l	d1,sp
	move.l	a5,__basepage
	move.l	d0,-(sp)		; Mshrink
	move.l	a5,-(sp)
	clr.w	-(sp)
	move.w	#$4a,-(sp)
	trap	#1
	lea	12(sp),sp
.loaded:
	ifd	__CPU
	pea	__needs(pc)		; the right machine?
	move.w	#38,-(sp)
	trap	#14
	addq.l	#6,sp
	tst.l	d0
	beq.s	.good
	ifd	ACC
	tst.w	__isacc
	bne.s	.asleep
	endc
	pea	__sorry
	move.w	#9,-(sp)
	trap	#1
	addq.l	#6,sp
	move.w	#8,-(sp)		; wait for a key: the message would be gone at once
	trap	#1
	addq.l	#2,sp
	move.w	#1,-(sp)
	move.w	#$4c,-(sp)
	trap	#1
	ifd	ACC
.asleep:	move.l	#__aespb,d1		; an accessory cannot end: it waits for ever
	move.w	#200,d0
	trap	#2
	bra.s	.asleep
	endc
.good:
	ifd	__FPU
	fmove.l	#$80,fpcr		; results are doubles, as C has them
	endc
	endc
	ifd	DEBUG
	jsr	DBGSTART
	endc
	lea	$80(a5),a0		; the command line: length, text
	moveq	#0,d0
	move.b	(a0)+,d0
	cmp.w	#127,d0			; 127: the words are in the environment, whole ones, after ARGV=
	bne.s	.tail
	move.l	$2c(a5),d2
	beq.s	.tail
	move.l	d2,a2
.env:	tst.b	(a2)
	beq.s	.tail			; not there
	lea	__argvn,a1
	move.l	a2,a3
.cmp:	tst.b	(a1)
	beq.s	.found
	cmpm.b	(a1)+,(a3)+
	beq.s	.cmp
.over:	tst.b	(a2)+
	bne.s	.over
	bra.s	.env
.found:	clr.b	(a2)			; for programs that we start it is not there
.val:	tst.b	(a3)+
	bne.s	.val
	lea	__argv,a1
	moveq	#0,d1
.arg:	tst.b	(a3)
	beq.s	.args
	cmp.w	#64,d1
	beq.s	.args
	move.l	a3,(a1)+
	addq.w	#1,d1
.end1:	tst.b	(a3)+
	bne.s	.end1
	bra.s	.arg
.args:	tst.w	d1
	bne	.done
.tail:	cmp.w	#126,d0
	bls.s	.len
	moveq	#126,d0			; (longer ones are marked with 127: we take what is here)
.len:	clr.b	(a0,d0.w)
	lea	__argv,a1
	move.l	#__none,(a1)+		; argv[0] is not known under TOS
	moveq	#1,d1
.skip:	move.b	(a0)+,d0
	beq.s	.done
	cmp.b	#' ',d0
	bls.s	.skip
	cmp.b	#34,d0			; "a word with spaces"
	beq.s	.quote
	lea	-1(a0),a2
	move.l	a2,(a1)+
	addq.w	#1,d1
.word:	move.b	(a0)+,d0
	beq.s	.done
	cmp.b	#' ',d0
	bhi.s	.word
	clr.b	-1(a0)
	bra.s	.skip
.quote:	move.l	a0,(a1)+
	addq.w	#1,d1
.q:	move.b	(a0)+,d0
	beq.s	.done
	cmp.b	#34,d0
	bne.s	.q
	clr.b	-1(a0)
	bra.s	.skip
.done:	clr.l	(a1)
	sub.l	a6,a6
	pea	__argv
	move.l	d1,-(sp)
	jsr	_main
	move.l	d0,-(sp)
	jsr	_exit
__exit:	move.l	4(sp),d0
	move.w	d0,-(sp)
	move.w	#$4c,-(sp)
	trap	#1
	ifd	__CPU
__needs:				; plain 68000 code: d0 = 0 if there is a 68020 or better (and an FPU)
	move.l	$5a0.w,d0		; the cookie jar
	beq.s	.no
	move.l	d0,a0
	moveq	#-1,d2
	ifd	__FPU
	moveq	#-2,d2
	endc
.next:	move.l	(a0)+,d0
	beq.s	.end
	move.l	(a0)+,d1
	cmp.l	#$5f435055,d0		; _CPU
	bne.s	.fpu
	cmp.w	#20,d1
	blt.s	.no
	addq.l	#1,d2
.fpu:	ifd	__FPU
	cmp.l	#$5f465055,d0		; _FPU: high word 2 to 16
	bne.s	.next
	swap	d1
	and.w	#$fffe,d1
	beq.s	.no
	addq.l	#1,d2
	endc
	bra.s	.next
.end:	move.l	d2,d0
	rts
.no:	moveq	#-1,d0
	rts
	section	data
__sorry:
	ifd	__FPU
	dc.b	"This program needs a 68030 with a 68882, or a 68040.",13,10,"Press a key.",13,10,0
	else
	dc.b	"This program needs a 68030.",13,10,"Press a key.",13,10,0
	endc
	even
	endc
	xdef	__thread_fpu
__thread_fpu:				; for work.c: a thread has the same settings
	ifd	__FPU
	fmove.l	#$80,fpcr
	endc
	rts
	section	data
	xdef	__lib_lock,__debugged
__lib_lock:	dc.l	0		; see stdlib.h
__debugged:
	ifd	DEBUG
	dc.w	1
	else
	dc.w	0
	endc
__none:	dc.w	0
__argvn:	dc.b	"ARGV=",0
	even
	ifd	ACC
	ifd	__CPU
	even
__aespb:	dc.l	.c,.g,.g,.g,.a,.a
.c:	dc.w	23,0,1,1,0		; evnt_mesag
.g:	ds.w	16
.a:	dc.l	.g
	endc
	endc
	section	bss
__isacc:	ds.w	1
	ifd	ACC
__accstack:	ds.b	12288
	endc
__basepage:	ds.l	1
__argv:	ds.l	66
