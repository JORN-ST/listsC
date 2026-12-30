/* Fastest SSE2 arena scan for x86-64 (hand-written assembly).
 *
 * long lists_arena_scan_sse2(const int *values, size_t n, int needle)
 * Returns the index of the first element equal to needle, or -1.
 * The caller checks the arena valid[] bitmap and resumes after a stale
 * (invalid) match, which keeps this kernel a pure value scan.
 *
 * Design: 16 ints per iteration (4x movdqu + pcmpeqd, results OR-reduced
 * into one pmovmskb test), prefetchnta 512 bytes ahead, then 4-wide and
 * scalar tails. No reads past values[n-1]. Leaf function, no stack use.
 * Both System V (Linux) and Windows x64 calling conventions.
 */
	.intel_syntax noprefix
	.text
	.p2align 4
	.globl	lists_arena_scan_sse2
#ifndef _WIN32
	.type	lists_arena_scan_sse2, @function
#endif
lists_arena_scan_sse2:
#ifdef _WIN32
	mov	edx, r8d	/* needle */
	mov	r8, rcx		/* values */
	mov	rcx, rdx	/* n */
#else
	mov	r8, rdi		/* values */
	mov	rcx, rsi	/* n */
#endif
	movd	xmm0, edx
	pshufd	xmm0, xmm0, 0	/* broadcast needle to 4 lanes */
	xor	r9d, r9d	/* index */
	cmp	rcx, 16
	jb	.Ltail4
	.p2align 4
.Lloop16:
	prefetchnta [r8 + r9*4 + 512]
	movdqu	xmm1, [r8 + r9*4]
	movdqu	xmm2, [r8 + r9*4 + 16]
	movdqu	xmm3, [r8 + r9*4 + 32]
	movdqu	xmm4, [r8 + r9*4 + 48]
	pcmpeqd	xmm1, xmm0
	pcmpeqd	xmm2, xmm0
	pcmpeqd	xmm3, xmm0
	pcmpeqd	xmm4, xmm0
	por	xmm1, xmm2
	por	xmm3, xmm4
	por	xmm1, xmm3
	pmovmskb eax, xmm1
	test	eax, eax
	jnz	.Lhit16
	add	r9, 16
	sub	rcx, 16
	cmp	rcx, 16
	jae	.Lloop16
	jmp	.Ltail4
.Lhit16:			/* rescan the 16-wide block scalarly */
	xor	r10d, r10d
.Lhit16_loop:
	cmp	[r8 + r9*4], edx
	je	.Lfound
	inc	r9
	inc	r10
	cmp	r10, 16
	jne	.Lhit16_loop
	sub	rcx, 16
	cmp	rcx, 16
	jae	.Lloop16
.Ltail4:
	cmp	rcx, 4
	jb	.Lscalar
	.p2align 4
.Lloop4:
	movdqu	xmm1, [r8 + r9*4]
	pcmpeqd	xmm1, xmm0
	pmovmskb eax, xmm1
	test	eax, eax
	jnz	.Lhit4
	add	r9, 4
	sub	rcx, 4
	cmp	rcx, 4
	jae	.Lloop4
	jmp	.Lscalar
.Lhit4:
	xor	r10d, r10d
.Lhit4_loop:
	cmp	[r8 + r9*4], edx
	je	.Lfound
	inc	r9
	inc	r10
	cmp	r10, 4
	jne	.Lhit4_loop
	sub	rcx, 4
	cmp	rcx, 4
	jae	.Lloop4
.Lscalar:
	test	rcx, rcx
	jz	.Lnotfound
	cmp	[r8 + r9*4], edx
	je	.Lfound
	inc	r9
	dec	rcx
	jmp	.Lscalar
.Lfound:
	mov	rax, r9
	ret
.Lnotfound:
	mov	rax, -1
	ret
#ifndef _WIN32
	.size	lists_arena_scan_sse2, .-lists_arena_scan_sse2
	.section .note.GNU-stack,"",@progbits
#endif
