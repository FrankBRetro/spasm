#!/usr/bin/env python3
"""libpc/trapspr64.s from libpc/trapspr.s: the same system calls for programs with 64 bits. python3 scripts/mktraps64.py, in spasm's folder.
The kernel finds the same words and longs on the stack; only how the C functions get their arguments is different: 8 bytes for each."""
import re
T = open('libpc/trapspr.s').read().split('\n'); out = [T[0].replace('for programs on', 'for programs with 64 bits on').replace('; The calls', '; Made by scripts/mktraps64.py. The calls'), '\tsection\ttext']
name = None; pushed = []; i = 0; body = T[2:]
def num(s): return int(s[1:], 16) if s[0] == '$' else int(s)
while i < len(body):
    l = body[i]; i += 1
    m = re.match(r'(_\w+):', l)
    if m:
        name = m.group(1); pushed = []
        if name in ('_thr_swap', '__thread_fpu', '_Pvfork'):
            while i < len(body) and not body[i].startswith('_'): i += 1
        continue
    m = re.match(r'\tpush\t(\w+) (.*)', l)
    if m: pushed.append((2 if m.group(1) == 'word' else 4, m.group(2))); continue
    m = re.match(r'\tint\t(\$\w+)', l)
    if m:
        total = sum(z for z, _ in pushed); room = (total + 15) & ~15; done = 0; code = []
        for z, what in pushed:
            e = re.match(r'\[esp\+(\d+)\]', what); pos = total - done - z
            if e:
                off = int(e.group(1)) - done - 4; assert off >= 0
                r = 'ax' if z == 2 else 'eax'; code.append('\tmov\teax, [rsp+%d]\n\tmov\t[rsp+%d], %s' % (room + 8 + off // 4 * 8 + off % 4, pos, r))
            else: code.append('\tmov\tword [rsp+%d], %s' % (pos, what))
            done += z
        out += ['%s:\n\tsub\trsp, %d' % (name, room)] + code + ['\tint\t%s\n\tadd\trsp, %d\n\tret' % (m.group(1), room)]
out.append('''; long thr_swap(volatile long *addr, long v)
_thr_swap:
	mov	ecx, [rsp+8]
	mov	eax, [rsp+16]
	xchg	eax, [rcx]
	ret
__thread_fpu:
	ret
_Pvfork:				; the child comes back first and uses the same stack: the way back must not be on it
	pop	rcx
	push	word $113
	int	$81
	add	rsp, 2
	push	rcx
	ret''')
open('libpc/trapspr64.s', 'w').write('\n'.join(out) + '\n')
