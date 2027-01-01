; setjmp and longjmp with 32 bits. Copyright (c) 2027 Francis C Bullen. MIT licence
	section	text
_setjmp:
	mov	ecx, [esp+4]
	mov	eax, [esp]
	mov	[ecx], eax
	mov	[ecx+4], ebx
	mov	[ecx+8], esi
	mov	[ecx+12], edi
	mov	[ecx+16], ebp
	mov	[ecx+20], esp
	xor	eax, eax
	ret
_longjmp:
	mov	ecx, [esp+4]
	mov	eax, [esp+8]
	test	eax, eax
	jne	.ok
	inc	eax
.ok:	mov	ebx, [ecx+4]
	mov	esi, [ecx+8]
	mov	edi, [ecx+12]
	mov	ebp, [ecx+16]
	mov	esp, [ecx+20]
	mov	ecx, [ecx]
	mov	[esp], ecx
	ret
