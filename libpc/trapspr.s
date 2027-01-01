; The calls of GEMDOS, BIOS and XBIOS for programs on SpriNTtoDOS: as on the Atari, words and longs on the stack and the number on top, but with INT $81, $8D and $8E. Copyright (c) 2027 Francis C Bullen. MIT licence, see LICENSE.
	section	text
_Pterm0:
	push	word 0
	int	$81
	add	esp, 2
	ret
_Cconin:
	push	word 1
	int	$81
	add	esp, 2
	ret
_Cconout:
	push	word [esp+4]
	push	word 2
	int	$81
	add	esp, 4
	ret
_Crawio:
	push	word [esp+4]
	push	word 6
	int	$81
	add	esp, 4
	ret
_Crawcin:
	push	word 7
	int	$81
	add	esp, 2
	ret
_Cnecin:
	push	word 8
	int	$81
	add	esp, 2
	ret
_Cconws:
	push	dword [esp+4]
	push	word 9
	int	$81
	add	esp, 6
	ret
_Cconis:
	push	word 11
	int	$81
	add	esp, 2
	ret
_Dsetdrv:
	push	word [esp+4]
	push	word 14
	int	$81
	add	esp, 4
	ret
_Dgetdrv:
	push	word 25
	int	$81
	add	esp, 2
	ret
_Fsetdta:
	push	dword [esp+4]
	push	word 26
	int	$81
	add	esp, 6
	ret
_Tgetdate:
	push	word 42
	int	$81
	add	esp, 2
	ret
_Tgettime:
	push	word 44
	int	$81
	add	esp, 2
	ret
_Fgetdta:
	push	word 47
	int	$81
	add	esp, 2
	ret
_Sversion:
	push	word 48
	int	$81
	add	esp, 2
	ret
_Dfree:
	push	word [esp+8]
	push	dword [esp+6]
	push	word 54
	int	$81
	add	esp, 8
	ret
_Dcreate:
	push	dword [esp+4]
	push	word 57
	int	$81
	add	esp, 6
	ret
_Ddelete:
	push	dword [esp+4]
	push	word 58
	int	$81
	add	esp, 6
	ret
_Dsetpath:
	push	dword [esp+4]
	push	word 59
	int	$81
	add	esp, 6
	ret
_Fcreate:
	push	word [esp+8]
	push	dword [esp+6]
	push	word 60
	int	$81
	add	esp, 8
	ret
_Fopen:
	push	word [esp+8]
	push	dword [esp+6]
	push	word 61
	int	$81
	add	esp, 8
	ret
_Fclose:
	push	word [esp+4]
	push	word 62
	int	$81
	add	esp, 4
	ret
_Fread:
	push	dword [esp+12]
	push	dword [esp+12]
	push	word [esp+12]
	push	word 63
	int	$81
	add	esp, 12
	ret
_Fwrite:
	push	dword [esp+12]
	push	dword [esp+12]
	push	word [esp+12]
	push	word 64
	int	$81
	add	esp, 12
	ret
_Fdelete:
	push	dword [esp+4]
	push	word 65
	int	$81
	add	esp, 6
	ret
_Fseek:
	push	word [esp+12]
	push	word [esp+10]
	push	dword [esp+8]
	push	word 66
	int	$81
	add	esp, 10
	ret
_Fattrib:
	push	word [esp+12]
	push	word [esp+10]
	push	dword [esp+8]
	push	word 67
	int	$81
	add	esp, 10
	ret
_Mxalloc:
	push	word [esp+8]
	push	dword [esp+6]
	push	word 68
	int	$81
	add	esp, 8
	ret
_Dgetpath:
	push	word [esp+8]
	push	dword [esp+6]
	push	word 71
	int	$81
	add	esp, 8
	ret
_Malloc:
	push	dword [esp+4]
	push	word 72
	int	$81
	add	esp, 6
	ret
_Mfree:
	push	dword [esp+4]
	push	word 73
	int	$81
	add	esp, 6
	ret
_Pexec:
	push	dword [esp+16]
	push	dword [esp+16]
	push	dword [esp+16]
	push	word [esp+16]
	push	word 75
	int	$81
	add	esp, 16
	ret
