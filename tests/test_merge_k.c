#include "lists.h"
#include <assert.h>
#include <stdlib.h>

int main(void){
  lists_t in[4], out;
  for(int i=0;i<4;i++){ lists_init(&in[i]);
    for(int j=i;j<100;j+=4) assert(lists_push_back(&in[i],j)); }
  lists_init(&out);
  lists_t *arr[4]={&in[0],&in[1],&in[2],&in[3]};
  assert(lists_merge_k(&out,arr,4));
  assert(lists_size(&out)==100);
  int expect=0;
  for(lists_node_t*n=lists_head(&out);n;n=lists_next(&out,n)) assert(n->value==expect++);
  lists_clear(&out);
  for(int i=0;i<4;i++) lists_clear(&in[i]);
  return 0;
}
