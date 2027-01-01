; the string routines that programs lean on most, with 16 bits. Copyright (c) 2027 Francis C Bullen. MIT licence
	section	text
	piece
_strlen:
	push	bp
	mov	bp, sp
	push	di
	les	di, [bp+6]
	xor	al, al
	mov	cx, -1
	repne	scasb
	mov	ax, -2
	sub	ax, cx
	xor	dx, dx
	pop	di
	pop	bp
	retf
	piece
_strcpy:
	push	bp
	mov	bp, sp
	push	si
	push	di
	push	ds
	les	di, [bp+6]
	lds	si, [bp+10]
.l:	lodsb
	stosb
	test	al, al
	jne	.l
	pop	ds
	pop	di
	pop	si
	mov	ax, [bp+6]
	mov	dx, [bp+8]
	pop	bp
	retf
	piece
_strcmp:
	push	bp
	mov	bp, sp
	mov	cx, -1
	jmp	strcmpn
_strncmp:
	push	bp
	mov	bp, sp
	mov	cx, [bp+14]
strcmpn:
	push	si
	push	di
	push	ds
	lds	si, [bp+6]
	les	di, [bp+10]
	xor	ax, ax
	xor	dx, dx
	jcxz	.e
.l:	lodsb
	mov	dl, [es:di]
	inc	di
	cmp	al, dl
	jne	.e
	test	al, al
	je	.e
	loop	.l
	xor	dx, dx
	xor	ax, ax
.e:	sub	ax, dx
	cwd
	pop	ds
	pop	di
	pop	si
	pop	bp
	retf
	piece
_strchr:
	push	bp
	mov	bp, sp
	les	bx, [bp+6]
	mov	cl, [bp+10]
.l:	mov	al, [es:bx]
	cmp	al, cl
	je	.yes
	inc	bx
	test	al, al
	jne	.l
	xor	ax, ax
	xor	dx, dx
	pop	bp
	retf
.yes:	mov	ax, bx
	mov	dx, es
	pop	bp
	retf
	piece
_memcmp:
	push	bp
	mov	bp, sp
	push	si
	push	di
	push	ds
	lds	si, [bp+6]
	les	di, [bp+10]
	mov	cx, [bp+14]
	xor	ax, ax
	cmp	ax, ax
	repe	cmpsb
	je	.e
	xor	dx, dx
	mov	al, [si-1]
	mov	dl, [es:di-1]
	sub	ax, dx
.e:	cwd
	pop	ds
	pop	di
	pop	si
	pop	bp
	retf
	piece
_memmove:
	push	bp
	mov	bp, sp
	mov	ax, [bp+8]
	cmp	ax, [bp+12]
	jne	memcopy
	mov	ax, [bp+6]
	sub	ax, [bp+10]
	jbe	memcopy
	cmp	ax, [bp+14]
	jae	memcopy
	push	si			; they overlap: from the end
	push	di
	push	ds
	lds	si, [bp+10]
	les	di, [bp+6]
	mov	cx, [bp+14]
	add	si, cx
	add	di, cx
	dec	si
	dec	di
	std
	rep	movsb
	cld
	jmp	memdone
_memcpy:
	push	bp
	mov	bp, sp
memcopy:
	push	si
	push	di
	push	ds
	lds	si, [bp+10]
	les	di, [bp+6]
	mov	cx, [bp+14]
	shr	cx, 1
	rep	movsw
	adc	cx, cx
	rep	movsb
memdone:
	pop	ds
	pop	di
	pop	si
	mov	ax, [bp+6]
	mov	dx, [bp+8]
	pop	bp
	retf
	piece
_memset:
	push	bp
	mov	bp, sp
	push	di
	les	di, [bp+6]
	mov	al, [bp+10]
	mov	ah, al
	mov	cx, [bp+14]
	shr	cx, 1
	rep	stosw
	adc	cx, cx
	rep	stosb
	pop	di
	mov	ax, [bp+6]
	mov	dx, [bp+8]
	pop	bp
	retf
