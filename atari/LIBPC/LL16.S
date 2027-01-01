; arithmetic that the 8086 has no instructions for. Copyright (c) 2027 Francis C Bullen. MIT licence, see LICENSE.
; 32 bits: DX:AX op CX:BX -> DX:AX; SI, DI, BP, DS are kept, ES too
	section	text
	piece
__lmul:	push	si
	mov	si, ax
	mov	ax, dx
	mul	bx			; high 1 * low 2
	xchg	ax, cx
	mul	si			; high 2 * low 1
	add	cx, ax
	mov	ax, si
	mul	bx
	add	dx, cx
	pop	si
	retf
	piece
__lshl:	mov	cx, bx
	and	cx, 31
	jcxz	.e
.l:	add	ax, ax
	adc	dx, dx
	loop	.l
.e:	retf
	piece
__lshr:	mov	cx, bx
	and	cx, 31
	jcxz	.e
.l:	sar	dx, 1
	rcr	ax, 1
	loop	.l
.e:	retf
	piece
__ushr:	mov	cx, bx
	and	cx, 31
	jcxz	.e
.l:	shr	dx, 1
	rcr	ax, 1
	loop	.l
.e:	retf
	piece
; DX:AX / CX:BX: the quotient in DX:AX, the rest in CX:BX. Near, for the routines here
udiv32:	test	cx, cx
	jne	.long
	mov	cx, ax			; by 16 bits: two steps
	mov	ax, dx
	xor	dx, dx
	div	bx
	xchg	ax, cx
	div	bx
	mov	bx, dx
	mov	dx, cx
	xor	cx, cx
	ret
.long:	push	si			; the quotient has less than 16 bits
	push	di
	push	bp
	mov	si, ax			; the number stays there
	mov	di, dx
	push	cx
	push	bx
	mov	bp, sp
.half:	shr	dx, 1			; both halved until the divisor fits 16 bits: the answer is right, or 1 too much
	rcr	ax, 1
	shr	cx, 1
	rcr	bx, 1
	test	cx, cx
	jne	.half
	div	bx
	mov	cx, ax			; times the divisor
	mul	word [bp+2]
	xchg	ax, bx
	mov	ax, cx
	mul	word [bp]
	add	dx, bx
	jc	.less
	cmp	dx, di
	ja	.less
	jb	.ok
	cmp	ax, si
	jbe	.ok
.less:	dec	cx
	sub	ax, [bp]
	sbb	dx, [bp+2]
.ok:	sub	si, ax
	sbb	di, dx
	mov	ax, cx
	xor	dx, dx
	mov	bx, si
	mov	cx, di
	add	sp, 4
	pop	bp
	pop	di
	pop	si
	ret
__udiv:	call	udiv32
	retf
__umod:	call	udiv32
	mov	ax, bx
	mov	dx, cx
	retf
signs:	test	cx, cx			; both without their signs
	jns	.b
	neg	cx
	neg	bx
	sbb	cx, 0
.b:	test	dx, dx
	jns	.a
	neg	dx
	neg	ax
	sbb	dx, 0
.a:	ret
__ldiv:	push	dx
	push	cx
	call	signs
	call	udiv32
	pop	cx
	pop	bx
	xor	cx, bx
	jns	.ok
	neg	dx
	neg	ax
	sbb	dx, 0
.ok:	retf
__lmod:	push	dx
	call	signs
	call	udiv32
	mov	ax, bx
	mov	dx, cx
	pop	cx
	test	cx, cx
	jns	.ok
	neg	dx
	neg	ax
	sbb	dx, 0
.ok:	retf
; 64 bits: two on the stack, the first at [bp+6], the answer in __r8
	piece
__lladd:
	push	bp
	mov	bp, sp
	mov	ax, [bp+6]
	add	ax, [bp+14]
	mov	[__r8], ax
	mov	ax, [bp+8]
	adc	ax, [bp+16]
	mov	[__r8+2], ax
	mov	ax, [bp+10]
	adc	ax, [bp+18]
	mov	[__r8+4], ax
	mov	ax, [bp+12]
	adc	ax, [bp+20]
	mov	[__r8+6], ax
	pop	bp
	retf
