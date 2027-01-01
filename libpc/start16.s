;start - how a PC program with 16 bits starts. Copyright (c) 2027 Francis C Bullen. MIT licence, see LICENSE.
	section	text
__start16:
	mov	ax, seg __r8		; the small variables
	mov	ds, ax
	mov	[__psp], es
	mov	bx, ss			; what is not ours goes back to DOS
	mov	ax, es
	sub	bx, ax
	mov	ax, __stack_size
	mov	cl, 4
	shr	ax, cl
	add	bx, ax
	inc	bx
	mov	ah, $4a
	int	$21
	cld
	mov	ax, seg __nearbss	; variables without a value are zero
	mov	es, ax
	mov	di, __nearbss
	mov	cx, __nearend
	sub	cx, di
	shr	cx, 1
	xor	ax, ax
	rep	stosw
	mov	dx, seg __farbss
	mov	bx, ss
.seg:	cmp	dx, bx
	jae	.clear
	mov	es, dx
	xor	di, di
	mov	cx, 8
	rep	stosw
	inc	dx
	jmp	.seg
.clear:	mov	bx, 1536		; 24K for what DOS and GEM are given
	mov	ah, $48
	int	$21
	jnc	.dos
	mov	ah, 9
	mov	dx, .few
	push	cs
	pop	ds
	int	$21
	mov	ax, $4c08
	int	$21
.few:	dc.b	"Not enough memory.",13,10,"$"
.dos:	mov	word [__dos_len], 24576
	mov	[__dos_seg], ax
	mov	dx, ax
	mov	cl, 4
	shl	ax, cl
	mov	[__dos_at], ax
	mov	cl, 12
	shr	dx, cl
	mov	[__dos_at+2], dx
	mov	ax, seg __line		; the command line
	mov	es, ax
	mov	di, __line
	push	ds
	mov	ds, [__psp]
	mov	si, $80
	lodsb
	mov	cl, al
	xor	ch, ch
	and	cl, 127
	rep	movsb
	xor	al, al
	stosb
	pop	ds
	mov	si, __line
	mov	di, __argv
	mov	word [es:di], __none
	mov	word [es:di+2], seg __none
	add	di, 4
	mov	cx, 1
	push	ds
	push	es
	pop	ds
.skip:	lodsb
	test	al, al
	je	.done
	cmp	al, 32
	jbe	.skip
	cmp	cx, 64
	jae	.done
	mov	bx, si
	cmp	al, 34			; "a word with spaces"
	je	.q0
	dec	bx
.q0:	mov	[di], bx
	mov	[di+2], ds
	add	di, 4
	inc	cx
	cmp	al, 34
	je	.q
.word:	lodsb
	test	al, al
	je	.done
	cmp	al, 32
	ja	.word
	mov	byte [si-1], 0
	jmp	.skip
.q:	lodsb
	test	al, al
	je	.done
	cmp	al, 34
	jne	.q
	mov	byte [si-1], 0
	jmp	.skip
.done:	pop	ds
	xor	ax, ax
	mov	[es:di], ax
	mov	[es:di+2], ax
	xor	bp, bp
	push	es
	mov	bx, __argv
	push	bx
	push	ax
	push	cx
	call	far _main
	push	dx
	push	ax
	call	far _exit
	piece
__exit:	mov	bx, sp
	mov	al, [ss:bx+4]
	mov	ah, $4c
	int	$21
; void _dos_int(int number, DOSREGS *registers)
	piece
__dos_int:
	push	bp
	mov	bp, sp
	push	si
	push	di
	push	ds
	mov	al, [bp+6]
	mov	[cs:.n+1], al
	jmp	.now			; (the instruction behind may have been read already)
.now:	les	di, [bp+10]
	push	es
	push	di
	mov	ax, [es:di+28]
	mov	bx, [es:di+16]
	mov	cx, [es:di+24]
	mov	dx, [es:di+20]
	mov	si, [es:di+4]
	push	word [es:di+34]		; ES, DS, DI
	push	word [es:di+36]
	push	word [es:di]
	pop	di
	pop	ds
	pop	es
.n:	int	$21
	push	ds
	push	es
	push	di
	pushf
	mov	bp, sp
	les	di, [bp+8]
	mov	[es:di+28], ax
	mov	[es:di+16], bx
	mov	[es:di+24], cx
	mov	[es:di+20], dx
	mov	[es:di+4], si
	pop	word [es:di+32]
	pop	word [es:di]
	pop	word [es:di+34]
	pop	word [es:di+36]
	pop	di
	pop	es
	pop	ds
	pop	di
	pop	si
	pop	bp
	retf
; es:di or ds:si from a linear address in DX:AX
	piece
__dos_put:				; (long linear, const void *from, long n)
	push	bp
	mov	bp, sp
	push	si
	push	di
	push	ds
	lds	si, [bp+10]
	mov	ax, [bp+6]
	mov	dx, [bp+8]
	mov	di, ax
	and	di, 15
	mov	cl, 4
	shr	ax, cl
	mov	cl, 12
	shl	dx, cl
	or	ax, dx
	mov	es, ax
	jmp	__dos_move
__dos_get:				; (long linear, void *to, long n)
	push	bp
	mov	bp, sp
	push	si
	push	di
	push	ds
	les	di, [bp+10]
	mov	ax, [bp+6]
	mov	dx, [bp+8]
	mov	si, ax
	and	si, 15
	mov	cl, 4
	shr	ax, cl
	mov	cl, 12
	shl	dx, cl
	or	ax, dx
	mov	ds, ax
__dos_move:
	mov	cx, [bp+14]
	shr	cx, 1
	rep	movsw
	adc	cx, cx
	rep	movsb
	pop	ds
	pop	di
	pop	si
	pop	bp
	retf
; long _dpmi_get(long n): memory from DOS, at offset 0 of a segment
	piece
__dpmi_get:
	push	bp
	mov	bp, sp
	mov	bx, [bp+6]
	mov	dx, [bp+8]
	add	bx, 15
	adc	dx, 0
	mov	cl, 4
	shr	bx, cl
	mov	cl, 12
	shl	dx, cl
	or	bx, dx
	mov	ah, $48
	int	$21
	mov	dx, ax
	jnc	.ok
	xor	dx, dx
.ok:	xor	ax, ax
	pop	bp
	retf
	piece
__dpmi_free:
	push	bp
	mov	bp, sp
	mov	es, [bp+8]
	mov	ah, $49
	int	$21
	pop	bp
	retf
	piece
__dpmi_most:
	mov	bx, $ffff
	mov	ah, $48
	int	$21
	mov	ax, bx
	mov	dx, bx
	mov	cl, 4
	shl	ax, cl
	mov	cl, 12
	shr	dx, cl
	retf
	section	near
	even
__r8:	dc.w	0,0,0,0			; values of 8 bytes
__callp:	dc.w	0,0
__lib_lock:	dc.l	0		; see stdlib.h
__debugged:	dc.w	0
__isacc:	dc.w	0
__dos_seg:	dc.l	0
__dos_at:	dc.l	0
__dos_len:	dc.l	0
__psp:	dc.l	0
	section	data
	piece
__none:	dc.w	0
	section	bss
	piece
__line:	ds.b	130
__argv:	ds.b	264