_Fsfirst:
	push	word [esp+8]
	push	dword [esp+6]
	push	word 78
	int	$81
	add	esp, 8
	ret
_Fsnext:
	push	word 79
	int	$81
	add	esp, 2
	ret
_Frename:
	push	dword [esp+12]
	push	dword [esp+12]
	push	word [esp+12]
	push	word 86
	int	$81
	add	esp, 12
	ret
_Bconstat:
	push	word [esp+4]
	push	word 1
	int	$8d
	add	esp, 4
	ret
_Bconin:
	push	word [esp+4]
	push	word 2
	int	$8d
	add	esp, 4
	ret
_Bconout:
	push	word [esp+8]
	push	word [esp+6]
	push	word 3
	int	$8d
	add	esp, 6
	ret
_Kbshift:
	push	word [esp+4]
	push	word 11
	int	$8d
	add	esp, 4
	ret
_Getrez:
	push	word 4
	int	$8e
	add	esp, 2
	ret
_Random:
	push	word 17
	int	$8e
	add	esp, 2
	ret
_Vsync:
	push	word 37
	int	$8e
	add	esp, 2
	ret
_Fdup:
	push	word [esp+4]
	push	word 69
	int	$81
	add	esp, 4
	ret
_Fforce:
	push	word [esp+8]
	push	word [esp+6]
	push	word 70
	int	$81
	add	esp, 6
	ret
_Pwaitpid:
	push	dword [esp+12]
	push	word [esp+12]
	push	word [esp+10]
	push	word 314
	int	$81
	add	esp, 10
	ret
_Pgetpid:
	push	word 267
	int	$81
	add	esp, 2
	ret
_Fdatime:
	push	word [esp+12]
	push	word [esp+10]
	push	dword [esp+8]
	push	word 87
	int	$81
	add	esp, 10
	ret
_Cconrs:
	push	dword [esp+4]
	push	word 10
	int	$81
	add	esp, 6
	ret
_Dopendir:
	push	word [esp+8]
	push	dword [esp+6]
	push	word 296
	int	$81
	add	esp, 8
	ret
_Dreaddir:
	push	dword [esp+12]
	push	dword [esp+12]
	push	word [esp+12]
	push	word 297
	int	$81
	add	esp, 12
	ret
_Dclosedir:
	push	dword [esp+4]
	push	word 299
	int	$81
	add	esp, 6
	ret
_Fxattr:
	push	dword [esp+12]
	push	dword [esp+12]
	push	word [esp+12]
	push	word 300
	int	$81
	add	esp, 12
	ret
_Dpathconf:
	push	word [esp+8]
	push	dword [esp+6]
	push	word 292
	int	$81
	add	esp, 8
	ret
_Finstat:
	push	word [esp+4]
	push	word 261
	int	$81
	add	esp, 4
	ret
_Pkill:
	push	word [esp+8]
	push	word [esp+6]
	push	word 273
	int	$81
	add	esp, 6
	ret
_Syield:
	push	word 255
	int	$81
	add	esp, 2
	ret
_Prenice:
	push	word [esp+8]
	push	word [esp+6]
	push	word 295
	int	$81
	add	esp, 6
	ret
_Psetpgrp:
	push	word [esp+8]
	push	word [esp+6]
	push	word 270
	int	$81
	add	esp, 6
	ret
_Psignal:
	push	dword [esp+8]
	push	word [esp+8]
	push	word 274
	int	$81
	add	esp, 8
	ret
_Fpipe:
	push	dword [esp+4]
	push	word $100
	int	$81
	add	esp, 6
	ret
_Fcntl:
	push	word [esp+12]
	push	dword [esp+10]
	push	word [esp+10]
	push	word $104
	int	$81
	add	esp, 10
	ret
_Foutstat:
	push	word [esp+4]
	push	word $106
	int	$81
	add	esp, 4
	ret
_Pvfork:				; the child comes back first and uses the same stack: the way back must not be on it
	pop	ecx
	push	word $113
	int	$81
	add	esp, 2
	push	ecx
	ret
