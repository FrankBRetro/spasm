; The start of a program with 64 bits for SpriNTtoDOS, as startspr.s for those with 32. The address of the base page is at 8(RSP).
; Copyright (c) 2027 Francis C Bullen. MIT licence, see LICENSE.
	section	text
__start32:
	cld
	mov	ebp, [rsp+8]		; the base page
	mov	[__basepage], ebp
	mov	eax, [rbp+$18]		; the bss, and what it has
	add	eax, [rbp+$1c]
	mov	[__stack_low], eax
	cmp	byte [rbp+$ff], $ac	; the AES has started it as an accessory: its memory is as large as it has to be
	jne	.app
	mov	word [__isacc], 1
	mov	eax, [rbp+4]
	and	eax, -16
	mov	esp, eax
	jmp	.acc
.app:	add	eax, __stack_size
	and	eax, -16
	mov	esp, eax
	sub	eax, ebp
	sub	rsp, 16
	mov	[rsp+8], eax		; Mshrink
	mov	[rsp+4], ebp
	mov	dword [rsp], $4a
	int	$81
	add	rsp, 16
.acc:	lea	esi, [rbp+$81]		; the command line
	movzx	ecx, byte [rbp+$80]
	mov	edi, __line
	mov	edx, edi
	and	ecx, 127
	rep	movsb
	mov	byte [rdi], 0
	mov	edi, __argv
	mov	dword [rdi], __none	; argv[0]
	mov	ecx, 1
.skip:	mov	al, [rdx]
	inc	edx
	test	al, al
	je	.done
	cmp	al, 32
	jbe	.skip
	cmp	ecx, 64
	jae	.done
	cmp	al, 34			; "a word with spaces"
	je	.quote
	lea	eax, [rdx-1]
	mov	[rdi+rcx*4], eax
	inc	ecx
.word:	mov	al, [rdx]
	inc	edx
	test	al, al
	je	.done
	cmp	al, 32
	ja	.word
	mov	byte [rdx-1], 0
	jmp	.skip
.quote:	mov	[rdi+rcx*4], edx
	inc	ecx
.q:	mov	al, [rdx]
	inc	edx
	test	al, al
	je	.done
	cmp	al, 34
	jne	.q
	mov	byte [rdx-1], 0
	jmp	.skip
.done:	mov	dword [rdi+rcx*4], 0
	xor	ebp, ebp
	push	rdi
	push	rcx
	call	_main
	push	rax
	call	_exit
__exit:	mov	ax, [rsp+8]
	sub	rsp, 8
	mov	word [rsp], $4c
	mov	[rsp+2], ax
	int	$81
	section	data
	even
__lib_lock:	dc.l	0		; see stdlib.h
__debugged:	dc.w	0
__isacc:	dc.w	0
__none:	dc.w	0
	section	bss
	even
__basepage:	ds.l	1
__stack_low:	ds.l	1
__line:	ds.b	130
	even
__argv:	ds.l	66
