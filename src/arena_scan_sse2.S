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
	mov	r10, rdx	/* n */
	mov	edx, r8d	/* needle */
	mov	r8, rcx		/* values */
	mov	rcx, r10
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
#endif

	.text
/* AVX2 kernel: 32 ints/iteration, same contract as the SSE2 kernel.
 * Only called after CPUID+OSXSAVE+XCR0 dispatch confirms AVX2. */
	.p2align 4
	.globl	lists_arena_scan_avx2
#ifndef _WIN32
	.type	lists_arena_scan_avx2, @function
#endif
lists_arena_scan_avx2:
#ifdef _WIN32
	mov	r10, rdx
	mov	edx, r8d
	mov	r8, rcx
	mov	rcx, r10
#else
	mov	r8, rdi
	mov	rcx, rsi
#endif
	vmovd	xmm0, edx
	vpbroadcastd ymm0, xmm0
	xor	r9d, r9d
	cmp	rcx, 32
	jb	.Lavx_tail8
	.p2align 4
.Lavx_loop32:
	prefetchnta [r8 + r9*4 + 1024]
	vmovdqu	ymm1, [r8 + r9*4]
	vmovdqu	ymm2, [r8 + r9*4 + 32]
	vmovdqu	ymm3, [r8 + r9*4 + 64]
	vmovdqu	ymm4, [r8 + r9*4 + 96]
	vpcmpeqd ymm1, ymm1, ymm0
	vpcmpeqd ymm2, ymm2, ymm0
	vpcmpeqd ymm3, ymm3, ymm0
	vpcmpeqd ymm4, ymm4, ymm0
	vpor	ymm1, ymm1, ymm2
	vpor	ymm3, ymm3, ymm4
	vpor	ymm1, ymm1, ymm3
	vpmovmskb eax, ymm1
	test	eax, eax
	jnz	.Lavx_hit32
	add	r9, 32
	sub	rcx, 32
	cmp	rcx, 32
	jae	.Lavx_loop32
	jmp	.Lavx_tail8
.Lavx_hit32:
	xor	r10d, r10d
.Lavx_hit32_loop:
	cmp	[r8 + r9*4], edx
	je	.Lavx_found
	inc	r9
	inc	r10
	cmp	r10, 32
	jne	.Lavx_hit32_loop
	sub	rcx, 32
	cmp	rcx, 32
	jae	.Lavx_loop32
.Lavx_tail8:
	cmp	rcx, 8
	jb	.Lavx_scalar
	.p2align 4
.Lavx_loop8:
	vmovdqu	ymm1, [r8 + r9*4]
	vpcmpeqd ymm1, ymm1, ymm0
	vpmovmskb eax, ymm1
	test	eax, eax
	jnz	.Lavx_hit8
	add	r9, 8
	sub	rcx, 8
	cmp	rcx, 8
	jae	.Lavx_loop8
	jmp	.Lavx_scalar
.Lavx_hit8:
	xor	r10d, r10d
.Lavx_hit8_loop:
	cmp	[r8 + r9*4], edx
	je	.Lavx_found
	inc	r9
	inc	r10
	cmp	r10, 8
	jne	.Lavx_hit8_loop
	sub	rcx, 8
	cmp	rcx, 8
	jae	.Lavx_loop8
.Lavx_scalar:
	test	rcx, rcx
	jz	.Lavx_notfound
	cmp	[r8 + r9*4], edx
	je	.Lavx_found
	inc	r9
	dec	rcx
	jmp	.Lavx_scalar
.Lavx_found:
	mov	rax, r9
	vzeroupper
	ret
.Lavx_notfound:
	mov	rax, -1
	vzeroupper
	ret
#ifndef _WIN32
	.size	lists_arena_scan_avx2, .-lists_arena_scan_avx2
#endif
#ifndef _WIN32
	.section .note.GNU-stack,"",@progbits
#endif

#ifdef LISTS_HAVE_AVX512_ASM
/* Optional AVX-512 kernel: 64 ints/iteration, same contract.
 * Assembled only with LISTS_ENABLE_AVX512_ASM=ON; dispatched only after
 * CPUID AVX512F + XCR0 opmask/ZMM state check. */
	.text
	.p2align 4
	.globl	lists_arena_scan_avx512
#ifndef _WIN32
	.type	lists_arena_scan_avx512, @function
#endif
lists_arena_scan_avx512:
#ifdef _WIN32
	mov	r10, rdx
	mov	edx, r8d
	mov	r8, rcx
	mov	rcx, r10
#else
	mov	r8, rdi
	mov	rcx, rsi
#endif
	vmovd	xmm0, edx
	vpbroadcastd zmm0, xmm0
	xor	r9d, r9d
	cmp	rcx, 64
	jb	.Lz_tail16
	.p2align 4
.Lz_loop64:
	prefetchnta [r8 + r9*4 + 2048]
	vmovdqu32 zmm1, [r8 + r9*4]
	vmovdqu32 zmm2, [r8 + r9*4 + 64]
	vmovdqu32 zmm3, [r8 + r9*4 + 128]
	vmovdqu32 zmm4, [r8 + r9*4 + 192]
	vpcmpeqd k1, zmm1, zmm0
	vpcmpeqd k2, zmm2, zmm0
	vpcmpeqd k3, zmm3, zmm0
	vpcmpeqd k4, zmm4, zmm0
	korw	k1, k1, k2
	korw	k3, k3, k4
	korw	k1, k1, k3
	kmovw	eax, k1
	test	eax, eax
	jnz	.Lz_hit64
	add	r9, 64
	sub	rcx, 64
	cmp	rcx, 64
	jae	.Lz_loop64
	jmp	.Lz_tail16
.Lz_hit64:
	xor	r10d, r10d
.Lz_hit64_loop:
	cmp	[r8 + r9*4], edx
	je	.Lz_found
	inc	r9
	inc	r10
	cmp	r10, 64
	jne	.Lz_hit64_loop
	sub	rcx, 64
	cmp	rcx, 64
	jae	.Lz_loop64
.Lz_tail16:
	cmp	rcx, 16
	jb	.Lz_scalar
	vmovdqu32 zmm1, [r8 + r9*4]
	vpcmpeqd k1, zmm1, zmm0
	kmovw	eax, k1
	test	eax, eax
	jnz	.Lz_hit16
	add	r9, 16
	sub	rcx, 16
	jmp	.Lz_tail16
.Lz_hit16:
	xor	r10d, r10d
.Lz_hit16_loop:
	cmp	[r8 + r9*4], edx
	je	.Lz_found
	inc	r9
	inc	r10
	cmp	r10, 16
	jne	.Lz_hit16_loop
	sub	rcx, 16
	jmp	.Lz_tail16
.Lz_scalar:
	test	rcx, rcx
	jz	.Lz_notfound
	cmp	[r8 + r9*4], edx
	je	.Lz_found
	inc	r9
	dec	rcx
	jmp	.Lz_scalar
.Lz_found:
	mov	rax, r9
	vzeroupper
	ret
.Lz_notfound:
	mov	rax, -1
	vzeroupper
	ret
#ifndef _WIN32
	.size	lists_arena_scan_avx512, .-lists_arena_scan_avx512
#endif
#endif /* LISTS_HAVE_AVX512_ASM */
