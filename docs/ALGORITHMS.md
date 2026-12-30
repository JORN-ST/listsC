# Algorithms

Version 0.3.2. All algorithms are tested per-algorithm in `tests/`
(19 CTest tests) and benchmarked in `bench/bench_lists.c` against
utlist (vendored `bench/utlist.h`, BSD licence in the file).

## Arena allocation and cache layout
Nodes are 32 bytes, 16-byte aligned (_Alignas). Arena chunks hold nodes, a parallel `int values[]`
array and a validity bitmap in one allocation. Sequential push is
cache friendly, bulk free is O(chunks), removed slots go to a free list
and are marked invalid so the SIMD scan stays correct.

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

## Adaptive AI layer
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
