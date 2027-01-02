# Changelog

## [0.3.13] - 2027-01-02 (Testing)

- Fix #6: track successful Windows worker handles, wait individually and guard job lifetime on wait failure. Fix a double free in the core-count fallback.
- Reject self-merge and reserve copy space before consuming k-way inputs. Add allocation-failure, retry and Windows worker fault tests.
- Correct benchmark labels, skewed sizes and timing. Repeat matched searches at three positions and on misses.

## [0.3.12] - 2026-12-30

- perf: arena growth blocks increased to at least 65536 nodes (1 MiB of nodes), default initial capacity 65536; benchmark 1M median of 5 interleaved: push_front_arena 15.82 -> 15.47 ms, sort_radix 270.9 -> 268.1 ms (inside noise, fewer reallocations)

## [0.3.11] - 2026-12-30

- docs: offset arena design and radix benchmark before/after (1M ints, median of 5 interleaved: 296.0 ms pointer nodes vs 263.1 ms offset nodes), AI always compiled in, README/ALGORITHMS/ROADMAP/Doxygen updated

## [0.3.10] - 2026-12-30

- feat: 32-bit arena offsets instead of pointers (next/head/tail are node indices, LISTS_NIL), 16-byte nodes in one contiguous growable arena; public function API unchanged, lists_head/lists_tail/lists_next/lists_node_at accessors added
- build: adaptive AI always compiled in, LISTS_ENABLE_AI option removed

## [0.3.9] - 2026-12-30

- docs: head-to-head results vs kernel list, Boost.Intrusive, folly IntrusiveList, EASTL list (1M, Linux and Windows, interleaved medians)

## [0.3.8] - 2026-12-30

- bench: head-to-head vs Linux kernel list (userspace port), Boost.Intrusive, folly IntrusiveList, EASTL list in bench_compare (auto-detected, optional)

## [0.3.7] - 2026-12-30

- docs: head-to-head results vs GLib GSList/utlist/std::list, SSE2/AVX2 asm fragments and dispatch in ALGORITHMS.md, Doxygen updated

## [0.3.6] - 2026-12-30

- fix: Windows x64 ABI register order in SSE2/AVX2/AVX-512 asm kernels

## [0.3.5] - 2026-12-30

- fix: Windows MinGW lists.lib collision between static and shared targets

## [0.3.4] - 2026-12-30

- feat: CPUID SIMD detection (SSE2/AVX2 + OSXSAVE/XCR0) and assembly dispatch; AVX2 asm arena scan kernel

## [0.3.3] - 2026-12-30

- bench: head-to-head vs GLib GSList, utlist, std::list (bench_compare, interleaved medians)
- feat: hand-written SSE2 x86-64 assembly arena scan (LISTS_ENABLE_SSE2_ASM), scalar C reference

## [0.3.2] - 2026-12-30

- docs: Windows benchmark disturbance note, Doxygen updated

## [0.3.1] - 2026-12-30

- bench: physical vs logical threads, AI on/off size, Windows three compilers million strings
- fix: portable clock() timing in string benchmark (MinGW/MSVC)
- docs: Doxygen and documentation updated

## [0.3.0] - 2026-12-30

- feat: million random-size strings test/benchmark (sort, search, leak-checked free)
- feat: parallel merge sort thread pool, C17 atomics, scaling benchmark
- build: LISTS_ENABLE_THREADS / LISTS_ENABLE_AI / LISTS_ONE_THREAD_PER_CORE CMake options
- docs: Doxygen and documentation updated, one thread per physical core

## [0.2.16] - 2026-12-30

- remove: OpenCL GPU search benchmark and its documentation sections

## [0.2.15] - 2026-12-30

- docs: refresh benchmark tables, native Windows GCC, C17 baseline (#4)

## [0.2.14] - 2026-12-30

- feat: C17 _Static_assert, _Alignas, _Generic, atomics with test (#4)

## [0.2.13] - 2026-12-30

- build: C17 baseline, C23 optional (#4)

## [0.2.12] - 2026-12-30

- ci: CodeQL actions read permission (#5)

## [0.2.11] - 2026-12-30

- ci: default Visual Studio generator on windows-latest, CodeQL contents permission (#3, #4)

## [0.2.10] - 2026-12-30

- docs: README badges, complexity and benchmark tables, ALGORITHMS, ROADMAP (#4)

## [0.2.9] - 2026-12-30

- feat: OpenCL GPU search benchmark, small buffers; fix classic-find checksum (#4)

## [0.2.8] - 2026-12-30

- fix: portable benchmark timer (QueryPerformanceCounter on Windows), MSVC warnings (#4)

## [0.2.7] - 2026-12-30

- fix: benchmark utlist setup O(n) prepend+reverse, direct free (#4)

## [0.2.6] - 2026-12-30

- feat: LISTS_NO_PREFETCH switch for prefetch on/off benchmark (#4)

## [0.2.5] - 2026-12-30

- chore: CLion project, CMakePresets and run configurations (#4)

## [0.2.4] - 2026-12-30

- ci: fix MSBuild workflow via CMake Visual Studio generator, MSVC C17 (#4)

## [0.2.3] - 2026-12-30

- ci: GCC/Clang C23/C17 matrix, sanitizers, valgrind, CodeQL, Doxygen, benchmark (#4)

## [0.2.2] - 2026-12-30

- docs: Doxygen configuration and API comments (#4)

## [0.2.1] - 2026-12-30

- feat: benchmark vs utlist with correctness checks (#4)

## [0.2.0] - 2026-12-30

- feat: example program, remove old main.c (#4)

## [0.2.0] - 2026-12-30

- feat: optional ONNX Runtime backend source (#4)

## [0.2.0] - 2026-12-30

- feat: adaptive AI access, sort selection, ONNX fallback hook (#4)

## [0.1.17] - 2026-12-30

- feat: skip list O(log n) search with test (#4)

## [0.1.16] - 2026-12-30

- feat: SIMD arena membership scan with test (#4)

## [0.1.15] - 2026-12-30

- feat: k-way heap merge with test (#4)

## [0.1.14] - 2026-12-30

- feat: insertion sort for tiny lists with test (#4)

## [0.1.13] - 2026-12-30

- feat: LSD radix sort base 256 with test (#4)

## [0.1.12] - 2026-12-30

- feat: natural Timsort-like run sort with test (#4)

## [0.1.11] - 2026-12-30

- feat: bottom-up merge sort O(1) memory with test (#4)

## [0.1.10] - 2026-12-30

- feat: O(1) merge/concat with test (#4)

## [0.1.9] - 2026-12-30

- feat: Floyd cycle detection with test (#4)

## [0.1.8] - 2026-12-30

- feat: in-place reverse with test (#4)

## [0.1.7] - 2026-12-30

- feat: print with test (#4)

## [0.1.6] - 2026-12-30

- feat: find with prefetch and test (#4)

## [0.1.5] - 2026-12-30

- feat: remove first match with prefetch and test (#4)

## [0.1.4] - 2026-12-30

- feat: pop_front with test (#4)

## [0.1.3] - 2026-12-30

- feat: push_back O(1) via tail with test (#4)

## [0.1.2] - 2026-12-30

- feat: push_front with test (#4)

## [0.1.1] - 2026-12-30

- feat: library skeleton, arena allocator, CMake static+shared (#4)
