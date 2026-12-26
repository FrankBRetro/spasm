; TOS calls for spcc and assembly programs: arguments are longs on the stack, as C passes them
	section	text
	xdef	_Cconrs
	xdef	_Finstat,_Pkill,_Prenice,_Psetpgrp,_Psignal,_Syield
	xdef	_Ssystem
	xdef	_Fdatime
	xdef	_Pgetpid
	xdef	_Pwaitpid
	xdef	_Fforce
	xdef	_Fdup
	xdef	_Pterm0,_Cconin,_Cconout,_Crawio,_Crawcin,_Cnecin,_Cconws,_Cconis
	xdef	_Dsetdrv,_Dgetdrv,_Fsetdta,_Super,_Tgetdate,_Tgettime,_Fgetdta,_Sversion
	xdef	_Dfree,_Dcreate,_Ddelete,_Dsetpath,_Fcreate,_Fopen,_Fclose,_Fread
	xdef	_Fwrite,_Fdelete,_Fseek,_Fattrib,_Mxalloc,_Dgetpath,_Malloc,_Mfree
	xdef	_Pexec,_Fsfirst,_Fsnext,_Frename,_Bconstat,_Bconin,_Bconout,_Setexc
	xdef	_Kbshift,_Physbase,_Logbase,_Getrez,_Keytbl,_Setscreen,_Setpalette,_Setcolor,_Random
	xdef	_Giaccess,_Dosound,_Vsync,_Supexec,_Blitmode
