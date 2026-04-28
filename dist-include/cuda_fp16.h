#pragma once

__device__ __half2 __ldcs(const  __half2 *const ptr);

__device__ __half __ldcs(const __half *const ptr);

__device__ int4 __ldcs(const int4 *ptr);

__host__ __device__ float __low2float(__half2 a);
__host__ __device__ float __high2float(__half2 a);
__host__ __device__ __half __low2half(__half2 a);
__host__ __device__ __half __high2half(__half2 a);
__host__ __device__ __half2 __halves2half2(__half lo, __half hi);
__host__ __device__ __half2 __low2half2(__half2 a);
__host__ __device__ __half2 __high2half2(__half2 a);
__host__ __device__ __half2 __lowhigh2highlow(__half2 a);

__host__ __device__ __half2 __hfma2(__half2 a, __half2 b, __half2 c);
__host__ __device__ __half2 __hfma2_sat(__half2 a, __half2 b, __half2 c);
__host__ __device__ __half __hfma(__half a, __half b, __half c);
__host__ __device__ __half __hfma_sat(__half a, __half b, __half c);
__host__ __device__ __half __habs(__half a);
__host__ __device__ __half2 __habs2(__half2 a);

__host__ __device__ bool __hisnan(__half a);
__host__ __device__ bool __hisinf(__half a);
/* hexp, hlog, hsqrt, hrsqrt, hsin, hcos, h2exp, h2log, h2sqrt are
 * declared as __device__ in cuda.h. Don't redeclare them here as
 * __host__ __device__ — that would be an overload conflict. */