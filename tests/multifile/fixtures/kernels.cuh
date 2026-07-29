#pragma once

/* Declarations only: the definitions live in worker.cu, which is the shape
 * that used to lose the kernel — a body-less callee. */
__global__ void scale(float *out, const float *in, int n);
__device__ float helper(float x);
