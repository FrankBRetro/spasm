;start - how a PC program with 32 bits starts: from DOS into protected mode, with DPMI (0.9), and then main
; Copyright (c) 2027 Francis C Bullen. MIT licence, see LICENSE. Written after the DPMI 0.9 specification.
;
; The file begins as an ordinary DOS program: this stub. It finds the DPMI host, takes memory for the image behind it, reads that from
; the file and jumps into it. CS and DS of the image begin where it does, so nothing has to be relocated; FS has the first megabyte.
	section	stub
__stub:	push	cs
	pop	ds
	mov	[.psp], es
	mov	bx, ss			; give back the memory that is not ours
	mov	ax, es
	sub	bx, ax
	mov	ax, sp
	add	ax, 15
	mov	cl, 4
	shr	ax, cl
	add	bx, ax
	mov	ah, $4a
	int	$21
	cld
	mov	es, [es:$2c]		; the program's own name is behind the environment
	xor	di, di
	xor	ax, ax
	mov	cx, $7fff
.env:	repne	scasb
	cmp	[es:di], al
	jne	.env
	lea	dx, [di+3]
	mov	[.name], dx
	mov	[.name+2], es
	push	ds
	push	es
	pop	ds
	mov	ax, $3d00
	int	$21
	pop	ds
	jc	.nofile
	mov	[.file], ax
	mov	bx, ax
	mov	dx, __image
	xor	cx, cx
	mov	ax, $4200
	int	$21
	mov	ax, $1687		; is there a DPMI host?
	int	$2f
	test	ax, ax
	jne	.nohost
	test	bl, 1
	je	.nohost
	mov	[.host], di
	mov	[.host+2], es
	mov	bx, si			; memory for it
	test	bx, bx
	je	.small
	mov	ah, $48
	int	$21
	jc	.nomem
	mov	es, ax
.small:	mov	ax, 1
	call	far [.host]
	jc	.nohost
; ---- protected mode, with 16 bits still ----
	mov	bx, 3072		; 48K of DOS's memory: what DOS and GEM are given goes through there
	mov	ax, $100
	int	$31
	jnc	.gotdos
	mov	bx, 1024
	mov	word [.dosn], 1024
	mov	ax, $100
	int	$31
	jc	.nomem2
.gotdos:
	mov	[.dos], ax
	mov	[.dossel], dx
	mov	ecx, __image_top
	mov	ebx, ecx
	shr	ebx, 16
	mov	ax, $501
	int	$31
	jc	.nomem2
	mov	[.base], cx
	mov	[.base+2], bx
	xor	ax, ax
	mov	cx, 3
	int	$31
	jc	.nomem2
	mov	[.code], ax
	mov	bx, ax
	add	ax, 8
	mov	[.data], ax
	add	ax, 8
	mov	[.low], ax
	mov	dx, [.base]
	mov	cx, [.base+2]
	mov	ax, 7			; where they begin
	int	$31
	mov	bx, [.data]
	mov	ax, 7
	int	$31
	xor	cx, cx
	xor	dx, dx
	mov	bx, [.low]
	mov	ax, 7
	int	$31
	mov	ax, cs
	and	ax, 3
	mov	cl, 5
	shl	al, cl
	or	al, $9a
	mov	cl, al
	mov	ch, $c0
	mov	bx, [.code]
	mov	ax, 9			; what they are: first code, then two for data
	int	$31
	xor	cl, 8			; ($9a and $92)
	mov	bx, [.data]
	mov	ax, 9
	int	$31
	mov	bx, [.low]
	mov	ax, 9
	int	$31
	mov	cx, -1			; where they end: nowhere, since later memory can be anywhere
	mov	dx, -1
	mov	bx, [.code]
	mov	ax, 8
	int	$31
	mov	bx, [.data]
	mov	ax, 8
	int	$31
	mov	bx, [.low]
	mov	ax, 8
	int	$31
; the image, 32K at a time (16K if DOS had no more)
	mov	es, [.data]
	xor	edi, edi
	mov	ebp, __image_size