; TOS changes d0-d2/a0-a2; d2 and a2 are kept for the caller
_Pterm0:
	movem.l	d2/a2,-(sp)
	move.w	#0,-(sp)
	trap	#1
	lea	2(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Cconin:
	movem.l	d2/a2,-(sp)
	move.w	#1,-(sp)
	trap	#1
	lea	2(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Cconout:
	movem.l	d2/a2,-(sp)
	move.w	14(sp),-(sp)
	move.w	#2,-(sp)
	trap	#1
	lea	4(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Crawio:
	movem.l	d2/a2,-(sp)
	move.w	14(sp),-(sp)
	move.w	#6,-(sp)
	trap	#1
	lea	4(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Crawcin:
	movem.l	d2/a2,-(sp)
	move.w	#7,-(sp)
	trap	#1
	lea	2(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Cnecin:
	movem.l	d2/a2,-(sp)
	move.w	#8,-(sp)
	trap	#1
	lea	2(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Cconws:
	movem.l	d2/a2,-(sp)
	move.l	12(sp),-(sp)
	move.w	#9,-(sp)
	trap	#1
	lea	6(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Cconis:
	movem.l	d2/a2,-(sp)
	move.w	#11,-(sp)
	trap	#1
	lea	2(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Dsetdrv:
	movem.l	d2/a2,-(sp)
	move.w	14(sp),-(sp)
	move.w	#14,-(sp)
	trap	#1
	lea	4(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Dgetdrv:
	movem.l	d2/a2,-(sp)
	move.w	#25,-(sp)
	trap	#1
	lea	2(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Fsetdta:
	movem.l	d2/a2,-(sp)
	move.l	12(sp),-(sp)
	move.w	#26,-(sp)
	trap	#1
	lea	6(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Super:
	movem.l	d2/a2,-(sp)
	move.l	12(sp),-(sp)
	move.w	#32,-(sp)
	trap	#1
	lea	6(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Tgetdate:
	movem.l	d2/a2,-(sp)
	move.w	#42,-(sp)
	trap	#1
	lea	2(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Tgettime:
	movem.l	d2/a2,-(sp)
	move.w	#44,-(sp)
	trap	#1
	lea	2(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Fgetdta:
	movem.l	d2/a2,-(sp)
	move.w	#47,-(sp)
	trap	#1
	lea	2(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Sversion:
	movem.l	d2/a2,-(sp)
	move.w	#48,-(sp)
	trap	#1
	lea	2(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Dfree:
	movem.l	d2/a2,-(sp)
	move.w	18(sp),-(sp)
	move.l	14(sp),-(sp)
	move.w	#54,-(sp)
	trap	#1
	lea	8(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Dcreate:
	movem.l	d2/a2,-(sp)
	move.l	12(sp),-(sp)
	move.w	#57,-(sp)
	trap	#1
	lea	6(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Ddelete:
	movem.l	d2/a2,-(sp)
	move.l	12(sp),-(sp)
	move.w	#58,-(sp)
	trap	#1
	lea	6(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Dsetpath:
	movem.l	d2/a2,-(sp)
	move.l	12(sp),-(sp)
	move.w	#59,-(sp)
	trap	#1
	lea	6(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Fcreate:
	movem.l	d2/a2,-(sp)
	move.w	18(sp),-(sp)
	move.l	14(sp),-(sp)
	move.w	#60,-(sp)
	trap	#1
	lea	8(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Fopen:
	movem.l	d2/a2,-(sp)
	move.w	18(sp),-(sp)
	move.l	14(sp),-(sp)
	move.w	#61,-(sp)
	trap	#1
	lea	8(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Fclose:
	movem.l	d2/a2,-(sp)
	move.w	14(sp),-(sp)
	move.w	#62,-(sp)
	trap	#1
	lea	4(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Fread:
	movem.l	d2/a2,-(sp)
	move.l	20(sp),-(sp)
	move.l	20(sp),-(sp)
	move.w	22(sp),-(sp)
	move.w	#63,-(sp)
	trap	#1
	lea	12(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Fwrite:
	movem.l	d2/a2,-(sp)
	move.l	20(sp),-(sp)
	move.l	20(sp),-(sp)
	move.w	22(sp),-(sp)
	move.w	#64,-(sp)
	trap	#1
	lea	12(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Fdelete:
	movem.l	d2/a2,-(sp)
	move.l	12(sp),-(sp)
	move.w	#65,-(sp)
	trap	#1
	lea	6(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Fseek:
	movem.l	d2/a2,-(sp)
	move.w	22(sp),-(sp)
	move.w	20(sp),-(sp)
	move.l	16(sp),-(sp)
	move.w	#66,-(sp)
	trap	#1
	lea	10(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Fattrib:
	movem.l	d2/a2,-(sp)
	move.w	22(sp),-(sp)
	move.w	20(sp),-(sp)
	move.l	16(sp),-(sp)
	move.w	#67,-(sp)
	trap	#1
	lea	10(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Mxalloc:
	movem.l	d2/a2,-(sp)
	move.w	18(sp),-(sp)
	move.l	14(sp),-(sp)
	move.w	#68,-(sp)
	trap	#1
	lea	8(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Dgetpath:
	movem.l	d2/a2,-(sp)
	move.w	18(sp),-(sp)
	move.l	14(sp),-(sp)
	move.w	#71,-(sp)
	trap	#1
	lea	8(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Malloc:
	movem.l	d2/a2,-(sp)
	move.l	12(sp),-(sp)
	move.w	#72,-(sp)
	trap	#1
	lea	6(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Mfree:
	movem.l	d2/a2,-(sp)
	move.l	12(sp),-(sp)
	move.w	#73,-(sp)
	trap	#1
	lea	6(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Pexec:
	movem.l	d2/a2,-(sp)
	move.l	24(sp),-(sp)
	move.l	24(sp),-(sp)
	move.l	24(sp),-(sp)
	move.w	26(sp),-(sp)
	move.w	#75,-(sp)
	trap	#1
	lea	16(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Fsfirst:
	movem.l	d2/a2,-(sp)
	move.w	18(sp),-(sp)
	move.l	14(sp),-(sp)
	move.w	#78,-(sp)
	trap	#1
	lea	8(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Fsnext:
	movem.l	d2/a2,-(sp)
	move.w	#79,-(sp)
	trap	#1
	lea	2(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Frename:
	movem.l	d2/a2,-(sp)
	move.l	20(sp),-(sp)
	move.l	20(sp),-(sp)
	move.w	22(sp),-(sp)
	move.w	#86,-(sp)
	trap	#1
	lea	12(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Bconstat:
	movem.l	d2/a2,-(sp)
	move.w	14(sp),-(sp)
	move.w	#1,-(sp)
	trap	#13
	lea	4(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Bconin:
	movem.l	d2/a2,-(sp)
	move.w	14(sp),-(sp)
	move.w	#2,-(sp)
	trap	#13
	lea	4(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Bconout:
	movem.l	d2/a2,-(sp)
	move.w	18(sp),-(sp)
	move.w	16(sp),-(sp)
	move.w	#3,-(sp)
	trap	#13
	lea	6(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Setexc:
	movem.l	d2/a2,-(sp)
	move.l	16(sp),-(sp)
	move.w	18(sp),-(sp)
	move.w	#5,-(sp)
	trap	#13
	lea	8(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Kbshift:
	movem.l	d2/a2,-(sp)
	move.w	14(sp),-(sp)
	move.w	#11,-(sp)
	trap	#13
	lea	4(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Physbase:
	movem.l	d2/a2,-(sp)
	move.w	#2,-(sp)
	trap	#14
	lea	2(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Logbase:
	movem.l	d2/a2,-(sp)
	move.w	#3,-(sp)
	trap	#14
	lea	2(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Getrez:
	movem.l	d2/a2,-(sp)
	move.w	#4,-(sp)
	trap	#14
	lea	2(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Keytbl:
	movem.l	d2/a2,-(sp)
	pea	-1
	pea	-1
	pea	-1
	move.w	#16,-(sp)
	trap	#14
	lea	14(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Setscreen:
	movem.l	d2/a2,-(sp)
	move.w	22(sp),-(sp)
	move.l	18(sp),-(sp)
	move.l	18(sp),-(sp)
	move.w	#5,-(sp)
	trap	#14
	lea	12(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Setpalette:
	movem.l	d2/a2,-(sp)
	move.l	12(sp),-(sp)
	move.w	#6,-(sp)
	trap	#14
	lea	6(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Setcolor:
	movem.l	d2/a2,-(sp)
	move.w	18(sp),-(sp)
	move.w	16(sp),-(sp)
	move.w	#7,-(sp)
	trap	#14
	lea	6(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Random:
	movem.l	d2/a2,-(sp)
	move.w	#17,-(sp)
	trap	#14
	lea	2(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Giaccess:
	movem.l	d2/a2,-(sp)
	move.w	18(sp),-(sp)
	move.w	16(sp),-(sp)
	move.w	#28,-(sp)
	trap	#14
	lea	6(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Dosound:
	movem.l	d2/a2,-(sp)
	move.l	12(sp),-(sp)
	move.w	#32,-(sp)
	trap	#14
	lea	6(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Vsync:
	movem.l	d2/a2,-(sp)
	move.w	#37,-(sp)
	trap	#14
	lea	2(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Supexec:
	movem.l	d2/a2,-(sp)
	move.l	12(sp),-(sp)
	move.w	#38,-(sp)
	trap	#14
	lea	6(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Blitmode:
	movem.l	d2/a2,-(sp)
	move.w	14(sp),-(sp)
	move.w	#64,-(sp)
	trap	#14
	lea	4(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Fdup:
	movem.l	d2/a2,-(sp)
	move.w	14(sp),-(sp)
	move.w	#69,-(sp)
	trap	#1
	lea	4(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Fforce:
	movem.l	d2/a2,-(sp)
	move.w	18(sp),-(sp)
	move.w	16(sp),-(sp)
	move.w	#70,-(sp)
	trap	#1
	lea	6(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Pwaitpid:
	movem.l	d2/a2,-(sp)
	move.l	20(sp),-(sp)
	move.w	22(sp),-(sp)
	move.w	20(sp),-(sp)
	move.w	#314,-(sp)
	trap	#1
	lea	10(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Pgetpid:
	movem.l	d2/a2,-(sp)
	move.w	#267,-(sp)
	trap	#1
	lea	2(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Fdatime:
	movem.l	d2/a2,-(sp)
	move.w	22(sp),-(sp)
	move.w	20(sp),-(sp)
	move.l	16(sp),-(sp)
	move.w	#87,-(sp)
	trap	#1
	lea	10(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Ssystem:
	movem.l	d2/a2,-(sp)
	move.l	20(sp),-(sp)
	move.l	20(sp),-(sp)
	move.w	22(sp),-(sp)
	move.w	#340,-(sp)
	trap	#1
	lea	12(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Cconrs:
	movem.l	d2/a2,-(sp)
	move.l	12(sp),-(sp)
	move.w	#10,-(sp)
	trap	#1
	lea	6(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Dopendir:
	movem.l	d2/a2,-(sp)
	move.w	18(sp),-(sp)
	move.l	14(sp),-(sp)
	move.w	#296,-(sp)
	trap	#1
	lea	8(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Dreaddir:
	movem.l	d2/a2,-(sp)
	move.l	20(sp),-(sp)
	move.l	20(sp),-(sp)
	move.w	22(sp),-(sp)
	move.w	#297,-(sp)
	trap	#1
	lea	12(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Dclosedir:
	movem.l	d2/a2,-(sp)
	move.l	12(sp),-(sp)
	move.w	#299,-(sp)
	trap	#1
	lea	6(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Fxattr:
	movem.l	d2/a2,-(sp)
	move.l	20(sp),-(sp)
	move.l	20(sp),-(sp)
	move.w	22(sp),-(sp)
	move.w	#300,-(sp)
	trap	#1
	lea	12(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Dpathconf:
	movem.l	d2/a2,-(sp)
	move.w	18(sp),-(sp)
	move.l	14(sp),-(sp)
	move.w	#292,-(sp)
	trap	#1
	lea	8(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Finstat:
	movem.l	d2/a2,-(sp)
	move.w	14(sp),-(sp)
	move.w	#261,-(sp)
	trap	#1
	lea	4(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Pkill:
	movem.l	d2/a2,-(sp)
	move.w	18(sp),-(sp)
	move.w	16(sp),-(sp)
	move.w	#273,-(sp)
	trap	#1
	lea	6(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Syield:
	movem.l	d2/a2,-(sp)
	move.w	#255,-(sp)
	trap	#1
	addq.l	#2,sp
	movem.l	(sp)+,d2/a2
	rts
_Prenice:
	movem.l	d2/a2,-(sp)
	move.w	18(sp),-(sp)
	move.w	16(sp),-(sp)
	move.w	#295,-(sp)
	trap	#1
	lea	6(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Psetpgrp:
	movem.l	d2/a2,-(sp)
	move.w	18(sp),-(sp)
	move.w	16(sp),-(sp)
	move.w	#270,-(sp)
	trap	#1
	lea	6(sp),sp
	movem.l	(sp)+,d2/a2
	rts
_Psignal:
	movem.l	d2/a2,-(sp)
	move.l	16(sp),-(sp)
	move.w	18(sp),-(sp)
	move.w	#274,-(sp)
	trap	#1
	lea	8(sp),sp
	movem.l	(sp)+,d2/a2
	rts
