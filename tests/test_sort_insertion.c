#include "lists.h"
#include <assert.h>
#include <stdlib.h>

int main(void){
  lists_t l; lists_init(&l);
  int v[]={5,1,4,1,3};
  for(int i=0;i<5;i++) assert(lists_push_back(&l,v[i]));
  lists_sort_insertion(&l);
  int expect[]={1,1,3,4,5}; int i=0;
  for(lists_node_t*n=lists_head(&l);n;n=lists_next(&l,n)) assert(n->value==expect[i++]);
  lists_clear(&l); return 0;
}
