/* Userspace port of the Linux kernel intrusive doubly linked list
 * (include/linux/list.h interface: struct list_head, LIST_HEAD, list_add,
 * list_for_each_entry) with a stable merge sort in the spirit of
 * lib/list_sort.c. Written for benchmarking only; not kernel code.
 * GPL-2.0 concepts, original implementation. */
#ifndef KERNEL_LIST_H
#define KERNEL_LIST_H
#include <stddef.h>

struct list_head {
  struct list_head *next, *prev;
};
#define LIST_HEAD_INIT(name) {&(name), &(name)}
#define LIST_HEAD(name) struct list_head name = LIST_HEAD_INIT(name)
static inline void INIT_LIST_HEAD(struct list_head *list) {
  list->next = list;
  list->prev = list;
}
static inline void __list_add(struct list_head *nw, struct list_head *prev,
                              struct list_head *next) {
  next->prev = nw;
  nw->next = next;
  nw->prev = prev;
  prev->next = nw;
}
static inline void list_add(struct list_head *nw, struct list_head *head) {
  __list_add(nw, head, head->next);
}
static inline void list_add_tail(struct list_head *nw,
                                 struct list_head *head) {
  __list_add(nw, head->prev, head);
}
#define list_entry(ptr, type, member) \
  ((type *)((char *)(ptr) - offsetof(type, member)))
#define list_for_each(pos, head) \
  for ((pos) = (head)->next; (pos) != (head); (pos) = (pos)->next)
#define list_for_each_safe(pos, n, head)                       \
  for ((pos) = (head)->next, (n) = (pos)->next; (pos) != (head); \
       (pos) = (n), (n) = (pos)->next)

/* Stable bottom-up merge sort over the next pointers (list_sort style),
 * then rebuild prev links and the sentinel. O(n log n), O(1) extra. */
typedef int (*list_cmp_fn)(const struct list_head *a,
                           const struct list_head *b);
static inline void list_sort_userspace(struct list_head *head,
                                       list_cmp_fn cmp) {
  struct list_head *list = head->next;
  if (list == head || list->next == head) return;
  head->prev->next = NULL; /* linearise */
  size_t width = 1;
  for (;;) {
    struct list_head *p = list, *tail = NULL;
    size_t merges = 0;
    while (p) {
      merges++;
      struct list_head *q = p;
      size_t plen = 0;
      for (size_t i = 0; i < width && q; i++) {
        plen++;
        q = q->next;
      }
      size_t qlen = width;
      while (plen > 0 || (qlen > 0 && q)) {
        struct list_head *e;
        if (plen == 0) {
          e = q; q = q->next; qlen--;
        } else if (!q || qlen == 0) {
          e = p; p = p->next; plen--;
        } else if (cmp(p, q) <= 0) {
          e = p; p = p->next; plen--;
        } else {
          e = q; q = q->next; qlen--;
        }
        if (tail) tail->next = e; else list = e;
        tail = e;
      }
      p = q;
    }
    if (tail) tail->next = NULL;
    if (merges <= 1) break;
    width *= 2;
  }
  /* rebuild prev links + sentinel */
  struct list_head *prev = head;
  for (struct list_head *p = list; p; p = p->next) {
    p->prev = prev;
    prev->next = p;
    prev = p;
  }
  prev->next = head;
  head->prev = prev;
}
#endif
