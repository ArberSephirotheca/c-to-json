#include "sugar.cuh"
#include <stddef.h>

struct S {
  int x;
};

__device__ void byval(const int n) { (void)n; }
__device__ void tdef(size_t n) { (void)n; }
__device__ void sref(S *p) { (void)p; }
__device__ void nested(int *__restrict__ *p) { (void)p; }
__device__ void plain(int **p) { (void)p; }
