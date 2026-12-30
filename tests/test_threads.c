#include "lists_threads.h"
#include <assert.h>
#include <stdio.h>
int main(void){
  for(unsigned th=1;th<=4;th++){
    lists_t l; lists_init(&l);
    unsigned s=12345;
    for(int i=0;i<50000;i++){ s=s*1664525u+1013904223u; assert(lists_push_back(&l,(int)(s>>8))); }
    lists_sort_merge_parallel(&l,th);
    int prev=-1; size_t n=0;
    for(lists_node_t *c=lists_head(&l);c;c=lists_next(&l,c)){ assert(c->value>=prev); prev=c->value; n++; }
    assert(n==50000); lists_clear(&l);
  }
  puts("test_threads ok"); return 0;
}
