#pragma once
#include <cuda.h>

/* Stub for the CUDA Samples helper_math.h. Real CUDA does not ship this;
 * projects that need vector arithmetic on float2/3/4 etc. either #include
 * this file (the sample) or supply their own. Declarations here are
 * intentionally __host__ __device__ but with NO conflicting overloads — we
 * provide the same signatures as helper_math.h does in the CUDA Samples. */

__host__ __device__ float2 operator+(float2 a, float2 b);
__host__ __device__ float3 operator+(float3 a, float3 b);
__host__ __device__ float4 operator+(float4 a, float4 b);
__host__ __device__ float2 operator+(float2 a, float b);
__host__ __device__ float3 operator+(float3 a, float b);
__host__ __device__ float4 operator+(float4 a, float b);
__host__ __device__ float2 operator+(float a, float2 b);
__host__ __device__ float3 operator+(float a, float3 b);
__host__ __device__ float4 operator+(float a, float4 b);

__host__ __device__ float2 operator-(float2 a, float2 b);
__host__ __device__ float3 operator-(float3 a, float3 b);
__host__ __device__ float4 operator-(float4 a, float4 b);
__host__ __device__ float2 operator-(float2 a, float b);
__host__ __device__ float3 operator-(float3 a, float b);
__host__ __device__ float4 operator-(float4 a, float b);
__host__ __device__ float2 operator-(float2 a);
__host__ __device__ float3 operator-(float3 a);
__host__ __device__ float4 operator-(float4 a);

__host__ __device__ float2 operator*(float2 a, float2 b);
__host__ __device__ float3 operator*(float3 a, float3 b);
__host__ __device__ float4 operator*(float4 a, float4 b);
__host__ __device__ float2 operator*(float2 a, float b);
__host__ __device__ float3 operator*(float3 a, float b);
__host__ __device__ float4 operator*(float4 a, float b);
__host__ __device__ float2 operator*(float a, float2 b);
__host__ __device__ float3 operator*(float a, float3 b);
__host__ __device__ float4 operator*(float a, float4 b);

__host__ __device__ float2 operator/(float2 a, float2 b);
__host__ __device__ float3 operator/(float3 a, float3 b);
__host__ __device__ float4 operator/(float4 a, float4 b);
__host__ __device__ float2 operator/(float2 a, float b);
__host__ __device__ float3 operator/(float3 a, float b);
__host__ __device__ float4 operator/(float4 a, float b);

__host__ __device__ void operator+=(float2 &a, float2 b);
__host__ __device__ void operator+=(float3 &a, float3 b);
__host__ __device__ void operator+=(float4 &a, float4 b);
__host__ __device__ void operator+=(float2 &a, float b);
__host__ __device__ void operator+=(float3 &a, float b);
__host__ __device__ void operator+=(float4 &a, float b);

__host__ __device__ void operator-=(float2 &a, float2 b);
__host__ __device__ void operator-=(float3 &a, float3 b);
__host__ __device__ void operator-=(float4 &a, float4 b);
__host__ __device__ void operator-=(float2 &a, float b);
__host__ __device__ void operator-=(float3 &a, float b);
__host__ __device__ void operator-=(float4 &a, float b);

__host__ __device__ void operator*=(float2 &a, float2 b);
__host__ __device__ void operator*=(float3 &a, float3 b);
__host__ __device__ void operator*=(float4 &a, float4 b);
__host__ __device__ void operator*=(float2 &a, float b);
__host__ __device__ void operator*=(float3 &a, float b);
__host__ __device__ void operator*=(float4 &a, float b);

__host__ __device__ void operator/=(float2 &a, float2 b);
__host__ __device__ void operator/=(float3 &a, float3 b);
__host__ __device__ void operator/=(float4 &a, float4 b);
__host__ __device__ void operator/=(float2 &a, float b);
__host__ __device__ void operator/=(float3 &a, float b);
__host__ __device__ void operator/=(float4 &a, float b);

__host__ __device__ bool operator==(float2 a, float2 b);
__host__ __device__ bool operator==(float3 a, float3 b);
__host__ __device__ bool operator==(float4 a, float4 b);
__host__ __device__ bool operator!=(float2 a, float2 b);
__host__ __device__ bool operator!=(float3 a, float3 b);
__host__ __device__ bool operator!=(float4 a, float4 b);

__host__ __device__ int2 operator+(int2 a, int2 b);
__host__ __device__ int3 operator+(int3 a, int3 b);
__host__ __device__ int4 operator+(int4 a, int4 b);
__host__ __device__ int2 operator-(int2 a, int2 b);
__host__ __device__ int3 operator-(int3 a, int3 b);
__host__ __device__ int4 operator-(int4 a, int4 b);
__host__ __device__ int2 operator*(int2 a, int2 b);
__host__ __device__ int3 operator*(int3 a, int3 b);
__host__ __device__ int4 operator*(int4 a, int4 b);

