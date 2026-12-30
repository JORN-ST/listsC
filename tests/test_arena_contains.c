#include "lists.h"
#include <assert.h>
#include <stdlib.h>

int main(void){
  lists_t a; assert(lists_init_arena(&a,16));
  for(int i=0;i<1000;i++) assert(lists_push_back(&a,i*3));
  assert(lists_arena_contains(&a,999));
  assert(!lists_arena_contains(&a,1000));
  assert(lists_remove(&a,999));
  assert(!lists_arena_contains(&a,999));
  lists_t m; lists_init(&m); assert(lists_push_back(&m,1));
  assert(lists_arena_contains(&m,1)); /* every list is arena-backed */
  /* scalar reference agrees with the (possibly SSE2 asm) scan */
  assert(lists_arena_contains_scalar(&a, 2997));
  assert(!lists_arena_contains_scalar(&a, 999));
#ifdef LISTS_HAVE_SSE2_ASM
  /* kernel edge sizes: empty, tails, block boundaries, first/last hit */
  int buf[64];
  for (int i = 0; i < 64; i++) buf[i] = i * 7;
  for (size_t n = 0; n <= 64; n++) {
    assert(lists_arena_scan_sse2(buf, n, -1) == -1);
    if (n) {
      assert(lists_arena_scan_sse2(buf, n, 0) == 0);
      assert(lists_arena_scan_sse2(buf, n, buf[n - 1]) == (long)n - 1);
    }
  }
  if (lists_simd_level() == LISTS_SIMD_AVX2)
    for (size_t n = 0; n <= 64; n++) {
      assert(lists_arena_scan_avx2(buf, n, -1) == -1);
      if (n) assert(lists_arena_scan_avx2(buf, n, buf[n - 1]) == (long)n - 1);
    }
#endif
  lists_clear(&a); lists_clear(&m); return 0;
}
