# Algorithms

Version 0.3.13. All algorithms are tested per-algorithm in `tests/`
(21 CTest tests) and benchmarked in `bench/bench_lists.c` against
utlist (vendored `bench/utlist.h`, BSD licence in the file).

## Arena allocation and cache layout
Nodes are 16 bytes, 16-byte aligned (_Alignas): value, access frequency
and two 32-bit offsets. `next`, `head` and `tail` are arena offsets
(node indices, `LISTS_NIL` terminates), never pointers, so the chain
survives arena reallocation and twice as many nodes fit in a cache
line as with the old 32-byte pointer nodes. The arena is one contiguous
growable block (growth blocks of at least 65536 nodes / 1 MiB of nodes, doubling beyond that, free-list reuse) holding nodes, a parallel
`int values[]` array and a validity bitmap. Sequential push is cache
friendly, bulk free is O(1), removed slots go to a free list and are
marked invalid so the SIMD scan stays correct. The public function API
is unchanged; `lists_head()` / `lists_tail()` / `lists_next()` /
`lists_node_at()` resolve offsets to node pointers (invalidated by the
next arena growth). Merging lists that share an arena is an O(1)
offset splice; merging across arenas copies values because offsets
are arena-local.

Radix sort 1000000 ints, median of 5 interleaved before/after runs:
296.0 ms with 32-byte pointer nodes vs 263.1 ms with 16-byte offset
nodes, about 11% faster (noisy WSL2 host, indicative).

## Bottom-up merge sort
Iterative width doubling, stable, O(n log n) time, O(1) extra memory.
Branchless-style run selection and `__builtin_prefetch` on both runs
(`-DLISTS_NO_PREFETCH` disables prefetch for A/B measurement).

## Natural (Timsort-like) sort
Detects ascending and descending runs, reverses descending runs in
place, merges adjacent run pairs per pass. O(n) on sorted or reversed
data, O(n log n) worst case, O(1) extra memory.

## LSD radix sort
Base 256, four passes over sign-flipped 32-bit keys, 256 bucket
heads/tails. O(n) time, O(1) extra memory, stable. Fastest sort here
for large random integer data.

## K-way heap merge
Binary min-heap over k sorted lists: O(N log k) time, O(k) memory.

## Floyd cycle detection, reverse
Tortoise-and-hare O(n)/O(1); in-place reverse O(n)/O(1).

## Skip list
Probabilistic levels (p=1/4, max 16), binary-search-like expected
O(log n) insert/search/remove on a sorted linked structure.

## SIMD arena scan
AVX2 `_mm256_cmpeq_epi32` over the arena `values[]` array with validity
check on matches; scalar fallback without AVX2. Pointer chasing cannot
use SIMD; the arena layout is what makes vectorisation possible.

## Adaptive AI layer (always compiled in, no disable option)
Frequency-learned move-to-front: each access increments a counter,
hot nodes (freq >= 2 or long walk) move to the front. Hot prediction
compares node frequency with the list average. Sort selection samples
distribution features (size, descents, runs, value range) and picks
insertion / natural / radix / merge. Optional ONNX Runtime backend
(`src/ai_onnx.c`, `-DLISTS_WITH_ONNX=ON`, model contract documented in
`lists_ai.h`) with the lightweight C model as fallback; the ONNX path
is compile-guarded and was not verified on a machine with ONNX Runtime
installed. LibTorch was not integrated: it is a C++ API and would break
the pure C17/C23 + MSVC story; ONNX Runtime covers the same use case
through a C API.

## Benchmark methodology
Deterministic LCG data, correctness verified after every sort,
5 interleaved runs, medians reported. Linux: GCC 16 and Clang 23,
-O2/-O3/-Ofast/-march=native/LTO/PGO and prefetch on/off. Windows:
MSVC, GCC MinGW and Clang MinGW, all C17, best flags, built natively. WSL and Windows timings are noisy; small
differences are ties.


## Parallel merge sort and million strings (0.3.2)

The list is split into 4x-threads chunks, chunks are merge-sorted by a
thread pool dispatched through a C17 atomic counter, then merged
pairwise. Million-string benchmark: random-size strings (4-64 chars),
merge sort by strcmp, linear search scan, full free; results in README.

One thread per physical core: SMT siblings share execution units and
cache, so oversubscribing them does not help a memory-bound merge.

## SIMD arena scan: CPUID dispatch and assembly kernels

`lists_arena_contains()` scans the arena `values[]` array. At runtime
`lists_simd_level()` detects SIMD once (cached in a C17 atomic):
CPUID leaf 1 EDX.26 for SSE2; AVX2 additionally needs OSXSAVE,
XCR0[2:1] set (OS saves xmm+ymm) and CPUID leaf 7 EBX.5. The optional
AVX-512 kernel (`LISTS_ENABLE_AVX512_ASM=ON`, off by default) also
needs leaf 7 EBX.16 (AVX512F) and XCR0 opmask/ZMM bits 5,6,7.
When SIMD is detected, the hand-written assembly kernel runs instead
of native C; otherwise the scalar C reference
(`lists_arena_contains_scalar()`) is used. Assembly is x86-64 only,
GCC/Clang (including MinGW); MSVC builds use the C path.

Kernels return the index of the first value match; the C caller checks
the arena `valid[]` bitmap and resumes after a stale slot, so the
kernel stays a pure value scan with no out-of-bounds reads.

SSE2 kernel core (16 ints/iteration, OR-reduced mask test):

```asm
	movd	xmm0, edx
	pshufd	xmm0, xmm0, 0	/* broadcast needle to 4 lanes */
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
	jnz	.Lhit16		/* scalar rescan of the block */
	add	r9, 16
	sub	rcx, 16
	cmp	rcx, 16
	jae	.Lloop16
```

AVX2 kernel core (32 ints/iteration, `vzeroupper` before return):

```asm
	vmovd	xmm0, edx
	vpbroadcastd ymm0, xmm0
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
```

Optional AVX-512 kernel core (64 ints/iteration, mask registers):

```asm
	vmovd	xmm0, edx
	vpbroadcastd zmm0, xmm0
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
```

Benchmark (full scan, absent needle, 1000000 ints, median of 5
interleaved rounds): scalar C 0.837 ms Linux / 0.899 ms Windows,
SSE2 asm 0.308 / 0.495 ms, AVX2 asm 0.257 / 0.371 ms. The scan is
memory bound at 4 MB; wider vectors help but do not scale linearly.

## Head-to-head benchmark methodology

`bench/bench_compare.cpp` compares listsC (merge and radix), GLib
GSList, utlist, `std::forward_list<int>` and `std::list<int>` on identical fixed-seed data:
build_front (allocation included), sort of a list built in input
order, and traversal sum. 1000000 ints, 5 interleaved rounds with
rotating order, warmup at 100000, medians via
`bench/compare_median.py`. Since 0.3.13 the build timer includes initial
arena allocation. Both standard containers use range assignment before
the sort timer and check sorted order after the traversal timer.

Larger arena blocks (65536 nodes minimum growth, 0.3.12): push_front
1000000 median 15.82 ms before vs 15.47 ms after, radix 270.9 vs
268.1 ms, median of 5 interleaved runs; inside noise, fewer
reallocations, up to 1 MiB spare capacity.
