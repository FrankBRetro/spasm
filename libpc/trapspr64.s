; Made by scripts/mktraps64.py. The calls of GEMDOS, BIOS and XBIOS for programs with 64 bits on SpriNTtoDOS: as on the Atari, words and longs on the stack and the number on top, but with INT $81, $8D and $8E. Copyright (c) 2027 Francis C Bullen. MIT licence, see LICENSE.
	section	text
_Pterm0:
	sub	rsp, 16
	mov	word [rsp+0], 0
	int	$81
	add	rsp, 16
	ret
_Cconin:
	sub	rsp, 16
	mov	word [rsp+0], 1
	int	$81
	add	rsp, 16
	ret
_Cconout:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], 2
	int	$81
	add	rsp, 16
	ret
_Crawio:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], 6
	int	$81
	add	rsp, 16
	ret
_Crawcin:
	sub	rsp, 16
	mov	word [rsp+0], 7
	int	$81
	add	rsp, 16
	ret
_Cnecin:
	sub	rsp, 16
	mov	word [rsp+0], 8
	int	$81
	add	rsp, 16
	ret
_Cconws:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], 9
	int	$81
	add	rsp, 16
	ret
_Cconis:
	sub	rsp, 16
	mov	word [rsp+0], 11
	int	$81
	add	rsp, 16
	ret
_Dsetdrv:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], 14
	int	$81
	add	rsp, 16
	ret
_Dgetdrv:
	sub	rsp, 16
	mov	word [rsp+0], 25
	int	$81
	add	rsp, 16
	ret
_Fsetdta:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], 26
	int	$81
	add	rsp, 16
	ret
_Tgetdate:
	sub	rsp, 16
	mov	word [rsp+0], 42
	int	$81
	add	rsp, 16
	ret
_Tgettime:
	sub	rsp, 16
	mov	word [rsp+0], 44
	int	$81
	add	rsp, 16
	ret
_Fgetdta:
	sub	rsp, 16
	mov	word [rsp+0], 47
	int	$81
	add	rsp, 16
	ret
_Sversion:
	sub	rsp, 16
	mov	word [rsp+0], 48
	int	$81
	add	rsp, 16
	ret
_Dfree:
	sub	rsp, 16
	mov	eax, [rsp+32]
	mov	[rsp+6], ax
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], 54
	int	$81
	add	rsp, 16
	ret
_Dcreate:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], 57
	int	$81
	add	rsp, 16
	ret
_Ddelete:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], 58
	int	$81
	add	rsp, 16
	ret
_Dsetpath:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], 59
	int	$81
	add	rsp, 16
	ret
_Fcreate:
	sub	rsp, 16
	mov	eax, [rsp+32]
	mov	[rsp+6], ax
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], 60
	int	$81
	add	rsp, 16
	ret
_Fopen:
	sub	rsp, 16
	mov	eax, [rsp+32]
	mov	[rsp+6], ax
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], 61
	int	$81
	add	rsp, 16
	ret
_Fclose:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], 62
	int	$81
	add	rsp, 16
	ret
_Fread:
	sub	rsp, 16
	mov	eax, [rsp+40]
	mov	[rsp+8], eax
	mov	eax, [rsp+32]
	mov	[rsp+4], eax
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], 63
	int	$81
	add	rsp, 16
	ret
_Fwrite:
	sub	rsp, 16
	mov	eax, [rsp+40]
	mov	[rsp+8], eax
	mov	eax, [rsp+32]
	mov	[rsp+4], eax
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], 64
	int	$81
	add	rsp, 16
	ret
_Fdelete:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], 65
	int	$81
	add	rsp, 16
	ret
_Fseek:
	sub	rsp, 16
	mov	eax, [rsp+40]
	mov	[rsp+8], ax
	mov	eax, [rsp+32]
	mov	[rsp+6], ax
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], 66
	int	$81
	add	rsp, 16
	ret
_Fattrib:
	sub	rsp, 16
	mov	eax, [rsp+40]
	mov	[rsp+8], ax
	mov	eax, [rsp+32]
	mov	[rsp+6], ax
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], 67
	int	$81
	add	rsp, 16
	ret
_Mxalloc:
	sub	rsp, 16
	mov	eax, [rsp+32]
	mov	[rsp+6], ax
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], 68
	int	$81
	add	rsp, 16
	ret
_Dgetpath:
	sub	rsp, 16
	mov	eax, [rsp+32]
	mov	[rsp+6], ax
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], 71
	int	$81
	add	rsp, 16
	ret
_Malloc:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], 72
	int	$81
	add	rsp, 16
	ret
_Mfree:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], 73
	int	$81
	add	rsp, 16
	ret
_Pexec:
	sub	rsp, 16
	mov	eax, [rsp+48]
	mov	[rsp+12], eax
	mov	eax, [rsp+40]
	mov	[rsp+8], eax
	mov	eax, [rsp+32]
	mov	[rsp+4], eax
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], 75
	int	$81
	add	rsp, 16
	ret
