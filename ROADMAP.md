# Roadmap

Current version: 0.3.13 (Testing).

## Done
- [x] #6: Windows worker lifetime, merge failure handling and benchmark corrections
- [x] Arena allocator, cache-friendly nodes, SIMD arena scan
- [x] Merge / natural / radix / insertion sort, k-way heap merge
- [x] Floyd cycle detection, in-place reverse, skip list
- [x] Adaptive AI access and sort selection, ONNX optional backend
- [x] C17 baseline, optional C23, MSVC build, CLion project
- [x] CI: GCC/Clang matrix, sanitizers, valgrind, CodeQL, Doxygen,
      benchmark regression, MSBuild on Windows
- [x] Benchmarks vs utlist, Linux and Windows
- [x] Head-to-head vs GLib GSList, utlist, std::list (1M, interleaved medians)
- [x] Head-to-head vs kernel list, Boost.Intrusive, folly, EASTL (1M, Linux and Windows)
- [x] CPUID SIMD dispatch, SSE2/AVX2 asm arena scan, optional AVX-512
- [x] 32-bit arena offsets instead of pointers, 16-byte nodes
- [x] Adaptive AI always compiled in (no disable option)

## Next
- [ ] Verify ONNX Runtime backend on a machine with the SDK installed
- [ ] Generic element type (void* / macro-generated typed lists)
- [ ] Thread-safe variant with per-list locking
- [ ] Fuzzing target for sort/merge invariants
- [ ] 1.0.0 stable release after API freeze
