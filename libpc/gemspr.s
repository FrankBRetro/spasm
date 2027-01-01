; GEM for programs on SpriNTtoDOS: INT $82, which GEM in EAX and its parameters at EDX. Copyright (c) 2027 Francis C Bullen. MIT licence, see LICENSE.
	section	text
; int gemtrap(void *pb, int which): 200 the AES, $73 the VDI
_gemtrap:
	mov	edx, [esp+4]
	mov	eax, [esp+8]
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
	mov	edx, [esp+4]
	mov	eax, 200
	int	$82
	ret
; the AES draws the background, whichever program is running: our Draw routine is called from in there. The parameter block is at 4(esp)
__desk_glue:
	cmp	byte [__desk_busy], 0
	jne	.no
	mov	byte [__desk_busy], 1
	push	ebp
	push	ebx
	push	esi
	push	edi
	push	dword [esp+20]
	call	__desk_paint
	pop	ecx
	pop	edi
	pop	esi
	pop	ebx
	pop	ebp
	mov	byte [__desk_busy], 0
.no:	xor	eax, eax
	ret
; int fine_part(...): the parts of themes that are drawn dot by dot. Not here: the plain ones
__fine_part:
	xor	eax, eax
	ret
; long port_trap(int which, const short *words, int n), for port.c: n words to the stack, the first one last, then GEMDOS (1), the BIOS (13) or the XBIOS (14)
__port_trap:
	push	ebp
	mov	ebp, esp
	push	ebx
	push	esi
	push	edi
	mov	edx, [ebp+12]
	mov	ecx, [ebp+16]
	test	cl, 1			; the stack stays at a multiple of 4
	jz	.even
	push	word 0
.even:	jecxz	.go
.word:	push	word [edx+ecx*2-2]
	loop	.word
.go:	mov	eax, [ebp+8]
	cmp	eax, 13
	je	.bios
	cmp	eax, 14
	je	.xbios
	int	$81
	jmp	.back
.bios:	int	$8d
	jmp	.back
.xbios:	int	$8e
.back:	lea	esp, [ebp-12]
	pop	edi
	pop	esi
	pop	ebx
	pop	ebp
	ret
	section	bss
__desk_busy: ds.b	4
