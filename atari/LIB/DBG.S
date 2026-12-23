; SpIDE's debugger, the part that catches exceptions. It lives in the program itself (debug builds only), so the
; rest of a multitasking desktop keeps running while the program is stopped.
; An exception in our own code stores the registers and "returns" to dbg_enter, outside the exception, in the
; program's own mode; there _dbg_stop talks to the user. _dbg_resume goes back through an ILLEGAL of our own.
	section	text
_dbg_start:				; the stack as at the program's start, or with the C start-up done
	movem.l	d0-d7/a0-a6,-(sp)
	lea	__text0,a0
	move.l	a0,_dbg_text
	pea	dbg_install
	move.w	#38,-(sp)		; Supexec
	trap	#14
	addq.l	#6,sp
	pea	_dbg_done		; when the program ends, however it does: the vectors back
	move.w	#$102,-(sp)
	move.w	#5,-(sp)
	trap	#13
	addq.l	#8,sp
	move.l	sp,dbg_oldsp
	lea	dbg_stack_end,sp
	jsr	_dbg_setup
	pea	dbg_flush		; breakpoints were put into the code
	move.w	#38,-(sp)
	trap	#14
	addq.l	#6,sp
	move.l	dbg_oldsp,sp
	movem.l	(sp)+,d0-d7/a0-a6
	rts

