# lists

![CI](https://github.com/JORN-ST/listsC/actions/workflows/ci.yml/badge.svg)
![MSBuild](https://github.com/JORN-ST/listsC/actions/workflows/msbuild.yml/badge.svg)
![CodeQL](https://github.com/JORN-ST/listsC/actions/workflows/codeql.yml/badge.svg)
![C17](https://img.shields.io/badge/C-17%20baseline%20%2F%2023%20optional-blue)
![Version](https://img.shields.io/badge/version-0.3.13-green)

A fast singly linked list library in C: arena allocation, cache-friendly
16-byte nodes linked by 32-bit offsets, prefetching traversal, SIMD arena
scan, advanced algorithms and an adaptive ("AI") layer that is always
compiled in. Static and shared libraries via CMake.
Version 0.3.13 (Testing, below 1.0.0).

## Features

- Arena allocator: one contiguous growable block of 16-byte nodes linked
  by 32-bit offsets (`next`/`head`/`tail` are node indices, `LISTS_NIL`
  terminates), a parallel `int values[]` array and a validity bitmap;
  sequential allocation, bulk free, free-list reuse. Offsets stay valid
  when the arena reallocates. The public function API is unchanged;
  traversal uses `lists_head()` / `lists_tail()` / `lists_next()` /
  `lists_node_at()` to resolve offsets. Every list is arena-backed
  (`lists_init` creates the arena lazily, `lists_init_arena` pre-sizes
  it); merging lists from different arenas copies values, merging lists
  that share an arena is an O(1) splice.
- C17 baseline everywhere including MSVC; C23 optional
  (`-DLISTS_C_STANDARD=23`) where the compiler allows it: `nullptr`,
  `bool` without `<stdbool.h>`, `[[nodiscard]]`, `typeof`, `constexpr`,
  `[[maybe_unused]]`.
- C17 features: `_Static_assert`, `_Alignas(16)` nodes, `_Generic`
  type-generic push, `<stdatomic.h>` operation counter (MSVC:
  `/experimental:c11atomics`, set by CMake).
- Algorithms: bottom-up merge sort, natural Timsort-like run sort, LSD
  radix sort, insertion sort, k-way heap merge, Floyd cycle detection,
  in-place reverse, skip list search, SIMD (AVX2) arena membership scan.
- Adaptive AI layer, always compiled in (no build option to disable it): frequency-learned move-to-front access, hot-access
  prediction, data-distribution sort selection; optional ONNX Runtime
  backend (`-DLISTS_WITH_ONNX=ON`) with a lightweight C fallback model.
- CLion project with CMakePresets and run configurations.
- Doxygen API documentation, generated in CI as an HTML artifact.

## Complexity

| Operation | Time | Extra memory | Notes |
|---|---|---|---|
| push_front / push_back / pop_front | O(1) | O(1) | tail offset, arena |
| find / remove | O(n) | O(1) | prefetched |
| arena_contains (SIMD) | O(n) vectorised | O(1) | AVX2 scan of arena values |
| reverse | O(n) | O(1) | in place |
| has_cycle (Floyd) | O(n) | O(1) | tortoise and hare |
| merge (concat) | O(1) same arena, O(n) cross-arena copy | O(1) | offset splice |
| merge_k (heap) | O(N log k) | O(k) | binary min-heap |
| sort_merge (bottom-up) | O(n log n) | O(1) | stable |
| sort_natural (run detection) | O(n) sorted, O(n log n) worst | O(1) | Timsort-like |
| sort_radix (LSD base 256) | O(n) | O(1) | 4 passes, stable |
| sort_insertion | O(n^2) | O(1) | tiny lists |
| skip list search/insert/remove | O(log n) expected | O(n) | binary-search-like |
| ai_access (learned) | amortised near O(1) skewed | O(1) | move-to-front + frequency |

## Build

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DLISTS_BUILD_BENCH=ON
cmake --build build -j
ctest --test-dir build --output-on-failure
./build/lists_example
./build/bench_lists 100000
```

C17 is the default baseline. Optional C23: `-DLISTS_C_STANDARD=23`
(MSVC stays on C17). Presets: `cmake --preset release`,
`cmake --preset c23`, `cmake --preset sanitizers`.

## Corrections in 0.3.13

Self-merge returns false. A failed k-way allocation preserves all list
contents. Resolve node pointers again after a merge attempt because
arena storage may move. Windows parallel sort waits for every worker
that started, including after a partial launch failure.

## Benchmarks

The tables below are historical. The current benchmark calls the lazy
arena row `push_front_lazy_arena`. Search rows report total time for
100 probes per physical position or miss, using identical keys for both
APIs after reversal. Slot zero is the logical tail. Skewed tests report
1000 items and exclude diagnostic output. Do not compare old search
timings directly with these rows.

Median of 5 interleaved runs, 100000 elements, milliseconds.
WSL/Windows timings are noisy; differences under ~10% are not conclusive.
Honest conclusion: this is not "the fastest list in the world" for every
operation. Pointer chasing is latency bound. The wins are structural:
arena allocation, radix sort, SIMD arena scan and learned access.

### Linux, GCC 16 / Clang 23, flags

| Algorithm | gcc16-O2 | gcc16-O3 | gcc16-Ofast | gcc16-O3-native | gcc16-O3-native-lto | gcc16-O3-native-pgo | clang23-O3-native-lto | gcc16-O3-native-noprefetch |
|---|---|---|---|---|---|---|---|---|
| push_front_arena | 2.112 | 2.046 | 2.192 | 2.253 | 1.878 | 2.245 | 1.962 | 2.045 |
| push_front_malloc | 3.012 | 3.005 | 3.364 | 3.369 | 3.14 | 3.005 | 2.839 | 3.147 |
| utlist_prepend | 1.349 | 1.34 | 1.326 | 1.449 | 1.492 | 1.426 | 1.267 | 1.266 |
| sort_merge | 18.859 | 19.147 | 19.003 | 21.655 | 21.218 | 20.69 | 18.378 | 21.92 |
| sort_natural | 27.445 | 23.856 | 23.475 | 23.791 | 25.442 | 25.312 | 24.167 | 24.021 |
| sort_radix | 4.36 | 5.284 | 4.917 | 4.739 | 5.881 | 6.191 | 5.915 | 6.197 |
| sort_ai | 5.159 | 6.721 | 5.094 | 5.982 | 5.038 | 4.864 | 4.196 | 4.693 |
| utlist_sort | 18.243 | 20.278 | 20.323 | 24.62 | 20.37 | 17.602 | 17.057 | 20.778 |
| sort_merge_nearly_sorted | 6.126 | 5.471 | 6.501 | 6.008 | 6.617 | 5.422 | 6.354 | 6.078 |
| sort_natural_nearly_sorted | 3.336 | 4.103 | 4.027 | 3.909 | 3.807 | 3.395 | 3.135 | 3.4 |
| sort_ai_nearly_sorted | 3.538 | 3.139 | 4.057 | 4.082 | 3.674 | 3.778 | 3.374 | 3.284 |
| reverse | 0.224 | 0.257 | 0.257 | 0.217 | 0.276 | 0.229 | 0.215 | 0.214 |
| find_last | 0.226 | 0.217 | 0.229 | 0.226 | 0.231 | 0.231 | 0.193 | 0.18 |
| arena_contains_simd | 0.056 | 0.07 | 0.057 | 0.029 | 0.028 | 0.024 | 0.021 | 0.023 |
| skip_search_10k | 4.437 | 5.118 | 4.661 | 4.35 | 4.499 | 5.09 | 4.354 | 4.321 |
| ai_access_skewed_100k | 1.862 | 1.773 | 1.906 | 1.973 | 1.697 | 2.044 | 1.28 | 2.016 |
| classic_find_skewed_100k | 207.279 | 205.213 | 204.223 | 211.355 | 206.595 | 206.251 | 201.129 | 179.971 |

Prefetch on/off: compare `gcc16-O3-native` with
`gcc16-O3-native-noprefetch`. On this workload prefetch is within noise
for most algorithms; it helps some traversals and hurts none measurably.

### Windows, MSVC / GCC MinGW / Clang MinGW, best flags

All three compilers in C17 mode. MSVC `/O2 /arch:AVX2 /fp:fast /GL
/LTCG /experimental:c11atomics`; GCC MinGW 15.2 and Clang MinGW
`-O3 -march=native -flto`, built natively on Windows.

| Algorithm | msvc | gcc | clang |
|---|---|---|---|
| push_front_arena | 2.455 | 2.03 | 2.198 |
| push_front_malloc | 5.783 | 7.094 | 5.988 |
| utlist_prepend | 4.15 | 4.407 | 4.314 |
| sort_merge | 28.606 | 25.361 | 25.118 |
| sort_natural | 32.787 | 29.526 | 30.698 |
| sort_radix | 7.291 | 8.844 | 8.789 |
| sort_ai | 8.048 | 8.987 | 8.393 |
| utlist_sort | 26.577 | 24.33 | 22.568 |
| sort_merge_nearly_sorted | 7.713 | 7.336 | 8.824 |
| sort_natural_nearly_sorted | 5.337 | 4.06 | 4.552 |
| sort_ai_nearly_sorted | 4.855 | 4.66 | 4.254 |
| reverse | 0.412 | 0.379 | 0.318 |
| find_last | 0.262 | 0.296 | 0.26 |
| arena_contains_simd | 0.079 | 0.041 | 0.029 |
| skip_search_10k | 4.998 | 5.284 | 6.282 |
| ai_access_skewed_100k | 1.614 | 2.073 | 1.84 |
| classic_find_skewed_100k | 322.155 | 280.826 | 267.437 |

### Comparison with utlist

`utlist_sort` is a merge sort over malloc'd nodes; `sort_radix` and the
adaptive `sort_ai` (which selects radix for large random data) are
roughly 4x faster at 100000 elements. Preallocation and lazy allocation use the same arena design. The old
malloc label is misleading. For nearly sorted data the natural
run sort beats plain merge sort. Classic skewed find is ~100x slower
than learned AI access on a hot-set workload; on uniform access the
adaptive layer gives no benefit and costs a frequency increment.

## Head-to-head vs GLib GSList, utlist, std::list (0.3.7)

`bench_compare` (C++17): same fixed-seed data, 1000000 ints, median of
5 interleaved rounds with rotating variant order, warmup at 100000.
Build: `-DLISTS_BUILD_BENCH=ON` (GLib comparison auto-detected via
pkg-config, `LISTS_BENCH_GLIB=OFF` disables it). Aggregate with
`python3 bench/compare_median.py results.csv`. Milliseconds, median.

Linux (WSL2, i7-8565U, GCC 15.2, `-O3 -march=native`):

| Variant | build_front | sort | traverse |
|---|---|---|---|
| listsC radix | 21.4 | **291.1** | **106.4** |
| listsC merge | **17.0** | 760.4 | 113.1 |
| GLib GSList | 23.9 | 377.2 | 108.9 |
| utlist | 19.0 | 659.1 | 114.3 |
| std::list | 23.2 | 350.7 | 113.6 |

Windows (native, i7-8565U, GCC MinGW 15.2, `-O3 -march=native`):

| Variant | build_front | sort | traverse |
|---|---|---|---|
| listsC radix | 25.3 | **286.2** | 112.5 |
| listsC merge | **22.5** | 801.2 | 110.1 |
| GLib GSList | 66.9 | 450.3 | **103.0** |
| utlist | 49.1 | 706.4 | 116.2 |
| std::list | 60.3 | 418.6 | 115.3 |

Conclusions, honestly: radix sort is the fastest sort here (~1.2x
std::list, ~1.3x GSList, ~2.3x utlist); arena build_front beats the
malloc-per-node libraries, clearly on Windows. Plain listsC merge sort
is the slowest sort measured - GSList/std::list merge sorts are better
tuned; use radix or the adaptive selector for large random data.
Traversal is a tie within noise (~103-116 ms): pointer chasing over
1000000 scattered nodes is latency bound for every library.

## Head-to-head vs kernel list, Boost.Intrusive, folly, EASTL (0.3.9)

Same `bench_compare`, 1000000 ints, median of 5 interleaved rounds.
Kernel list is a userspace port of the Linux `list.h` interface with a
stable merge sort (`bench/kernel_list.h`); Boost 1.90 Intrusive,
folly `IntrusiveList` (header-only, source tree via
`-DLISTS_BENCH_FOLLY_DIR=...`) and EASTL `list`
(`-DLISTS_BENCH_EASTL_DIR=... -DLISTS_BENCH_EABASE_DIR=...`) are
auto-detected/optional. Intrusive variants allocate one node per
element with malloc/new, as utlist does; listsC uses its arena.
folly::IntrusiveList has **no sort() API** - `sort_relink` is the
usual workaround (pointer array + `std::sort` + relink, array
allocation included), not a folly sort. Milliseconds, median.

Linux (WSL2, i7-8565U, GCC 15.2, `-O3 -march=native`):

| Variant | build_front | sort | traverse |
|---|---|---|---|
| listsC radix | **14.7** | 308.9 | 126.2 |
| kernel list (port) | 20.6 | 818.9 | **105.7** |
| Boost.Intrusive | 22.4 | 366.4 | 120.0 |
| folly IntrusiveList | 23.5 | 255.8 (sort_relink) | 121.4 |
| EASTL list | 20.0 | 348.1 | 122.1 |

Windows (native, i7-8565U, GCC MinGW 15.2, `-O3 -march=native`;
build_front spreads were wide, other load on the machine):

| Variant | build_front | sort | traverse |
|---|---|---|---|
| listsC radix | **18.5** | **271.2** | **110.0** |
| kernel list (port) | 52.9 | 900.4 | 112.7 |
| Boost.Intrusive | 68.6 | 440.2 | 139.8 |
| folly IntrusiveList | 72.6 | 315.3 (sort_relink) | 121.3 |
| EASTL list | 77.3 | 459.8 | 135.9 |

Conclusions, honestly: radix is the fastest *list sort* here on both
systems (Linux 308.9 vs EASTL 348.1, Boost 366.4, kernel merge
818.9; Windows 271.2 vs Boost 440.2, EASTL 459.8, kernel 900.4),
but on Linux the folly workaround - sorting a flat pointer array
with std::sort and relinking - beats it (255.8 ms), because it
sorts contiguous pointers instead of chasing nodes; on Windows
radix wins that comparison too (271.2 vs 315.3). Arena build_front
beats every malloc-per-node variant. Traversal is again a latency
bound tie (~106-140 ms). So: fastest sort among the list libraries
measured, not "fastest list in the world" - a flat array of
pointers can still win on Linux.

### SSE2 / AVX2 assembly arena scan vs C

Hand-written x86-64 assembly (`src/arena_scan_sse2.S`, Intel syntax,
System V and Windows x64 ABIs), dispatched at runtime by CPUID
(SSE2; AVX2 needs OSXSAVE + XCR0 ymm state + leaf 7 EBX.5). When SIMD
is detected the assembly kernel runs instead of native C. Options:
`LISTS_ENABLE_SSE2_ASM=ON` (default, GCC/Clang x86-64; MSVC falls back
to C), `LISTS_ENABLE_AVX512_ASM=OFF` (optional AVX-512 kernel, off by
default). Full scan, absent needle, 1000000 ints, median ms:

| Kernel | Linux | Windows |
|---|---|---|
| scalar C | 0.837 | 0.899 |
| SSE2 asm (16/iter) | 0.308 | 0.495 |
| AVX2 asm (32/iter) | **0.257** | **0.371** |
| dispatch (arena) | 0.297 | 0.329 |

SSE2 asm is ~2.7x (Linux) / ~1.8x (Windows) the scalar C reference,
AVX2 asm ~3.3x / ~2.4x; the scan is memory bound at this size.
Assembly fragments and dispatch details: docs/ALGORITHMS.md.

## Documentation

- [docs/ALGORITHMS.md](docs/ALGORITHMS.md) - algorithm notes
- [CHANGELOG.md](CHANGELOG.md) - every batch and version
- [ROADMAP.md](ROADMAP.md)
- Doxygen: `doxygen Doxyfile`, HTML in `docs/doxygen/html`


## Million strings, threads, build options (0.3.2)

`bench_strings` builds a list of 1000000 strings of random size
(4-64 chars), merge-sorts it, scans/searches it and frees everything
(leak-checked with valgrind/ASan). `test_strings_million` is the same
code as a CTest.

Parallel merge sort (`lists_sort_merge_parallel`, thread pool,
C17 atomic task counter) can be toggled; the adaptive AI layer is
always compiled in and has no disable option:

```sh
cmake -DLISTS_ENABLE_THREADS=ON ..
cmake -DLISTS_ENABLE_THREADS=OFF ..
cmake -DLISTS_ONE_THREAD_PER_CORE=OFF ..  # allow SMT threads
```

Measured (Linux, Release): 1000000 random-size strings (35.0 MB payload):
build 136 ms, merge sort 711 ms, search scan 165 ms, free 354 ms.
ASan/UBSan clean at 200000 strings; valgrind not installed on the
benchmark host, CI valgrind job covers the test suite.
Parallel merge sort, 1000000 ints: 1 thread 437 ms, 2 threads 407 ms,
4 threads 424 ms - no meaningful gain, serial merge and memory
bandwidth dominate; reported honestly.

Threading policy: one thread per physical core, never per SMT thread.
lists_physical_cores() counts physical cores (/proc/cpuinfo unique
physical/core id on Linux, RelationProcessorCore on Windows);
lists_sort_merge_parallel(list, 0) uses exactly that many threads and
explicit counts are capped at the physical core count.
LISTS_ONE_THREAD_PER_CORE=OFF means all logical (SMT) threads are used.

Benchmarks 0.3.2: physical cores (cap 3) vs logical threads (cap 4),
1000000 ints parallel sort: 423 ms vs 427 ms, tie. AI on/off library
size: 23574 B vs 20078 B static archive. Million random-size strings
on Windows, sort: GCC MinGW 813 ms, MSVC 844 ms, Clang MinGW 1800 ms;
build 154/168/210 ms, search scan 142/132/194 ms, free 368/327/548 ms.
Note: Windows benchmark ran while 5 threads were busy with another
task, timings may be disturbed; treat as indicative, not final.

## 32-bit offsets instead of pointers (0.3.12)

Nodes shrank from 32 to 16 bytes: `next`, `head` and `tail` are now
32-bit arena offsets (node indices) instead of 64-bit pointers, in one
contiguous growable arena block. Twice as many nodes fit in a cache
line and offsets survive arena reallocation.

Radix sort, 1000000 ints, median of 5 interleaved before/after runs
(same host, Release, warmup 100000, correctness verified by the
benchmark): **296.0 ms before (32-byte pointer nodes) vs 263.1 ms
after (16-byte offset nodes), about 11% faster**. The before runs
spread 284.6-366.3 ms and the after runs 248.7-290.6 ms on a noisy
WSL2 host, so treat the gain as indicative, not exact.

Arena blocks grew to at least 65536 nodes (1 MiB of nodes) per growth
step, default initial capacity 65536. Benchmark 1000000 elements,
median of 5 interleaved before/after runs: push_front_arena
15.82 ms before vs 15.47 ms after, sort_radix 270.9 ms vs 268.1 ms.
Both differences are inside run-to-run noise on this host: the win is
fewer reallocations while building, paid with up to one 1 MiB block of
spare capacity.