__llsub:
	push	bp
	mov	bp, sp
	mov	ax, [bp+6]
	sub	ax, [bp+14]
	mov	[__r8], ax
	mov	ax, [bp+8]
	sbb	ax, [bp+16]
	mov	[__r8+2], ax
	mov	ax, [bp+10]
	sbb	ax, [bp+18]
	mov	[__r8+4], ax
	mov	ax, [bp+12]
	sbb	ax, [bp+20]
	mov	[__r8+6], ax
	pop	bp
	retf
__lland:
	push	bp
	mov	bp, sp
	push	si
	mov	si, 6
.l:	mov	ax, [bp+si+6]
	and	ax, [bp+si+14]
	mov	[__r8+si], ax
	dec	si
	dec	si
	jns	.l
	pop	si
	pop	bp
	retf
__llor:
	push	bp
	mov	bp, sp
	push	si
	mov	si, 6
.l:	mov	ax, [bp+si+6]
	or	ax, [bp+si+14]
	mov	[__r8+si], ax
	dec	si
	dec	si
	jns	.l
	pop	si
	pop	bp
	retf
__llxor:
	push	bp
	mov	bp, sp
	push	si
	mov	si, 6
.l:	mov	ax, [bp+si+6]
	xor	ax, [bp+si+14]
	mov	[__r8+si], ax
	dec	si
	dec	si
	jns	.l
	pop	si
	pop	bp
	retf
__llmul:
	push	bp
	mov	bp, sp
	push	si
	push	di
	xor	ax, ax
	mov	[__r8], ax
	mov	[__r8+2], ax
	mov	[__r8+4], ax
	mov	[__r8+6], ax
	xor	si, si			; 2 * the digit of the first
.a:	xor	di, di
	xor	cx, cx			; carried
.b:	mov	ax, [bp+si+6]
	push	bp
	add	bp, di
	mul	word [bp+14]
	pop	bp
	mov	bx, si
	add	bx, di
	add	ax, cx
	adc	dx, 0
	add	[__r8+bx], ax
	adc	dx, 0
	mov	cx, dx
	add	di, 2
	add	bx, 2
	cmp	bx, 8
	jb	.b
	add	si, 2
	cmp	si, 8
	jb	.a
	pop	di
	pop	si
	pop	bp
	retf
count:	mov	cx, [bp+14]		; of a shift; the number to DX:BX:SI:AX
	and	cx, 63
	mov	ax, [bp+6]
	mov	si, [bp+8]
	mov	bx, [bp+10]
	mov	dx, [bp+12]
	ret
shifted:
	mov	[__r8], ax
	mov	[__r8+2], si
	mov	[__r8+4], bx
	mov	[__r8+6], dx
	pop	si
	pop	bp
	retf
__llshl:
	push	bp
	mov	bp, sp
	push	si
	call	count
.w:	cmp	cx, 16
	jb	.b
	mov	dx, bx
	mov	bx, si
	mov	si, ax
	xor	ax, ax
	sub	cx, 16
	jmp	.w
.b:	jcxz	.e
.l:	add	ax, ax
	adc	si, si
	adc	bx, bx
	adc	dx, dx
	loop	.l
.e:	jmp	shifted
__llushr:
	push	bp
	mov	bp, sp
	push	si
	call	count
.w:	cmp	cx, 16
	jb	.b
	mov	ax, si
	mov	si, bx
	mov	bx, dx
	xor	dx, dx
	sub	cx, 16
	jmp	.w
.b:	jcxz	.e
.l:	shr	dx, 1
	rcr	bx, 1
	rcr	si, 1
	rcr	ax, 1
	loop	.l
.e:	jmp	shifted
__llshr:
	push	bp
	mov	bp, sp
	push	si
	call	count
.w:	cmp	cx, 16
	jb	.b
	mov	ax, si
	mov	si, bx
	mov	bx, dx
	push	cx
	mov	cl, 15
	sar	dx, cl
	pop	cx
	sub	cx, 16
	jmp	.w
.b:	jcxz	.e
.l:	sar	dx, 1
	rcr	bx, 1
	rcr	si, 1
	rcr	ax, 1
	loop	.l
.e:	jmp	shifted
	piece