__host__ __device__ float dot(float a, float b);
__host__ __device__ float dot(float2 a, float2 b);
__host__ __device__ float dot(float3 a, float3 b);
__host__ __device__ float dot(float4 a, float4 b);
__host__ __device__ float length(float v);
__host__ __device__ float length(float2 v);
__host__ __device__ float length(float3 v);
__host__ __device__ float length(float4 v);
__host__ __device__ float2 normalize(float2 v);
__host__ __device__ float3 normalize(float3 v);
__host__ __device__ float4 normalize(float4 v);
__host__ __device__ float3 cross(float3 a, float3 b);

__host__ __device__ float2 fminf(float2 a, float2 b);
__host__ __device__ float3 fminf(float3 a, float3 b);
__host__ __device__ float4 fminf(float4 a, float4 b);
__host__ __device__ float2 fmaxf(float2 a, float2 b);
__host__ __device__ float3 fmaxf(float3 a, float3 b);
__host__ __device__ float4 fmaxf(float4 a, float4 b);

__host__ __device__ float2 floorf(float2 v);
__host__ __device__ float3 floorf(float3 v);
__host__ __device__ float4 floorf(float4 v);
__host__ __device__ float2 fabs(float2 v);
__host__ __device__ float3 fabs(float3 v);
__host__ __device__ float4 fabs(float4 v);

__host__ __device__ float lerp(float a, float b, float t);
__host__ __device__ float2 lerp(float2 a, float2 b, float t);
__host__ __device__ float3 lerp(float3 a, float3 b, float t);
__host__ __device__ float4 lerp(float4 a, float4 b, float t);
__host__ __device__ float clamp(float v, float lo, float hi);
__host__ __device__ float2 clamp(float2 v, float2 lo, float2 hi);
__host__ __device__ float3 clamp(float3 v, float3 lo, float3 hi);
__host__ __device__ float4 clamp(float4 v, float4 lo, float4 hi);
__host__ __device__ float2 clamp(float2 v, float lo, float hi);
__host__ __device__ float3 clamp(float3 v, float lo, float hi);
__host__ __device__ float4 clamp(float4 v, float lo, float hi);
__host__ __device__ int clamp(int v, int lo, int hi);

__host__ __device__ float smoothstep(float a, float b, float x);

__host__ __device__ float2 make_float2(float s);
__host__ __device__ float3 make_float3(float s);
__host__ __device__ float4 make_float4(float s);
__host__ __device__ int2 make_int2(int s);
__host__ __device__ int3 make_int3(int s);
__host__ __device__ int4 make_int4(int s);
__host__ __device__ uint2 make_uint2(unsigned int s);
__host__ __device__ uint3 make_uint3(unsigned int s);
__host__ __device__ uint4 make_uint4(unsigned int s);
__host__ __device__ float2 make_float2(int2 a);
__host__ __device__ float3 make_float3(int3 a);
__host__ __device__ float4 make_float4(int4 a);
__host__ __device__ float2 make_float2(uint2 a);
__host__ __device__ float3 make_float3(uint3 a);
__host__ __device__ float4 make_float4(uint4 a);
__host__ __device__ int2 make_int2(uint2 a);
__host__ __device__ int3 make_int3(uint3 a);
__host__ __device__ int4 make_int4(uint4 a);
__host__ __device__ int2 make_int2(float2 a);
__host__ __device__ int3 make_int3(float3 a);
__host__ __device__ int4 make_int4(float4 a);
__host__ __device__ uint2 make_uint2(int2 a);
__host__ __device__ uint3 make_uint3(int3 a);
__host__ __device__ uint4 make_uint4(int4 a);
__host__ __device__ int3 make_int3(int2 a);
__host__ __device__ int3 make_int3(int2 a, int s);
__host__ __device__ int3 make_int3(int4 a);
__host__ __device__ int4 make_int4(int3 a);
__host__ __device__ int4 make_int4(int3 a, int w);
__host__ __device__ uint2 make_uint2(uint3 a);
__host__ __device__ uint3 make_uint3(uint2 a);
__host__ __device__ uint3 make_uint3(uint2 a, unsigned int s);
__host__ __device__ uint3 make_uint3(uint4 a);
__host__ __device__ uint4 make_uint4(uint3 a);
__host__ __device__ uint4 make_uint4(uint3 a, unsigned int w);