dbg_install:
	lea	8.w,a0			; bus error to trace: vectors 2-9 (8, privilege, is TOS's own business)
	lea	dbg_old,a1
	lea	dbg_h2,a2
	moveq	#7,d0
.v:	move.l	(a0),(a1)+
	move.l	a2,(a0)+
	lea	dbg_h3-dbg_h2(a2),a2
	dbra	d0,.v
	move.l	dbg_old+24,$20.w
	move.l	$5a0.w,d0		; the cookie jar: on a 68010 and up frames have a format word
	beq.s	.x
	move.l	d0,a0
.c:	move.l	(a0)+,d0
	beq.s	.x
	move.l	(a0)+,d1
	cmp.l	#$5f435055,d0		; _CPU
	bne.s	.c
	move.w	d1,dbg_cpu
.x:	rts
dbg_remove:
	lea	8.w,a0
	lea	dbg_old,a1
	moveq	#7,d0
.v:	move.l	(a1)+,(a0)+
	dbra	d0,.v
	rts
_dbg_done:				; the vectors back: before the program ends
	movem.l	d2/a2,-(sp)
	pea	dbg_remove
	move.w	#38,-(sp)
	trap	#14
	addq.l	#6,sp
	movem.l	(sp)+,d2/a2
	rts

dbg_h2:	move.w	#2,dbg_num
	bra.w	dbg_catch
dbg_h3:	move.w	#3,dbg_num
	bra.w	dbg_catch
	move.w	#4,dbg_num
	bra.w	dbg_catch
	move.w	#5,dbg_num
	bra.w	dbg_catch
	move.w	#6,dbg_num
	bra.w	dbg_catch
	move.w	#7,dbg_num
	bra.w	dbg_catch
	move.w	#8,dbg_num
	bra.w	dbg_catch
	move.w	#9,dbg_num
	bra.w	dbg_catch

dbg_catch:
	movem.l	d0-d7/a0-a6,dbg_tmp
	move.l	sp,a0			; a0: the frame's SR
	tst.w	dbg_cpu
	bne.s	.fmt
	move.w	dbg_num,d0
	cmp.w	#3,d0
	bhi.s	.got
	addq.l	#8,a0			; the 68000 puts 8 more bytes on for these two
.got:	lea	6(a0),a1		; a1: the stack below the frame
	bra.s	.pc
.fmt:	move.w	6(a0),d0
	rol.w	#4,d0
	and.w	#15,d0
	lea	dbg_size(pc),a1
	move.b	(a1,d0.w),d0
	lea	(a0,d0.w),a1
.pc:	move.l	2(a0),d1
	cmp.l	#dbg_ill,d1		; our own way back?
	beq	dbg_back
	cmp.l	#__text0,d1
	blo.s	.other
	cmp.l	#__text1,d1
	bhs.s	.other
	cmp.l	#_dbg_start,d1		; and not the debugger itself
	blo.s	.ours
	cmp.l	#_dbg_etext,d1
	blo.s	.other
.ours:
	move.l	d1,_dbg_pc
	move.w	(a0),d0
	move.w	d0,_dbg_sr
	lea	dbg_tmp,a2
	lea	_dbg_regs,a3
	moveq	#14,d2
.r:	move.l	(a2)+,(a3)+
	dbra	d2,.r
	move.l	a1,a4			; a7: the supervisor's own if it was in that mode, or the user's
	btst	#13,d0
	bne.s	.sup
	move.l	usp,a4
.sup:	move.l	a4,(a3)
	move.l	a1,sp			; a new, plain frame that goes to dbg_enter
	and.w	#$7fff,d0
	tst.w	dbg_cpu
	beq.s	.old
	clr.w	-(sp)
.old:	pea	dbg_enter
	move.w	d0,-(sp)
	rte
.other:	cmp.w	#9,dbg_num		; not our code. A trace in a TOS call: carry on, it comes back
	bne.s	.chain
	movem.l	dbg_tmp,d0-d7/a0-a6
	and.w	#$7fff,(sp)
	rte
.chain:	move.w	dbg_num,d0
	add.w	d0,d0
	add.w	d0,d0
	lea	dbg_old-8,a0
	move.l	(a0,d0.w),dbg_jump
	movem.l	dbg_tmp,d0-d7/a0-a6
	move.l	dbg_jump,-(sp)
	rts
dbg_size:	dc.b	8,8,12,12,16,8,8,60,58,20,32,92,24,8,8,8

dbg_enter:				; the program's mode, our stack
	lea	dbg_stack_end,sp
	ifd	__FPU
	fmove.d	fp0,_dbg_fp		; for looking at; the registers stay as they are
	fmove.d	fp1,_dbg_fp+8
	fmove.d	fp2,_dbg_fp+16
	fmove.d	fp3,_dbg_fp+24
	fmove.d	fp4,_dbg_fp+32
	fmove.d	fp5,_dbg_fp+40
	fmove.d	fp6,_dbg_fp+48
	fmove.d	fp7,_dbg_fp+56
	endc
	moveq	#0,d0
	move.w	dbg_num,d0
	move.l	d0,-(sp)
	jsr	_dbg_stop		; -> returns when the program is to go on
	addq.l	#4,sp
dbg_ill:	illegal

dbg_back:				; in supervisor mode again: a1 = the stack without the frame
	move.l	a1,sp
	move.w	_dbg_sr,d0
	btst	#13,d0
	bne.s	.sup
	move.l	_dbg_regs+60,a2
	move.l	a2,usp
	bra.s	.go
.sup:	move.l	_dbg_regs+60,sp
.go:	tst.w	dbg_cpu
	beq.s	.old
	clr.w	-(sp)
.old:	move.l	_dbg_pc,-(sp)
	move.w	_dbg_sr,-(sp)
	bsr	dbg_flush		; code was changed
	movem.l	_dbg_regs,d0-d7/a0-a6
	rte
dbg_flush:				; supervisor mode: what is in the caches of a 68020 and up
	movem.l	d0-d1,-(sp)
	cmp.w	#40,dbg_cpu
	bhs.s	.c40
	cmp.w	#20,dbg_cpu
	blo.s	.nc
	dc.w	$4e7a,$0002		; movec cacr,d0
	or.w	#$0808,d0
	dc.w	$4e7b,$0002
	bra.s	.nc
.c40:	dc.w	$f4f8			; cpusha bc
.nc:	movem.l	(sp)+,d0-d1
	rts
_dbg_etext:
	section	bss
_dbg_text:	ds.l	1
_dbg_pc:	ds.l	1
_dbg_regs:	ds.l	16
_dbg_sr:	ds.w	1
_dbg_fp:	ds.l	16			; zero without an FPU
dbg_cpu:	ds.w	1
dbg_num:	ds.w	1
dbg_tmp:	ds.l	15
dbg_old:	ds.l	8
dbg_jump:	ds.l	1
dbg_oldsp:	ds.l	1
	ds.l	2048
dbg_stack_end:
