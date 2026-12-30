#include "lists.h"
#include <assert.h>
#include <stdlib.h>

int main(void){
  lists_t l; lists_init(&l);
  assert(lists_empty(&l) && lists_size(&l)==0);
  lists_clear(&l);
  lists_t a; assert(lists_init_arena(&a,4));
  assert(lists_empty(&a)); lists_clear(&a);
  return 0;
}
