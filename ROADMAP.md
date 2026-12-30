# Roadmap

Current version: 0.2.10 (Testing).

## Done
- [x] Arena allocator, cache-friendly nodes, SIMD arena scan
- [x] Merge / natural / radix / insertion sort, k-way heap merge
- [x] Floyd cycle detection, in-place reverse, skip list
- [x] Adaptive AI access and sort selection, ONNX optional backend
- [x] C17 baseline, optional C23, MSVC build, CLion project
- [x] CI: GCC/Clang matrix, sanitizers, valgrind, CodeQL, Doxygen,
      benchmark regression, MSBuild on Windows
- [x] Benchmarks vs utlist, Linux and Windows, OpenCL negative result

## Next
- [ ] Verify ONNX Runtime backend on a machine with the SDK installed
- [ ] Generic element type (void* / macro-generated typed lists)
- [ ] Thread-safe variant with per-list locking
- [ ] Fuzzing target for sort/merge invariants
- [ ] 1.0.0 stable release after API freeze
