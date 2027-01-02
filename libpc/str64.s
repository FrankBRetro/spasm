; the string routines that programs lean on most, with 64 bits. Copyright (c) 2027 Francis C Bullen. MIT licence
	section	text
_strlen:
	mov	ecx, [rsp+8]
	mov	eax, ecx
.l:	cmp	byte [rax], 0
	je	.e
	inc	eax
	jmp	.l
.e:	sub	eax, ecx
	ret
_strcpy:
	mov	ecx, [rsp+8]
	mov	edx, [rsp+16]
.l:	mov	al, [rdx]
	mov	[rcx], al
	inc	edx
	inc	ecx
	test	al, al
	jne	.l
	mov	eax, [rsp+8]
	ret
_strcmp:
	mov	ecx, [rsp+8]
	mov	edx, [rsp+16]
.l:	movzx	eax, byte [rcx]
	cmp	al, [rdx]
	jne	.e
	inc	ecx
	inc	edx
	test	al, al
	jne	.l
	xor	eax, eax
	ret
.e:	movzx	ecx, byte [rdx]
	sub	eax, ecx
	ret
_strncmp:
	mov	ecx, [rsp+8]
	mov	edx, [rsp+16]
	mov	r8d, [rsp+24]
.l:	test	r8d, r8d
	je	.same
	movzx	eax, byte [rcx]
	cmp	al, [rdx]
	jne	.e
	inc	ecx
	inc	edx
	dec	r8d
	test	al, al
	jne	.l
.same:	xor	eax, eax
	ret
.e:	movzx	ecx, byte [rdx]
	sub	eax, ecx
	ret
_strchr:
	mov	eax, [rsp+8]
	mov	ecx, [rsp+16]
.l:	cmp	[rax], cl
	je	.e
	cmp	byte [rax], 0
	je	.no
	inc	eax
	jmp	.l
.no:	xor	eax, eax
.e:	ret
_memcmp:
	mov	r8d, [rsp+8]
	mov	r9d, [rsp+16]
	mov	ecx, [rsp+24]
.long:	sub	ecx, 8			; 8 at a time while they are the same
	jb	.few
	mov	rax, [r8]
	cmp	rax, [r9]
	jne	.few
	add	r8d, 8
	add	r9d, 8
	jmp	.long
.few:	add	ecx, 8
	xor	eax, eax
.l:	dec	ecx
	js	.e
	movzx	eax, byte [r8]
	movzx	edx, byte [r9]
	inc	r8d
	inc	r9d
	sub	eax, edx
	je	.l
.e:	ret
_memmove:
	mov	eax, [rsp+8]
	mov	ecx, [rsp+16]
	cmp	eax, ecx
	jbe	_memcpy
	add	ecx, [rsp+24]
	cmp	eax, ecx
	jae	_memcpy
	push	rsi			; they overlap: from the end
	push	rdi
	mov	ecx, [rsp+40]
	mov	esi, [rsp+32]
	mov	edi, [rsp+24]
	lea	rsi, [rsi+rcx-1]
	lea	rdi, [rdi+rcx-1]
	std
	rep	movsb
	cld
	pop	rdi
	pop	rsi
	ret
_memcpy:
	push	rsi
	push	rdi
	mov	edi, [rsp+24]
	mov	esi, [rsp+32]
	mov	ecx, [rsp+40]
	mov	edx, ecx
	mov	eax, edi
	shr	ecx, 3
	rep	movsq
	mov	ecx, edx
	and	ecx, 7
	rep	movsb
	pop	rdi
	pop	rsi
	ret
_memset:
	push	rdi
	mov	edi, [rsp+16]
	movzx	eax, byte [rsp+24]
	mov	ecx, [rsp+32]
	mov	rdx, $01010101:$01010101
	imul	rax, rdx
	mov	edx, ecx
	shr	ecx, 3
	rep	stosq
	mov	ecx, edx
	and	ecx, 7
	rep	stosb
	mov	eax, [rsp+16]
	pop	rdi
	ret
