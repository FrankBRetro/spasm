; long long for spcc86 with 32 bits: two of them on the stack, the answer in EDX:EAX. Copyright (c) 2027 Francis C Bullen. MIT licence
	section	text
__llmul:
	mov	eax, [esp+4]
	mov	ecx, [esp+16]
	imul	ecx, eax
	mov	edx, [esp+8]
	imul	edx, [esp+12]
	add	ecx, edx
	mul	dword [esp+12]
	add	edx, ecx
	ret
__llshl:
	mov	eax, [esp+4]
	mov	edx, [esp+8]
	mov	ecx, [esp+12]
	test	cl, 32
	jne	.far
	shld	edx, eax, cl
	shl	eax, cl
	ret
.far:	mov	edx, eax
	xor	eax, eax
	shl	edx, cl
	ret
__llushr:
	mov	eax, [esp+4]
	mov	edx, [esp+8]
	mov	ecx, [esp+12]
	test	cl, 32
	jne	.far
	shrd	eax, edx, cl
	shr	edx, cl
	ret
.far:	mov	eax, edx
	xor	edx, edx
	shr	eax, cl
	ret
__llshr:
	mov	eax, [esp+4]
	mov	edx, [esp+8]
	mov	ecx, [esp+12]
	test	cl, 32
	jne	.far
	shrd	eax, edx, cl
	sar	edx, cl
	ret
.far:	mov	eax, edx
	sar	edx, 31
	sar	eax, cl
	ret
; edx:eax / ecx:ebx -> the quotient in edx:eax, the rest in edi:esi
div64:	test	ecx, ecx
	jne	.long
	mov	esi, eax		; by 32 bits: two steps
	mov	eax, edx
	xor	edx, edx
	div	ebx
	mov	edi, eax
	mov	eax, esi
	div	ebx
	mov	esi, edx
	mov	edx, edi
	xor	edi, edi
	ret
.long:	xor	esi, esi		; the quotient has less than 32 bits
	xor	edi, edi
	push	ebp
	mov	ebp, 64
.bit:	shl	eax, 1
	rcl	edx, 1
	rcl	esi, 1
	rcl	edi, 1
	cmp	edi, ecx
	jb	.next
	ja	.take
	cmp	esi, ebx
	jb	.next
.take:	sub	esi, ebx
	sbb	edi, ecx
	inc	eax
.next:	dec	ebp
	jne	.bit
	pop	ebp
	ret
enter64:				; the two numbers to edx:eax and ecx:ebx; the registers are on the stack
	mov	eax, [esp+20]
	mov	edx, [esp+24]
	mov	ebx, [esp+28]
	mov	ecx, [esp+32]
	ret
__lludiv:
	push	ebx
	push	esi
	push	edi
	call	enter64
	call	div64
	pop	edi
	pop	esi
	pop	ebx
	ret
__llumod:
	push	ebx
	push	esi
	push	edi
	call	enter64
	call	div64
	mov	eax, esi
	mov	edx, edi
	pop	edi
	pop	esi
	pop	ebx
	ret
abs64:	test	ecx, ecx
	jns	.b
	neg	ebx
	adc	ecx, 0
	neg	ecx
.b:	test	edx, edx
	jns	.a
	neg	eax
	adc	edx, 0
	neg	edx
.a:	ret
__lldiv:
	push	ebx
	push	esi
	push	edi
	call	enter64
	call	abs64
	call	div64
	mov	ecx, [esp+20]
	xor	ecx, [esp+28]
	jns	.ok
	neg	eax
	adc	edx, 0
	neg	edx
.ok:	pop	edi
	pop	esi
	pop	ebx
	ret
__llmod:
	push	ebx
	push	esi
	push	edi
	call	enter64
	call	abs64
	call	div64
	mov	eax, esi
	mov	edx, edi
	cmp	dword [esp+20], 0
	jns	.ok
	neg	eax
	adc	edx, 0
	neg	edx
.ok:	pop	edi
	pop	esi
	pop	ebx
	ret
