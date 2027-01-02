; GEM for programs with 64 bits on SpriNTtoDOS: INT $82, which GEM in EAX and its parameters at EDX. Copyright (c) 2027 Francis C Bullen. MIT licence, see LICENSE.
	section	text
; int gemtrap(void *pb, int which): 200 the AES, $73 the VDI
_gemtrap:
	mov	edx, [rsp+8]
	mov	eax, [rsp+16]
	int	$82
	ret
; is there a GDOS? 0: no. And which: '_FSM' with XGDOS, -2 without
_vq_gdos:
	call	_vq_vgdos
	cmp	eax, -2
	setne	al
	movzx	eax, al
	ret
_vq_vgdos:
	mov	eax, -2
	int	$82
	ret
; void thr_aes(void *pb): the AES, for a thread with a parameter block of its own
_thr_aes:
	mov	edx, [rsp+8]
	mov	eax, 200
	int	$82
	ret
; the AES draws the background, whichever program is running: our Draw routine is called from in there. The parameter block is at 8(rsp)
__desk_glue:
	cmp	byte [__desk_busy], 0
	jne	.no
	mov	byte [__desk_busy], 1
	mov	eax, [rsp+8]
	push	rax
	call	__desk_paint
	pop	rcx
	mov	byte [__desk_busy], 0
.no:	xor	eax, eax
	ret
; int fine_part(...): the parts of themes that are drawn dot by dot. Not here: the plain ones
__fine_part:
	xor	eax, eax
	ret
; long port_trap(int which, const short *words, int n), for port.c: n words to the stack, the first one last, then GEMDOS (1), the BIOS (13) or the XBIOS (14)
__port_trap:
	push	rbp
	mov	rbp, rsp
	mov	edx, [rbp+24]
	mov	ecx, [rbp+32]
	lea	eax, [rcx*2+15]
	and	eax, -16
	sub	rsp, rax
	jrcxz	.go
.word:	mov	ax, [rdx+rcx*2-2]
	mov	[rsp+rcx*2-2], ax
	dec	ecx
	jne	.word
.go:	mov	eax, [rbp+16]
	cmp	eax, 13
	je	.bios
	cmp	eax, 14
	je	.xbios
	int	$81
	jmp	.back
.bios:	int	$8d
	jmp	.back
.xbios:	int	$8e
.back:	leave
	ret
	section	bss
__desk_busy: ds.b	4
