#pragma once
#include <cuda.h>

__device__ int __popc(unsigned int x);
__device__ int __popcll(unsigned long long x);
template <typename T> __device__ T __ldg(const T *ptr);
