; the interrupt of PC GEM, with 16 bits. Copyright (c) 2027 Francis C Bullen. MIT licence
; int _gem_int(int cx, void *block)
	section	text
	piece
__gem_int:
	push	bp
	mov	bp, sp
	push	si
	push	di
	push	ds
	mov	cx, [bp+6]
	mov	ax, cx
	les	bx, [bp+10]
	lds	dx, [bp+10]
	push	bp
	int	$ef
	pop	bp
	pop	ds
	pop	di
	pop	si
	xor	dx, dx
	pop	bp
	retf