.read:	mov	ecx, 16384
	cmp	ecx, ebp
	jbe	.some
	mov	ecx, ebp
.some:	push	ecx
	push	edi
	push	es
	push	cs
	pop	es
	push	ds
	pop	es
	mov	[.regs+24], ecx
	mov	word [.regs+28], $3f00
	mov	bx, [.file]
	mov	[.regs+16], bx
	mov	bx, [.dos]
	mov	[.regs+36], bx
	mov	dword [.regs+20], 0
	mov	edi, .regs
	xor	cx, cx
	mov	bx, $21
	mov	ax, $300
	int	$31
	pop	es
	pop	edi
	pop	ecx
	sub	ebp, ecx
	push	ds
	mov	ds, [.dossel]
	xor	esi, esi
	rep
	dc.b	$67,$a4			; movsb with ESI and EDI
	pop	ds
	test	ebp, ebp
	jne	.read
	mov	ecx, __image_rest
	xor	al, al
	rep
	dc.b	$67,$aa			; stosb: the rest is zeros
	mov	word [.regs+28], $3e00
	push	ds
	pop	es
	mov	edi, .regs
	xor	cx, cx
	mov	bx, $21
	mov	ax, $300
	int	$31
	mov	ebx, [.base]
	mov	ecx, [.dos]		; segment and selector
	movzx	edx, word [.psp]
	movzx	esi, word [.dosn]
	shl	esi, 4
	movzx	edi, word [.name+2]
	shl	edi, 4
	movzx	eax, word [.name]
	add	edi, eax
	mov	fs, [.low]
	mov	ax, [.code]
	mov	ss, [.data]
	mov	esp, __image_top
	push	eax
	push	dword __image_start
	dc.b	$66
	retf
.nofile:
	mov	dx, .m0
	jmp	.say
.nohost:
	mov	dx, .m1
	jmp	.say
.nomem:	mov	dx, .m2
.say:	mov	ah, 9
	int	$21
	mov	ax, $4c01
	int	$21
.nomem2:
	mov	ax, $4c08
	int	$21
.m0:	dc.b	"The program's own file cannot be read.",13,10,"$"
.m1:	dc.b	"This program needs a 386 and a DPMI host, for example CWSDPMI.",13,10,"$"
.m2:	dc.b	"Not enough memory.",13,10,"$"
	even
.psp:	dc.w	0
.file:	dc.w	0
.name:	dc.w	0,0
.host:	dc.w	0,0
.dos:	dc.w	0
.dossel:	dc.w	0
.dosn:	dc.w	3072
.base:	dc.w	0,0
.code:	dc.w	0
.data:	dc.w	0
.low:	dc.w	0
.regs:	dcb.b	52,0
	section	text
	dc.b	"this is never run: a null pointer"	; so that no label is at 0
	even
__start32:
	mov	ax, ss
	mov	ds, ax
	mov	es, ax
	cld
	mov	[__dos_base], ebx	; where we are in linear memory
	movzx	eax, cx
	mov	[__dos_seg], eax	; the transfer buffer
	shl	eax, 4
	mov	[__dos_at], eax
	mov	[__dos_len], esi
	mov	[__psp], edx
	mov	[__own_at], edi
	shl	edx, 4
	mov	dword [__stack_low], __image_all
	ifd	__FPU
	fninit
	push	$27f			; results are doubles, as C has them
	fldcw	word [esp]
	pop	eax
	endc
	lea	esi, [edx+$81]		; the command line
	movzx	ecx, byte [fs:edx+$80]
	mov	edi, __line
	mov	edx, edi
	and	ecx, 127
.copy:	jecxz	.copied
	mov	al, [fs:esi]
	mov	[edi], al
	inc	esi
	inc	edi
	dec	ecx
	jmp	.copy
.copied:
	mov	byte [edi], 0
	mov	edi, __argv
	mov	dword [edi], __none	; argv[0]
	mov	ecx, 1
