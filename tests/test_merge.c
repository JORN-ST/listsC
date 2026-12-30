#include "lists.h"
#include <assert.h>
#include <stdlib.h>

int main(void){
  lists_t a,b; lists_init(&a); lists_init(&b);
  assert(lists_push_back(&a,1)); assert(lists_push_back(&b,2));
  assert(lists_push_back(&b,3));
  assert(lists_merge(&a,&b));
  assert(lists_size(&a)==3 && lists_empty(&b) && lists_tail(&a)->value==3);
  lists_clear(&a); lists_clear(&b); return 0;
}
