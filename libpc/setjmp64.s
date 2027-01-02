; setjmp and longjmp with 64 bits. Copyright (c) 2027 Francis C Bullen. MIT licence
	section	text
_setjmp:
	mov	ecx, [rsp+8]
	mov	rax, [rsp]
	mov	[rcx], eax
	mov	[rcx+4], ebp
	mov	[rcx+8], esp
	mov	[rcx+12], rbx
	mov	[rcx+20], rsi
	mov	[rcx+28], rdi
	mov	[rcx+36], r12
	mov	[rcx+44], r13
	mov	[rcx+52], r14
	mov	[rcx+60], r15
	xor	eax, eax
	ret
_longjmp:
	mov	ecx, [rsp+8]
	mov	eax, [rsp+16]
	test	eax, eax
	jne	.ok
	inc	eax
.ok:	mov	ebp, [rcx+4]
	mov	esp, [rcx+8]
	mov	rbx, [rcx+12]
	mov	rsi, [rcx+20]
	mov	rdi, [rcx+28]
	mov	r12, [rcx+36]
	mov	r13, [rcx+44]
	mov	r14, [rcx+52]
	mov	r15, [rcx+60]
	mov	ecx, [rcx]
	mov	[rsp], rcx
	ret
