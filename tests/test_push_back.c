#include "lists.h"
#include <assert.h>
#include <stdlib.h>

int main(void){
  lists_t a; assert(lists_init_arena(&a,3));
  for(int i=0;i<1000;i++) assert(lists_push_back(&a,i));
  assert(lists_size(&a)==1000 && a.head->value==0 && a.tail->value==999);
  int expect=0;
  for(lists_node_t*n=a.head;n;n=n->next) assert(n->value==expect++);
  lists_clear(&a); return 0;
}
