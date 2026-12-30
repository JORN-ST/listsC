# lists

![CI](https://github.com/JORN-ST/listsC/actions/workflows/ci.yml/badge.svg)
![MSBuild](https://github.com/JORN-ST/listsC/actions/workflows/msbuild.yml/badge.svg)
![CodeQL](https://github.com/JORN-ST/listsC/actions/workflows/codeql.yml/badge.svg)
![C17](https://img.shields.io/badge/C-17%20baseline%20%2F%2023%20optional-blue)
![Version](https://img.shields.io/badge/version-0.2.10-green)

A fast singly linked list library in C: arena allocation, cache-friendly
32-byte nodes, prefetching traversal, SIMD arena scan, advanced algorithms
and an adaptive ("AI") layer. Static and shared libraries via CMake.
Version 0.2.10 (Testing, below 1.0.0).

## Features

- Arena allocator: nodes, a parallel `int values[]` array and a validity
  bitmap in one chunk; sequential allocation, bulk free, free-list reuse.
- C17 baseline everywhere including MSVC; C23 optional
  (`-DLISTS_C_STANDARD=23`) where the compiler allows it: `nullptr`,
  `bool` without `<stdbool.h>`, `[[nodiscard]]`, `typeof`, `constexpr`,
  `[[maybe_unused]]`.
- Algorithms: bottom-up merge sort, natural Timsort-like run sort, LSD
  radix sort, insertion sort, k-way heap merge, Floyd cycle detection,
  in-place reverse, skip list search, SIMD (AVX2) arena membership scan.
- C17 features: `_Static_assert`, `_Alignas(16)` nodes, `_Generic`
  type-generic push, `<stdatomic.h>` operation counter (MSVC:
  `/experimental:c11atomics`, set by CMake).
- Adaptive layer: frequency-learned move-to-front access, hot-access
  prediction, data-distribution sort selection; optional ONNX Runtime
  backend (`-DLISTS_WITH_ONNX=ON`) with a lightweight C fallback model.
- CLion project with CMakePresets and run configurations.
- Doxygen API documentation, generated in CI as an HTML artifact.

## Complexity

| Operation | Time | Extra memory | Notes |
|---|---|---|---|
| push_front / push_back / pop_front | O(1) | O(1) | tail pointer, arena |
| find / remove | O(n) | O(1) | prefetched |
| arena_contains (SIMD) | O(n) vectorised | O(1) | AVX2 scan of arena values |
| reverse | O(n) | O(1) | in place |
| has_cycle (Floyd) | O(n) | O(1) | tortoise and hare |
| merge (concat) | O(1) | O(1) | tail splice |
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

## Benchmarks

Median of 5 interleaved runs, 100000 elements, milliseconds.
WSL/Windows timings are noisy; differences under ~10% are not conclusive.
Honest conclusion: this is not "the fastest list in the world" for every
operation. Pointer chasing is latency bound. The wins are structural:
arena allocation, radix sort, SIMD arena scan and learned access.

### Linux, GCC 16 / Clang 23, flags

| Algorithm | gcc16-O2 | gcc16-O3 | gcc16-Ofast | gcc16-O3-native | gcc16-O3-native-lto | gcc16-O3-native-pgo | clang23-O3-native-lto | gcc16-O3-native-noprefetch |
|---|---|---|---|---|---|---|---|---|
| push_front_arena | 1.26 | 1.261 | 1.364 | 1.32 | 1.168 | 1.537 | 1.519 | 1.218 |
| push_front_malloc | 1.858 | 1.997 | 1.744 | 1.999 | 1.685 | 1.864 | 2.319 | 1.696 |
| utlist_prepend | 1.353 | 1.363 | 1.426 | 1.526 | 1.335 | 1.378 | 1.505 | 1.382 |
| sort_merge | 19.743 | 24.662 | 16.416 | 20.176 | 17.168 | 19.043 | 25.733 | 17.903 |
| sort_natural | 23.85 | 21.836 | 20.714 | 20.408 | 20.183 | 19.237 | 24.282 | 19.809 |
| sort_radix | 5.695 | 4.263 | 4.572 | 5.181 | 4.206 | 4.309 | 5.145 | 5.364 |
| sort_ai | 4.808 | 4.204 | 4.174 | 4.883 | 4.395 | 4.384 | 4.912 | 4.273 |
| utlist_sort | 19.266 | 20.382 | 20.575 | 24.857 | 17.203 | 20.274 | 26.671 | 23.271 |
| sort_merge_nearly_sorted | 6.625 | 4.965 | 4.563 | 5.378 | 4.348 | 5.508 | 6.507 | 4.29 |
| sort_natural_nearly_sorted | 3.524 | 2.952 | 3.711 | 3.346 | 2.823 | 3.614 | 3.32 | 3.376 |
| sort_ai_nearly_sorted | 3.046 | 3.184 | 3.111 | 3.109 | 3.203 | 3.157 | 3.114 | 2.942 |
| reverse | 0.2 | 0.182 | 0.166 | 0.167 | 0.238 | 0.191 | 0.241 | 0.197 |
| find_last | 0.203 | 0.216 | 0.192 | 0.186 | 0.236 | 0.18 | 0.222 | 0.174 |
| arena_contains_simd | 0.076 | 0.057 | 0.061 | 0.02 | 0.029 | 0.026 | 0.027 | 0.023 |
| skip_search_10k | 5.255 | 4.811 | 4.914 | 4.656 | 4.567 | 4.428 | 4.812 | 5.679 |
| ai_access_skewed_100k | 1.957 | 1.876 | 1.972 | 2.12 | 1.76 | 1.775 | 1.496 | 2.014 |
| classic_find_skewed_100k | 167.581 | 166.818 | 177.438 | 180.238 | 175.208 | 174.398 | 165.755 | 127.772 |

Prefetch on/off: compare `gcc16-O3-native` with
`gcc16-O3-native-noprefetch`. On this workload prefetch is within noise
for most algorithms; it helps some traversals and hurts none measurably.

### Windows, MSVC / GCC MinGW / Clang MinGW, best flags

MSVC C17 `/O2 /arch:AVX2 /fp:fast /GL /LTCG`; GCC/Clang MinGW C23
`-O3 -march=native -flto`. Note: the MinGW GCC installed on the Windows
host is broken (cc1 exits silently, no output file), so the GCC binary
was cross-built with MinGW GCC 13 and run on Windows.

| Algorithm | msvc | gcc | clang |
|---|---|---|---|
| push_front_arena | 1.908 | 2.023 | 2.004 |
| push_front_malloc | 5.614 | 7.554 | 7.068 |
| utlist_prepend | 5.829 | 5.894 | 5.366 |
| sort_merge | 22.988 | 23.449 | 22.546 |
| sort_natural | 34.539 | 28.473 | 38.877 |
| sort_radix | 5.941 | 5.191 | 6.688 |
| sort_ai | 7.5 | 6.457 | 6.654 |
| utlist_sort | 26.085 | 39.268 | 26.051 |
| sort_merge_nearly_sorted | 6.927 | 6.614 | 7.481 |
| sort_natural_nearly_sorted | 4.706 | 4.443 | 4.369 |
| sort_ai_nearly_sorted | 5.127 | 4.334 | 4.008 |
| reverse | 0.3 | 0.25 | 0.298 |
| find_last | 0.215 | 0.207 | 0.287 |
| arena_contains_simd | 0.089 | 0.029 | 0.03 |
| skip_search_10k | 5.643 | 5.551 | 5.596 |
| ai_access_skewed_100k | 2.02 | 2.374 | 2.233 |
| classic_find_skewed_100k | 243.065 | 267.72 | 283.528 |

### Comparison with utlist

`utlist_sort` is a merge sort over malloc'd nodes; `sort_radix` and the
adaptive `sort_ai` (which selects radix for large random data) are
roughly 4x faster at 100000 elements. `push_front_arena` beats both
malloc push and `utlist_prepend`. For nearly sorted data the natural
run sort beats plain merge sort. Classic skewed find is ~100x slower
than learned AI access on a hot-set workload; on uniform access the
adaptive layer gives no benefit and costs a frequency increment.

### OpenCL GPU search (small buffers, integrated GPU)

262144 ints (1 MiB), Intel UHD Graphics 620, median of 5:
CPU scan 0.021 ms, OpenCL kernel only 0.161 ms,
transfer+kernel about 10 ms. GPU search is not worthwhile at this size:
transfer and launch overhead dominate by two orders of magnitude.
`bench/opencl_search.c` reproduces the measurement.

## Documentation

- [docs/ALGORITHMS.md](docs/ALGORITHMS.md) - algorithm notes
- [CHANGELOG.md](CHANGELOG.md) - every batch and version
- [ROADMAP.md](ROADMAP.md)
- Doxygen: `doxygen Doxyfile`, HTML in `docs/doxygen/html`
