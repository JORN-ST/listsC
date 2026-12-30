/* OpenCL parallel search over arena values, small buffers for iGPU.
 * Minimal OpenCL declarations (no SDK headers needed), link OpenCL.dll
 * on Windows or -lOpenCL on Linux. Measures transfer+kernel vs kernel
 * only vs CPU scan, honestly including overhead. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
typedef void *cl_platform_id; typedef void *cl_device_id;
typedef void *cl_context; typedef void *cl_command_queue;
typedef void *cl_mem; typedef void *cl_program; typedef void *cl_kernel;
typedef int cl_int; typedef unsigned cl_uint; typedef unsigned long cl_ulong;
typedef cl_ulong cl_bitfield; typedef size_t cl_device_info;
extern cl_int clGetPlatformIDs(cl_uint, cl_platform_id *, cl_uint *);
extern cl_int clGetDeviceIDs(cl_platform_id, cl_bitfield, cl_uint,
                             cl_device_id *, cl_uint *);
extern cl_int clGetDeviceInfo(cl_device_id, cl_device_info, size_t, void *,
                              size_t *);
extern cl_context clCreateContext(const void *, cl_uint, const cl_device_id *,
                                  void *, void *, cl_int *);
extern cl_command_queue clCreateCommandQueue(cl_context, cl_device_id,
                                             cl_bitfield, cl_int *);
extern cl_mem clCreateBuffer(cl_context, cl_bitfield, size_t, void *, cl_int *);
extern cl_int clEnqueueWriteBuffer(cl_command_queue, cl_mem, cl_uint, size_t,
                                   size_t, const void *, cl_uint, const void *,
                                   void *);
extern cl_int clEnqueueReadBuffer(cl_command_queue, cl_mem, cl_uint, size_t,
                                  size_t, void *, cl_uint, const void *,
                                  void *);
extern cl_program clCreateProgramWithSource(cl_context, cl_uint,
                                            const char **, const size_t *,
                                            cl_int *);
extern cl_int clBuildProgram(cl_program, cl_uint, const cl_device_id *,
                             const char *, void *, void *);
extern cl_kernel clCreateKernel(cl_program, const char *, cl_int *);
extern cl_int clSetKernelArg(cl_kernel, cl_uint, size_t, const void *);
extern cl_int clEnqueueNDRangeKernel(cl_command_queue, cl_kernel, cl_uint,
                                     const size_t *, const size_t *,
                                     const size_t *, cl_uint, const void *,
                                     void *);
extern cl_int clFinish(cl_command_queue);
static double now_ms(void) {
#ifdef _WIN32
  static long long freq = 0; long long c;
  __declspec(dllimport) int __stdcall QueryPerformanceCounter(long long *);
  __declspec(dllimport) int __stdcall QueryPerformanceFrequency(long long *);
  if (!freq) QueryPerformanceFrequency(&freq);
  QueryPerformanceCounter(&c);
  return (double)c * 1000.0 / (double)freq;
#else
  struct timespec ts; timespec_get(&ts, TIME_UTC);
  return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
#endif
}
static const char *kernel_src =
  "__kernel void search(__global const int *data, int n, int needle,"
  "                     __global int *out) {\n"
  "  int i = get_global_id(0);\n"
  "  if (i < n && data[i] == needle) atomic_add(out, 1);\n"
  "}\n";
int main(int argc, char **argv) {
  int n = argc > 1 ? atoi(argv[1]) : 262144; /* 1 MiB, small iGPU buffer */
  int *data = (int *)malloc((size_t)n * sizeof(int));
  if (!data) return 1;
  for (int i = 0; i < n; i++) data[i] = i * 3;
  int needle = (n - 1) * 3;
  /* CPU scan baseline */
  double t0 = now_ms(); int cpu_hits = 0;
  for (int r = 0; r < 20; r++)
    for (int i = 0; i < n; i++) cpu_hits += data[i] == needle;
  double cpu_ms = (now_ms() - t0) / 20.0;
  printf("cpu_scan,%d,%.3f\n", n, cpu_ms);
  cl_platform_id platform; cl_device_id device; cl_int err;
  if (clGetPlatformIDs(1, &platform, NULL) ||
      clGetDeviceIDs(platform, 4 /*CL_DEVICE_TYPE_GPU*/, 1, &device, NULL)) {
    printf("opencl_gpu,%d,unavailable\n", n);
    return 0;
  }
  char name[128] = {0}; cl_ulong mem = 0;
  clGetDeviceInfo(device, 0x102B /*CL_DEVICE_NAME*/, sizeof(name), name, NULL);
  clGetDeviceInfo(device, 0x101F /*CL_DEVICE_GLOBAL_MEM_SIZE*/, sizeof(mem),
                  &mem, NULL);
  fprintf(stderr, "OpenCL device: %s, global mem %llu MiB\n", name,
          (unsigned long long)(mem / 1048576));
  cl_context ctx = clCreateContext(NULL, 1, &device, NULL, NULL, &err);
  cl_command_queue queue = clCreateCommandQueue(ctx, device, 0, &err);
  cl_mem buf = clCreateBuffer(ctx, 2 /*CL_MEM_READ_ONLY*/,
                              (size_t)n * sizeof(int), NULL, &err);
  cl_mem out = clCreateBuffer(ctx, 1 /*CL_MEM_WRITE_ONLY*/, sizeof(int),
                              NULL, &err);
  cl_program prog =
      clCreateProgramWithSource(ctx, 1, &kernel_src, NULL, &err);
  if (clBuildProgram(prog, 1, &device, NULL, NULL, NULL)) {
    printf("opencl_gpu,%d,build-failed\n", n); return 1;
  }
  cl_kernel kernel = clCreateKernel(prog, "search", &err);
  clSetKernelArg(kernel, 0, sizeof(buf), &buf);
  clSetKernelArg(kernel, 1, sizeof(n), &n);
  clSetKernelArg(kernel, 2, sizeof(needle), &needle);
  clSetKernelArg(kernel, 3, sizeof(out), &out);
  size_t global = (size_t)n;
  int zero = 0, hits = 0;
  /* transfer + kernel, repeated */
  t0 = now_ms();
  for (int r = 0; r < 20; r++) {
    clEnqueueWriteBuffer(queue, buf, 1, 0, (size_t)n * sizeof(int), data, 0,
                         NULL, NULL);
    clEnqueueWriteBuffer(queue, out, 1, 0, sizeof(int), &zero, 0, NULL, NULL);
    clEnqueueNDRangeKernel(queue, kernel, 1, NULL, &global, NULL, 0, NULL,
                           NULL);
    clEnqueueReadBuffer(queue, out, 1, 0, sizeof(int), &hits, 0, NULL, NULL);
  }
  printf("opencl_transfer_kernel,%d,%.3f\n", n, (now_ms() - t0) / 20.0);
  /* kernel only, data resident */
  t0 = now_ms();
  for (int r = 0; r < 20; r++) {
    clEnqueueWriteBuffer(queue, out, 1, 0, sizeof(int), &zero, 0, NULL, NULL);
    clEnqueueNDRangeKernel(queue, kernel, 1, NULL, &global, NULL, 0, NULL,
                           NULL);
    clFinish(queue);
  }
  printf("opencl_kernel_only,%d,%.3f\n", n, (now_ms() - t0) / 20.0);
  fprintf(stderr, "hits gpu=%d cpu=%d\n", hits, cpu_hits / 20);
  free(data);
  return hits == 1 ? 0 : 1;
}
