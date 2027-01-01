; The start of a program for SpriNTtoDOS: gives back the memory it does not need, splits the command line, calls main. As start.s does on the
; Atari. Copyright (c) 2027 Francis C Bullen. MIT licence, see LICENSE.
	section	text
__start32:
	cld
	mov	ebp, [esp+4]		; the base page
	mov	[__basepage], ebp
	mov	eax, [ebp+$18]		; the bss, and what it has
	add	eax, [ebp+$1c]
	mov	[__stack_low], eax
	cmp	byte [ebp+$ff], $ac	; the AES has started it as an accessory: its memory is as large as it has to be
	jne	.app
	mov	word [__isacc], 1
	mov	eax, [ebp+4]
	and	eax, -16
	mov	esp, eax
	jmp	.acc
.app:	add	eax, __stack_size
	and	eax, -16
	mov	esp, eax
	sub	eax, ebp
	push	eax			; Mshrink
	push	ebp
	push	word 0
	push	word $4a
	int	$81
	add	esp, 12
.acc:
	ifd	__FPU
	fninit
	push	$5a5a
	fnstsw	word [esp]
	pop	eax
	test	ax, ax			; 0: there is a coprocessor
	je	.fpu
	push	.nofpu			; Cconws
	push	word 9
	int	$81
	add	esp, 6
	push	word 1			; Pterm
	push	word $4c
	int	$81
.nofpu:	dc.b	"This program needs a maths coprocessor.",13,10,0
.fpu:
	push	$27f			; results are doubles, as C has them
	fldcw	word [esp]
	pop	eax
	endc
	lea	esi, [ebp+$81]		; the command line
	movzx	ecx, byte [ebp+$80]
	mov	edi, __line
	mov	edx, edi
	and	ecx, 127
	rep	movsb
	mov	byte [edi], 0
	mov	edi, __argv
	mov	dword [edi], __none	; argv[0]
	mov	ecx, 1
.skip:	mov	al, [edx]
	inc	edx
	test	al, al
	je	.done
	cmp	al, 32
	jbe	.skip
	cmp	ecx, 64
	jae	.done
	cmp	al, 34			; "a word with spaces"
	je	.quote
	lea	eax, [edx-1]
	mov	[edi+ecx*4], eax
	inc	ecx
.word:	mov	al, [edx]
	inc	edx
	test	al, al
	je	.done
	cmp	al, 32
	ja	.word
	mov	byte [edx-1], 0
	jmp	.skip
.quote:	mov	[edi+ecx*4], edx
	inc	ecx
.q:	mov	al, [edx]
	inc	edx
	test	al, al
	je	.done
	cmp	al, 34
	jne	.q
	mov	byte [edx-1], 0
	jmp	.skip
.done:	mov	dword [edi+ecx*4], 0
	xor	ebp, ebp
	push	edi
	push	ecx
	call	_main
	push	eax
	call	_exit
__exit:	push	word [esp+4]
	push	word $4c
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
