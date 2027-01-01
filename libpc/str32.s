; the string routines that programs lean on most, with 32 bits. Copyright (c) 2027 Francis C Bullen. MIT licence
	section	text
_strlen:
	mov	ecx, [esp+4]
	mov	eax, ecx
.l:	cmp	byte [eax], 0
	je	.e
	inc	eax
	jmp	.l
.e:	sub	eax, ecx
	ret
_strcpy:
	mov	ecx, [esp+4]
	mov	edx, [esp+8]
.l:	mov	al, [edx]
	mov	[ecx], al
	inc	edx
	inc	ecx
	test	al, al
	jne	.l
	mov	eax, [esp+4]
	ret
_strcmp:
	mov	ecx, [esp+4]
	mov	edx, [esp+8]
.l:	movzx	eax, byte [ecx]
	cmp	al, [edx]
	jne	.e
	inc	ecx
	inc	edx
	test	al, al
	jne	.l
	xor	eax, eax
	ret
.e:	movzx	ecx, byte [edx]
	sub	eax, ecx
	ret
_strncmp:
	push	ebx
	mov	ecx, [esp+8]
	mov	edx, [esp+12]
	mov	ebx, [esp+16]
.l:	test	ebx, ebx
	je	.same
	movzx	eax, byte [ecx]
	cmp	al, [edx]
	jne	.e
	inc	ecx
	inc	edx
	dec	ebx
	test	al, al
	jne	.l
.same:	xor	eax, eax
	pop	ebx
	ret
.e:	movzx	ecx, byte [edx]
	sub	eax, ecx
	pop	ebx
	ret
_strchr:
	mov	eax, [esp+4]
	mov	ecx, [esp+8]
.l:	cmp	[eax], cl
	je	.e
	cmp	byte [eax], 0
	je	.no
	inc	eax
	jmp	.l
.no:	xor	eax, eax
.e:	ret
_memcmp:
	push	esi
	push	edi
	mov	esi, [esp+12]
	mov	edi, [esp+16]
	mov	ecx, [esp+20]
	xor	eax, eax
	cmp	eax, eax
	repe	cmpsb
	je	.e
	movzx	eax, byte [esi-1]
	movzx	ecx, byte [edi-1]
	sub	eax, ecx
.e:	pop	edi
	pop	esi
	ret
_memmove:
	mov	eax, [esp+4]
	mov	ecx, [esp+8]
	cmp	eax, ecx
	jbe	_memcpy
	add	ecx, [esp+12]
	cmp	eax, ecx
	jae	_memcpy
	push	esi			; they overlap: from the end
	push	edi
	mov	ecx, [esp+20]
	mov	esi, [esp+16]
	mov	edi, [esp+12]
	lea	esi, [esi+ecx-1]
	lea	edi, [edi+ecx-1]
	std
	rep	movsb
	cld
	pop	edi
	pop	esi
	ret
_memcpy:
	push	esi
	push	edi
	mov	edi, [esp+12]
	mov	esi, [esp+16]
	mov	ecx, [esp+20]
	mov	edx, ecx
	mov	eax, edi
	shr	ecx, 2
	rep	movsd
	mov	ecx, edx
	and	ecx, 3
	rep	movsb
	pop	edi
	pop	esi
	ret
_memset:
	push	edi
	mov	edi, [esp+8]
	movzx	eax, byte [esp+12]
	mov	ecx, [esp+16]
	imul	eax, eax, $1010101
	mov	edx, ecx
	shr	ecx, 2
	rep	stosd
	mov	ecx, edx
	and	ecx, 3
	rep	stosb
	mov	eax, [esp+8]
	pop	edi
	ret
