#include "kernels.cuh"

__device__ float helper(float x) { return x * 2.0f; }

__global__ void scale(float *out, const float *in, int n) {
  int i = blockIdx.x * blockDim.x + threadIdx.x;
  if (i < n)
    out[i] = helper(in[i]);
}
