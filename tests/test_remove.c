#include "lists.h"
#include <assert.h>
#include <stdlib.h>

int main(void){
  lists_t a; assert(lists_init_arena(&a,4));
  for(int i=0;i<10;i++) assert(lists_push_back(&a,i));
  assert(lists_remove(&a,0)); assert(lists_remove(&a,9));
  assert(lists_remove(&a,5)); assert(!lists_remove(&a,42));
  assert(lists_size(&a)==7 && lists_head(&a)->value==1 && lists_tail(&a)->value==8);
  /* reused arena slot must work */
  assert(lists_push_back(&a,100)); assert(lists_tail(&a)->value==100);
  lists_clear(&a); return 0;
}
