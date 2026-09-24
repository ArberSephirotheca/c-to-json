#pragma once

#include <cuda_fp16.h>

struct __nv_bfloat16_t {
  unsigned short __raw;
  /* Declared only, on purpose: see __half_t in cuda.h. A body cannot
   * compute the bfloat16 bit pattern, and a truncated value would be wrong
   * rather than unknown. */
  __host__ __device__ __nv_bfloat16_t();
  __host__ __device__ __nv_bfloat16_t(float);
  __host__ __device__ __nv_bfloat16_t(int);
  __host__ __device__ __nv_bfloat16_t(double);
  __host__ __device__ operator float() const;
};
typedef struct __nv_bfloat16_t __nv_bfloat16;

struct __nv_bfloat162_t {
  __nv_bfloat16 x;
  __nv_bfloat16 y;
};
typedef struct __nv_bfloat162_t __nv_bfloat162;
typedef __nv_bfloat16  nv_bfloat16;
typedef __nv_bfloat162 nv_bfloat162;

__host__ __device__ float __bfloat162float(__nv_bfloat16 a);
__host__ __device__ __nv_bfloat16 __float2bfloat16(float a);
__host__ __device__ __nv_bfloat16 __float2bfloat16_rn(float a);
__host__ __device__ float2 __bfloat1622float2(__nv_bfloat162 a);
__host__ __device__ __nv_bfloat162 __float2bfloat162_rn(float a);
__host__ __device__ __nv_bfloat162 __floats2bfloat162_rn(float lo, float hi);
__host__ __device__ __nv_bfloat162 __float22bfloat162_rn(const float2 a);

__host__ __device__ __nv_bfloat16 __hadd(__nv_bfloat16 a, __nv_bfloat16 b);
__host__ __device__ __nv_bfloat16 __hsub(__nv_bfloat16 a, __nv_bfloat16 b);
__host__ __device__ __nv_bfloat16 __hmul(__nv_bfloat16 a, __nv_bfloat16 b);
__host__ __device__ __nv_bfloat16 __hdiv(__nv_bfloat16 a, __nv_bfloat16 b);
__host__ __device__ __nv_bfloat16 __hneg(__nv_bfloat16 a);
__host__ __device__ __nv_bfloat16 __hfma(__nv_bfloat16 a, __nv_bfloat16 b, __nv_bfloat16 c);

__host__ __device__ __nv_bfloat162 __hadd2(__nv_bfloat162 a, __nv_bfloat162 b);
__host__ __device__ __nv_bfloat162 __hsub2(__nv_bfloat162 a, __nv_bfloat162 b);
__host__ __device__ __nv_bfloat162 __hmul2(__nv_bfloat162 a, __nv_bfloat162 b);
__host__ __device__ __nv_bfloat162 __hdiv2(__nv_bfloat162 a, __nv_bfloat162 b);
__host__ __device__ __nv_bfloat162 __hneg2(__nv_bfloat162 a);
__host__ __device__ __nv_bfloat162 __hfma2(__nv_bfloat162 a, __nv_bfloat162 b, __nv_bfloat162 c);

__host__ __device__ bool __heq(__nv_bfloat16 a, __nv_bfloat16 b);
__host__ __device__ bool __hne(__nv_bfloat16 a, __nv_bfloat16 b);
__host__ __device__ bool __hlt(__nv_bfloat16 a, __nv_bfloat16 b);
__host__ __device__ bool __hgt(__nv_bfloat16 a, __nv_bfloat16 b);
__host__ __device__ bool __hle(__nv_bfloat16 a, __nv_bfloat16 b);
__host__ __device__ bool __hge(__nv_bfloat16 a, __nv_bfloat16 b);

__host__ __device__ __nv_bfloat16 hexp(__nv_bfloat16 a);
__host__ __device__ __nv_bfloat16 hlog(__nv_bfloat16 a);
__host__ __device__ __nv_bfloat16 hsqrt(__nv_bfloat16 a);
__host__ __device__ __nv_bfloat16 hrsqrt(__nv_bfloat16 a);
__host__ __device__ __nv_bfloat16 htanh(__nv_bfloat16 a);

__host__ __device__ __nv_bfloat162 h2exp(__nv_bfloat162 a);
__host__ __device__ __nv_bfloat162 h2log(__nv_bfloat162 a);
__host__ __device__ __nv_bfloat162 h2sqrt(__nv_bfloat162 a);