_Fsfirst:
	sub	rsp, 16
	mov	eax, [rsp+32]
	mov	[rsp+6], ax
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], 78
	int	$81
	add	rsp, 16
	ret
_Fsnext:
	sub	rsp, 16
	mov	word [rsp+0], 79
	int	$81
	add	rsp, 16
	ret
_Frename:
	sub	rsp, 16
	mov	eax, [rsp+40]
	mov	[rsp+8], eax
	mov	eax, [rsp+32]
	mov	[rsp+4], eax
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], 86
	int	$81
	add	rsp, 16
	ret
_Bconstat:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], 1
	int	$8d
	add	rsp, 16
	ret
_Bconin:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], 2
	int	$8d
	add	rsp, 16
	ret
_Bconout:
	sub	rsp, 16
	mov	eax, [rsp+32]
	mov	[rsp+4], ax
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], 3
	int	$8d
	add	rsp, 16
	ret
_Kbshift:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], 11
	int	$8d
	add	rsp, 16
	ret
_Getrez:
	sub	rsp, 16
	mov	word [rsp+0], 4
	int	$8e
	add	rsp, 16
	ret
_Random:
	sub	rsp, 16
	mov	word [rsp+0], 17
	int	$8e
	add	rsp, 16
	ret
_Vsync:
	sub	rsp, 16
	mov	word [rsp+0], 37
	int	$8e
	add	rsp, 16
	ret
_Fdup:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], 69
	int	$81
	add	rsp, 16
	ret
_Fforce:
	sub	rsp, 16
	mov	eax, [rsp+32]
	mov	[rsp+4], ax
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], 70
	int	$81
	add	rsp, 16
	ret
_Pwaitpid:
	sub	rsp, 16
	mov	eax, [rsp+40]
	mov	[rsp+6], eax
	mov	eax, [rsp+32]
	mov	[rsp+4], ax
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], 314
	int	$81
	add	rsp, 16
	ret
_Pgetpid:
	sub	rsp, 16
	mov	word [rsp+0], 267
	int	$81
	add	rsp, 16
	ret
_Fdatime:
	sub	rsp, 16
	mov	eax, [rsp+40]
	mov	[rsp+8], ax
	mov	eax, [rsp+32]
	mov	[rsp+6], ax
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], 87
	int	$81
	add	rsp, 16
	ret
_Cconrs:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], 10
	int	$81
	add	rsp, 16
	ret
_Dopendir:
	sub	rsp, 16
	mov	eax, [rsp+32]
	mov	[rsp+6], ax
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], 296
	int	$81
	add	rsp, 16
	ret
_Dreaddir:
	sub	rsp, 16
	mov	eax, [rsp+40]
	mov	[rsp+8], eax
	mov	eax, [rsp+32]
	mov	[rsp+4], eax
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], 297
	int	$81
	add	rsp, 16
	ret
_Dclosedir:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], 299
	int	$81
	add	rsp, 16
	ret
_Fxattr:
	sub	rsp, 16
	mov	eax, [rsp+40]
	mov	[rsp+8], eax
	mov	eax, [rsp+32]
	mov	[rsp+4], eax
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], 300
	int	$81
	add	rsp, 16
	ret
_Dpathconf:
	sub	rsp, 16
	mov	eax, [rsp+32]
	mov	[rsp+6], ax
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], 292
	int	$81
	add	rsp, 16
	ret
_Finstat:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], 261
	int	$81
	add	rsp, 16
	ret
_Pkill:
	sub	rsp, 16
	mov	eax, [rsp+32]
	mov	[rsp+4], ax
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], 273
	int	$81
	add	rsp, 16
	ret
_Syield:
	sub	rsp, 16
	mov	word [rsp+0], 255
	int	$81
	add	rsp, 16
	ret
_Prenice:
	sub	rsp, 16
	mov	eax, [rsp+32]
	mov	[rsp+4], ax
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], 295
	int	$81
	add	rsp, 16
	ret
_Psetpgrp:
	sub	rsp, 16
	mov	eax, [rsp+32]
	mov	[rsp+4], ax
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], 270
	int	$81
	add	rsp, 16
	ret
_Psignal:
	sub	rsp, 16
	mov	eax, [rsp+32]
	mov	[rsp+4], eax
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], 274
	int	$81
	add	rsp, 16
	ret
_Fpipe:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], $100
	int	$81
	add	rsp, 16
	ret
_Fcntl:
	sub	rsp, 16
	mov	eax, [rsp+40]
	mov	[rsp+8], ax
	mov	eax, [rsp+32]
	mov	[rsp+4], eax
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], $104
	int	$81
	add	rsp, 16
	ret
_Foutstat:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], $106
	int	$81
	add	rsp, 16
	ret
_Pfork:
	sub	rsp, 16
	mov	word [rsp+0], $11b
	int	$81
	add	rsp, 16
	ret
_Pusrval:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], $118
	int	$81
	add	rsp, 16
	ret
_Pgetppid:
	sub	rsp, 16
	mov	word [rsp+0], $10c
	int	$81
	add	rsp, 16
	ret
