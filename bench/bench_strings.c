/* Million random-size strings: build list, merge sort, search, free all.
   Usage: bench_strings [N]  (default 1000000) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
typedef struct snode{ char *s; struct snode *next; } snode_t;
static double now_ms(void){ struct timespec ts; timespec_get(&ts,TIME_UTC);
  return ts.tv_sec*1000.0+ts.tv_nsec/1e6; }
static snode_t *merge2(snode_t *a,snode_t *b){ snode_t d={0}; snode_t *t=&d;
  while(a&&b){ if(strcmp(a->s,b->s)<=0){t->next=a;a=a->next;}else{t->next=b;b=b->next;} t=t->next; }
  t->next=a?a:b; return d.next; }
static snode_t *msort(snode_t *h){ if(!h||!h->next) return h;
  snode_t *slow=h,*fast=h->next;
  while(fast&&fast->next){slow=slow->next;fast=fast->next->next;}
  snode_t *r=slow->next; slow->next=NULL; return merge2(msort(h),msort(r)); }
int main(int argc,char **argv){
  size_t n=argc>1?(size_t)atol(argv[1]):1000000;
  unsigned seed=987654321u; snode_t *head=NULL; size_t bytes=0;
  double t0=now_ms();
  for(size_t i=0;i<n;i++){
    seed=seed*1664525u+1013904223u; size_t len=4+(seed>>16)%61; /* 4..64 */
    char *s=malloc(len+1); snode_t *node=malloc(sizeof(*node));
    if(!s||!node){ fprintf(stderr,"oom\n"); return 1; }
    for(size_t k=0;k<len;k++){ seed=seed*1664525u+1013904223u; s[k]=(char)('a'+(seed>>16)%26); }
    s[len]='\0'; bytes+=len+1; node->s=s; node->next=head; head=node;
  }
  double t1=now_ms();
  head=msort(head);
  double t2=now_ms();
  size_t cnt=0; int sorted=1; const char *prev=NULL; size_t found=0;
  for(snode_t *c=head;c;c=c->next){ if(prev&&strcmp(prev,c->s)>0) sorted=0;
    prev=c->s; cnt++; if(c->s[0]=='m') found++; }
  double t3=now_ms();
  while(head){ snode_t *nx=head->next; free(head->s); free(head); head=nx; }
  double t4=now_ms();
  printf("strings=%zu bytes=%zu sorted=%d count=%zu found_m=%zu\n",n,bytes,sorted,cnt,found);
  printf("build=%.1f ms sort=%.1f ms search_scan=%.1f ms free=%.1f ms\n",
         t1-t0,t2-t1,t3-t2,t4-t3);
  return (sorted&&cnt==n)?0:1;
}