.skip:	mov	al, [edx]
	inc	edx
	test	al, al
	je	.done
	cmp	al, 32
	jbe	.skip
	cmp	ecx, 64
	jae	.done
	cmp	al, 34			; "a word with spaces"
	je	.quote
	lea	eax, [edx-1]
	mov	[edi+ecx*4], eax
	inc	ecx
.word:	mov	al, [edx]
	inc	edx
	test	al, al
	je	.done
	cmp	al, 32
	ja	.word
	mov	byte [edx-1], 0
	jmp	.skip
.quote:	mov	[edi+ecx*4], edx
	inc	ecx
.q:	mov	al, [edx]
	inc	edx
	test	al, al
	je	.done
	cmp	al, 34
	jne	.q
	mov	byte [edx-1], 0
	jmp	.skip
.done:	mov	dword [edi+ecx*4], 0
	xor	ebp, ebp
	push	edi
	push	ecx
	call	_main
	push	eax
	call	_exit
__exit:	mov	eax, [esp+4]
	mov	ah, $4c
	int	$21
; void _dos_int(int number, DOSREGS *registers): an interrupt of real mode
__dos_int:
	push	ebx
	push	edi
	mov	ebx, [esp+12]
	mov	edi, [esp+16]
	mov	word [edi+46], 0	; SS:SP: the host's own stack
	mov	word [edi+48], 0
	mov	word [edi+32], $200
	xor	ecx, ecx
	mov	eax, $300
	int	$31
	pop	edi
	pop	ebx
	ret
; void _dos_put(long linear, const void *from, long n), void _dos_get(long linear, void *to, long n): the first megabyte
__dos_put:
	push	esi
	push	edi
	push	es
	push	fs
	pop	es
	mov	edi, [esp+16]
	mov	esi, [esp+20]
	mov	ecx, [esp+24]
	mov	eax, ecx
	shr	ecx, 2
	rep	movsd
	mov	ecx, eax
	and	ecx, 3
	rep	movsb
	pop	es
	pop	edi
	pop	esi
	ret
__dos_get:
	push	esi
	push	edi
	mov	esi, [esp+12]
	mov	edi, [esp+16]
	mov	ecx, [esp+20]
	push	ds
	push	fs
	pop	ds
	mov	eax, ecx
	shr	ecx, 2
	rep	movsd
	mov	ecx, eax
	and	ecx, 3
	rep	movsb
	pop	ds
	pop	edi
	pop	esi
	ret
; long _dpmi_get(long n): a block of memory; the address, as this program counts. _dpmi_free: gives it back. Its handle is in front of it
__dpmi_get:
	push	ebx
	push	esi
	push	edi
	mov	ecx, [esp+16]
	add	ecx, 16
	mov	ebx, ecx
	shr	ebx, 16
	mov	eax, $501
	int	$31
	jc	.no
	shl	ebx, 16
	mov	bx, cx
	sub	ebx, [__dos_base]
	shl	esi, 16
	mov	si, di
	mov	[ebx], esi
	lea	eax, [ebx+16]
	jmp	.out
.no:	xor	eax, eax
.out:	pop	edi
	pop	esi
	pop	ebx
	ret
__dpmi_free:
	push	esi
	push	edi
	mov	eax, [esp+12]
	mov	edi, [eax-16]
	mov	esi, edi
	shr	esi, 16
	mov	eax, $502
	int	$31
	pop	edi
	pop	esi
	ret
; long _dpmi_most(void): the largest block there is
__dpmi_most:
	push	edi
	sub	esp, 48
	mov	edi, esp
	mov	eax, $500
	int	$31
	mov	eax, [esp]
	add	esp, 48
	pop	edi
	ret
	section	data
	even
__lib_lock:	dc.l	0		; see stdlib.h
__debugged:	dc.w	0
__isacc:	dc.w	0
__none:	dc.w	0
	section	bss
	even
__dos_base:	ds.l	1
__dos_seg:	ds.l	1
__dos_at:	ds.l	1
__dos_len:	ds.l	1
__psp:	ds.l	1
__own_at:	ds.l	1	; the linear address of the program's own name
__stack_low:	ds.l	1
__line:	ds.b	130
__argv:	ds.l	66
