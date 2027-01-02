#include <windows.h>
#include <assert.h>

static int attempts, waits, closes, fail_wait;
static LPTHREAD_START_ROUTINE entry;
static DWORD WINAPI delayed(LPVOID arg) {
  Sleep(30);
  return entry(arg);
}
static HANDLE launch(LPTHREAD_START_ROUTINE fn, LPVOID arg) {
  if (++attempts == 1) return NULL;
  entry = fn;
  return CreateThread(NULL, 0, delayed, arg, 0, NULL);
}
static DWORD join_worker(HANDLE h) {
  ++waits;
  return fail_wait ? WAIT_FAILED : WaitForSingleObject(h, INFINITE);
}
static BOOL close_worker(HANDLE h) {
  ++closes;
  return CloseHandle(h);
}
/* Make the test independent of the Windows runner's core count. */
#define GetLogicalProcessorInformation(buf,len) FALSE
#define GetSystemInfo(si) ((si)->dwNumberOfProcessors = 2)
#define CreateThread(sa,sz,fn,arg,flags,id) launch(fn,arg)
#define WaitForSingleObject(h,timeout) join_worker(h)
#define CloseHandle(h) close_worker(h)
#include "../src/threads.c"

int main(void) {
  for (fail_wait = 0; fail_wait <= 1; ++fail_wait) {
    attempts = waits = closes = 0;
    lists_t list;
    lists_init(&list);
    for (int i = 127; i >= 0; --i) assert(lists_push_back(&list, i));
    lists_sort_merge_parallel(&list, 2);
    assert(attempts == 2 && waits == 1 && closes == 1);
    lists_node_t *node = lists_head(&list);
    for (int i = 0; i < 128; ++i) {
      assert(node && node->value == i && node->arena_index == (unsigned)(127-i));
      node = lists_next(&list, node);
    }
    assert(!node && list.size == 128 && lists_tail(&list)->value == 127);
    lists_clear(&list);
  }
  return 0;
}