_Pfork:
	push	word $11b
	int	$81
	add	esp, 2
	ret
_Pusrval:
	push	dword [esp+4]
	push	word $118
	int	$81
	add	esp, 6
	ret
_Pgetppid:
	push	word $10c
	int	$81
	add	esp, 2
	ret
_Pmsg:
	push	dword [esp+12]
	push	dword [esp+12]
	push	word [esp+12]
	push	word $125
	int	$81
	add	esp, 12
	ret
_Psemaphore:
	push	dword [esp+12]
	push	dword [esp+12]
	push	word [esp+12]
	push	word $134
	int	$81
	add	esp, 12
	ret
_Fselect:
	push	dword [esp+16]
	push	dword [esp+16]
	push	dword [esp+16]
	push	word [esp+16]
	push	word $11d
	int	$81
	add	esp, 16
	ret
_Talarm:
	push	dword [esp+4]
	push	word $120
	int	$81
	add	esp, 6
	ret
_Pause:
	push	word $121
	int	$81
	add	esp, 2
	ret
_Psigblock:
	push	dword [esp+4]
	push	word $116
	int	$81
	add	esp, 6
	ret
_Psigsetmask:
	push	dword [esp+4]
	push	word $117
	int	$81
	add	esp, 6
	ret
_Psigreturn:
	push	word $11a
	int	$81
	add	esp, 2
	ret
_Dcntl:
	push	dword [esp+12]
	push	dword [esp+12]
	push	word [esp+12]
	push	word $130
	int	$81
	add	esp, 12
	ret
_Shutdown:
	push	dword [esp+4]
	push	word $151
	int	$81
	add	esp, 6
	ret
_Pterm:
	push	word [esp+4]
	push	word $4c
	int	$81
	add	esp, 4
	ret
_spr_sleep:
	push	word [esp+16]
	push	word [esp+14]
	push	dword [esp+12]
	push	dword [esp+12]
	push	word $1f0
	int	$81
	add	esp, 14
	ret
_spr_wake:
	push	dword [esp+4]
	push	word $1f1
	int	$81
	add	esp, 6
	ret
_spr_setting:
	push	word [esp+8]
	push	word [esp+6]
	push	word $1f6
	int	$81
	add	esp, 6
	ret
_spr_list:
	push	word [esp+12]
	push	dword [esp+10]
	push	word [esp+10]
	push	word $1fe
	int	$81
	add	esp, 10
	ret
_spr_semwords:
	push	dword [esp+4]
	push	word $1ff
	int	$81
	add	esp, 6
	ret
_spr_thread:
	push	dword [esp+20]
	push	dword [esp+20]
	push	dword [esp+20]
	push	dword [esp+20]
	push	dword [esp+20]
	push	word $1f8
	int	$81
	add	esp, 22
	ret
_spr_thread_exit:
	push	dword [esp+4]
	push	word $1f9
	int	$81
	add	esp, 6
	ret
_spr_thread_join:
	push	dword [esp+12]
	push	dword [esp+12]
	push	word [esp+12]
	push	word $1fa
	int	$81
	add	esp, 12
	ret
_spr_thread_self:
	push	word $1fb
	int	$81
	add	esp, 2
	ret
_spr_wait:
	push	dword [esp+12]
	push	dword [esp+12]
	push	dword [esp+12]
	push	word $1fc
	int	$81
	add	esp, 14
	ret
_spr_wakeup:
	push	dword [esp+8]
	push	dword [esp+8]
	push	word $1fd
	int	$81
	add	esp, 10
	ret
; long thr_swap(volatile long *addr, long v)
_thr_swap:
	mov	ecx, [esp+4]
	mov	eax, [esp+8]
	xchg	eax, [ecx]
	ret
__thread_fpu:
	ifd	__FPU
	fninit
	push	$27f
	fldcw	word [esp]
	pop	eax
	endc
	ret
__spr_low:
	push	word [esp+4]
	push	word $1f7
	int	$81
	add	esp, 4
	ret
__spr_page:
	push	word $1f2
	int	$81
	add	esp, 2
	ret
