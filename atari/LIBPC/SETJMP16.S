; setjmp and longjmp with 16 bits. Copyright (c) 2027 Francis C Bullen. MIT licence
	section	text
	piece
_setjmp:
	mov	bx, sp
	mov	ax, [ss:bx]
	mov	dx, [ss:bx+2]
	les	bx, [ss:bx+4]
	mov	[es:bx], ax
	mov	[es:bx+2], dx
	mov	[es:bx+4], si
	mov	[es:bx+6], di
	mov	[es:bx+8], bp
	mov	[es:bx+10], sp
	xor	ax, ax
	xor	dx, dx
	retf
	piece
_longjmp:
	mov	bx, sp
	mov	ax, [ss:bx+8]
	mov	dx, [ss:bx+10]
	les	bx, [ss:bx+4]
	mov	cx, ax
	or	cx, dx
	jne	.ok
	inc	ax
.ok:	mov	si, [es:bx+4]
	mov	di, [es:bx+6]
	mov	bp, [es:bx+8]
	mov	sp, [es:bx+10]
	mov	cx, [es:bx]
	mov	bx, [es:bx+2]
	push	bp
	mov	bp, sp
	mov	[bp+2], cx
	mov	[bp+4], bx
	pop	bp
	retf