_Pmsg:
	sub	rsp, 16
	mov	eax, [rsp+40]
	mov	[rsp+8], eax
	mov	eax, [rsp+32]
	mov	[rsp+4], eax
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], $125
	int	$81
	add	rsp, 16
	ret
_Psemaphore:
	sub	rsp, 16
	mov	eax, [rsp+40]
	mov	[rsp+8], eax
	mov	eax, [rsp+32]
	mov	[rsp+4], eax
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], $134
	int	$81
	add	rsp, 16
	ret
_Fselect:
	sub	rsp, 16
	mov	eax, [rsp+48]
	mov	[rsp+12], eax
	mov	eax, [rsp+40]
	mov	[rsp+8], eax
	mov	eax, [rsp+32]
	mov	[rsp+4], eax
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], $11d
	int	$81
	add	rsp, 16
	ret
_Talarm:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], $120
	int	$81
	add	rsp, 16
	ret
_Pause:
	sub	rsp, 16
	mov	word [rsp+0], $121
	int	$81
	add	rsp, 16
	ret
_Psigblock:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], $116
	int	$81
	add	rsp, 16
	ret
_Psigsetmask:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], $117
	int	$81
	add	rsp, 16
	ret
_Psigreturn:
	sub	rsp, 16
	mov	word [rsp+0], $11a
	int	$81
	add	rsp, 16
	ret
_Dcntl:
	sub	rsp, 16
	mov	eax, [rsp+40]
	mov	[rsp+8], eax
	mov	eax, [rsp+32]
	mov	[rsp+4], eax
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], $130
	int	$81
	add	rsp, 16
	ret
_Shutdown:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], $151
	int	$81
	add	rsp, 16
	ret
_Pterm:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], $4c
	int	$81
	add	rsp, 16
	ret
_spr_sleep:
	sub	rsp, 16
	mov	eax, [rsp+48]
	mov	[rsp+12], ax
	mov	eax, [rsp+40]
	mov	[rsp+10], ax
	mov	eax, [rsp+32]
	mov	[rsp+6], eax
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], $1f0
	int	$81
	add	rsp, 16
	ret
_spr_wake:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], $1f1
	int	$81
	add	rsp, 16
	ret
_spr_setting:
	sub	rsp, 16
	mov	eax, [rsp+32]
	mov	[rsp+4], ax
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], $1f6
	int	$81
	add	rsp, 16
	ret
_spr_list:
	sub	rsp, 16
	mov	eax, [rsp+40]
	mov	[rsp+8], ax
	mov	eax, [rsp+32]
	mov	[rsp+4], eax
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], $1fe
	int	$81
	add	rsp, 16
	ret
_spr_semwords:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], $1ff
	int	$81
	add	rsp, 16
	ret
_spr_thread:
	sub	rsp, 32
	mov	eax, [rsp+72]
	mov	[rsp+18], eax
	mov	eax, [rsp+64]
	mov	[rsp+14], eax
	mov	eax, [rsp+56]
	mov	[rsp+10], eax
	mov	eax, [rsp+48]
	mov	[rsp+6], eax
	mov	eax, [rsp+40]
	mov	[rsp+2], eax
	mov	word [rsp+0], $1f8
	int	$81
	add	rsp, 32
	ret
_spr_thread_exit:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], $1f9
	int	$81
	add	rsp, 16
	ret
_spr_thread_join:
	sub	rsp, 16
	mov	eax, [rsp+40]
	mov	[rsp+8], eax
	mov	eax, [rsp+32]
	mov	[rsp+4], eax
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], $1fa
	int	$81
	add	rsp, 16
	ret
_spr_thread_self:
	sub	rsp, 16
	mov	word [rsp+0], $1fb
	int	$81
	add	rsp, 16
	ret
_spr_wait:
	sub	rsp, 16
	mov	eax, [rsp+40]
	mov	[rsp+10], eax
	mov	eax, [rsp+32]
	mov	[rsp+6], eax
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], $1fc
	int	$81
	add	rsp, 16
	ret
_spr_wakeup:
	sub	rsp, 16
	mov	eax, [rsp+32]
	mov	[rsp+6], eax
	mov	eax, [rsp+24]
	mov	[rsp+2], eax
	mov	word [rsp+0], $1fd
	int	$81
	add	rsp, 16
	ret
__spr_low:
	sub	rsp, 16
	mov	eax, [rsp+24]
	mov	[rsp+2], ax
	mov	word [rsp+0], $1f7
	int	$81
	add	rsp, 16
	ret
__spr_page:
	sub	rsp, 16
	mov	word [rsp+0], $1f2
	int	$81
	add	rsp, 16
	ret
; long thr_swap(volatile long *addr, long v)
_thr_swap:
	mov	ecx, [rsp+8]
	mov	eax, [rsp+16]
	xchg	eax, [rcx]
	ret
__thread_fpu:
	ret
_Pvfork:				; the child comes back first and uses the same stack: the way back must not be on it
	pop	rcx
	push	word $113
	int	$81
	add	rsp, 2
	push	rcx
	ret
