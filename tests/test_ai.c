#include "lists.h"
#include <assert.h>
#include <stdlib.h>

#include "lists_ai.h"
int main(void){
  lists_t l; lists_init(&l);
  for(int i=0;i<100;i++) assert(lists_push_back(&l,i));
  lists_ai_t ai; lists_ai_init(&ai);
  for(int i=0;i<50;i++) assert(lists_ai_access(&ai,&l,99));
  assert(lists_head(&l)->value==99); /* learned move-to-front */
  assert(lists_ai_predict_hot(&ai,&l,99));
  assert(!lists_ai_access(&ai,&l,12345));
  lists_clear(&l);
  lists_t s; lists_init(&s);
  for(int i=0;i<1000;i++) assert(lists_push_back(&s,i));
  assert(lists_ai_choose_sort(&s)==LISTS_SORT_NATURAL);
  lists_clear(&s);
  lists_t r; assert(lists_init_arena(&r,1024));
  unsigned rng=7;
  for(int i=0;i<20000;i++){ rng=rng*1664525u+1013904223u;
    assert(lists_push_back(&r,(int)(rng>>16)%1000)); }
  lists_sort_kind_t kind=lists_ai_sort(&r);
  assert(kind==LISTS_SORT_RADIX);
  for(lists_node_t*n=lists_head(&r);n&&lists_next(&r,n);n=lists_next(&r,n)) assert(n->value<=lists_next(&r,n)->value);
  lists_clear(&r);
  float f[4]={10.f,0.5f,20.f,0.5f}; lists_sort_kind_t out;
  (void)lists_ai_onnx_choose("no-such-model.onnx",f,&out); /* fallback path */
  return 0;
}