; int __llcmp(a, b), __llucmp: less, the same or more than 0
__llcmp:
	push	bp
	mov	bp, sp
	mov	ax, [bp+12]
	cmp	ax, [bp+20]
	jl	cmpless
	jg	cmpmore
	jmp	cmprest
__llucmp:
	push	bp
	mov	bp, sp
	mov	ax, [bp+12]
	cmp	ax, [bp+20]
	jb	cmpless
	ja	cmpmore
cmprest:
	mov	ax, [bp+10]
	cmp	ax, [bp+18]
	jb	cmpless
	ja	cmpmore
	mov	ax, [bp+8]
	cmp	ax, [bp+16]
	jb	cmpless
	ja	cmpmore
	mov	ax, [bp+6]
	cmp	ax, [bp+14]
	jb	cmpless
	ja	cmpmore
	xor	ax, ax
	pop	bp
	retf
cmpless:
	mov	ax, -1
	pop	bp
	retf
cmpmore:
	mov	ax, 1
	pop	bp
	retf
	piece
; a / b and the rest, bit by bit: a at [bp+6], b at [bp+14]; the quotient goes where a is, the rest to [bp-8]
div64:	xor	ax, ax
	mov	[bp-8], ax
	mov	[bp-6], ax
	mov	[bp-4], ax
	mov	[bp-2], ax
	mov	cx, 64
.l:	shl	word [bp+6], 1
	rcl	word [bp+8], 1
	rcl	word [bp+10], 1
	rcl	word [bp+12], 1
	rcl	word [bp-8], 1
	rcl	word [bp-6], 1
	rcl	word [bp-4], 1
	rcl	word [bp-2], 1
	mov	ax, [bp-8]		; the divisor taken off, if it goes
	sub	ax, [bp+14]
	mov	bx, [bp-6]
	sbb	bx, [bp+16]
	mov	dx, [bp-4]
	sbb	dx, [bp+18]
	push	ax
	mov	ax, [bp-2]
	sbb	ax, [bp+20]
	jb	.no
	mov	[bp-2], ax
	mov	[bp-4], dx
	mov	[bp-6], bx
	pop	ax
	mov	[bp-8], ax
	inc	word [bp+6]
	loop	.l
	ret
.no:	pop	ax
	loop	.l
	ret
neg64:	not	word [bp+si+6]		; the number at [bp+si]
	not	word [bp+si+4]
	not	word [bp+si+2]
	not	word [bp+si]
	add	word [bp+si], 1
	adc	word [bp+si+2], 0
	adc	word [bp+si+4], 0
	adc	word [bp+si+6], 0
	ret
give64:	mov	ax, [bp+si]
	mov	[__r8], ax
	mov	ax, [bp+si+2]
	mov	[__r8+2], ax
	mov	ax, [bp+si+4]
	mov	[__r8+4], ax
	mov	ax, [bp+si+6]
	mov	[__r8+6], ax
	pop	dx
	pop	si
	mov	sp, bp
	pop	bp
	push	dx
	ret
__lludiv:
	push	bp
	mov	bp, sp
	sub	sp, 8
	push	si
	call	div64
	mov	si, 6
	call	give64
	retf
__llumod:
	push	bp
	mov	bp, sp
	sub	sp, 8
	push	si
	call	div64
	mov	si, -8
	call	give64
	retf
__lldiv:
	push	bp
	mov	bp, sp
	sub	sp, 8
	push	si
	mov	ax, [bp+12]
	xor	ax, [bp+20]
	push	ax
	call	abs2
	call	div64
	mov	si, 6
	pop	ax
	test	ax, ax
	jns	.ok
	call	neg64
.ok:	call	give64
	retf
__llmod:
	push	bp
	mov	bp, sp
	sub	sp, 8
	push	si
	push	word [bp+12]
	call	abs2
	call	div64
	mov	si, -8
	pop	ax
	test	ax, ax
	jns	.ok
	call	neg64
.ok:	call	give64
	retf
abs2:	mov	si, 6
	cmp	word [bp+12], 0
	jge	.b
	call	neg64
.b:	mov	si, 14
	cmp	word [bp+20], 0
	jge	.e
	call	neg64
.e:	ret
