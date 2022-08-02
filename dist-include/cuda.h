#ifndef CUDA_H

#define CUDA_H

/* ------- */
#define __constant__ __attribute__((constant))
#define __device__ __attribute__((device))
#define __global__ __attribute__((global))
#define __host__ __attribute__((host))
#define __shared__ __attribute__((shared))
#define __managed__ __attribute__((managed))
#define __builtin__ __attribute__((device_builtin))
#define __forceinline__ 
#define __launch_bounds__(x) 

#ifndef _PTRDIFF_T_DEFINED
typedef long int ptrdiff_t;
#define _PTRDIFF_T_DEFINED
#endif

#ifndef __cplusplus
#ifndef _WCHAR_T_DEFINED
typedef short wchar_t;
#define _WCHAR_T_DEFINED
#endif
#endif

// Appease mingw
#ifdef __need_wint_t
typedef short wint_t;
#endif

#ifndef NULL
#if defined(__cplusplus)
#define NULL 0
#else
#define NULL ((void *)0)
#endif
#endif

#ifndef size_t
typedef unsigned int size_t;
#endif

#ifndef int8_t
typedef signed char int8_t;
#endif

#ifndef int16_t
typedef signed short int16_t;
#endif

#ifndef int32_t
typedef signed int int32_t;
#endif

#ifndef uint8_t
typedef unsigned char uint8_t;
#endif

#ifndef uint16_t
typedef unsigned short uint16_t;
#endif

#ifndef uint32_t
typedef unsigned int uint32_t;
#endif

extern __device__ void __requires(bool);
extern __device__ bool __is_pow2(int);
/* ------- */

#define CUDART_PI_F             3.141592654f
#define _DEVICE_QUALIFIER extern
#define __mul24(x,y) ((x)*(y))
#define __umul24(x,y) ((x)*(y))
#define __read(p) true
#define __write(p) true
#define __other_int(p) p
#define __uniform_int(X) ((X) == __other_int(X))
#define __no_read(p) !__read(p)
#define __no_write(p) !__write(p)
#define __implies(e1, e2) (!(e1)||(e2))
#define __read_implies(p, e) __implies(__read(p), e)
#define __write_implies(p, e) __implies(__write(p), e)
#define __write_offset(p) p
#define __read_offset(p) p
#define __same_group true
#define NULL 0

#define __NOP ((void) 1)
#define  __non_temporal_loads_begin()     __NOP
#define  __non_temporal_loads_end()       __NOP
#define  __invariant(X)                   __NOP
#define  __global_invariant(X)            __NOP
#define  __function_wide_invariant(X)     __NOP
#define  __function_wide_candidate_invariant(X)     __NOP
#define  __candidate_invariant(X)         __NOP
#define  __candidate_global_invariant(X)  __NOP
#define  __ensures(X)                     __NOP
#define  __global_ensures(X)              __NOP
#define  __assert                         __requires


extern void __skip_start();
extern void __skip_end();

/* C-1 */
extern __device__ double log(double x);
extern __device__ double sqrt(double x);
extern __device__ double rsqrt(double x);
extern __device__ float tanhf(float x);

#define frexp(x, y) __NOP

extern __device__ float length(float v);
extern __device__ void __sincosf( float  x, float* sptr, float* cptr );
extern __device__ double pow(double x, double y);
extern __device__ float rsqrtf(float x);
extern __device__ float sqrtf(float x);
extern __device__ float exp(float x);
extern __device__ float expf(float x);
extern __device__ float __expf(float x);
extern __device__ float exp2f(float x);
extern __device__ float logf(float x);
extern __device__ float __logf(float x);
extern __device__ float log2f(float x);
extern __device__ float log10f(float x);
extern __device__ float log1pf(float x);
extern __device__ float fabsf(float x);
extern __device__ int __ffs(int x);
extern __device__ float abs(float x);
extern __device__ float sinf(float x);
extern __device__ float cosf(float x);
extern __device__ float tanf(float x);
extern __device__ double sin(double x);
extern __device__ double cos(double x);
extern __device__ double tan(double x);

extern __device__ float atanf(float x);

/* C-2 */
extern __device__ float __fdividef(float x, float y);
extern __device__ double round(double x);
extern __device__ double floor(double x);
extern __device__ float ceilf(float x);
extern __device__ float floorf(float x);
extern __device__ float fminf(float x, float y);

/* cuda_vectors.h */
extern __device__ float clamp(float f, float a, float b);

/* INTEGER INTRINSICS */
extern __device__ int __clz(int x);


typedef unsigned short ushort;
typedef unsigned int uint;
typedef long int int64_t;
typedef unsigned long int uint64_t;

/* See Table B-1 in CUDA Specification */
/* From vector_functions.h */

#define __MAKE_VECTOR_OPERATIONS(TYPE,NAME) \
  typedef struct {   \
    TYPE x;          \
  } NAME##1;         \
  typedef struct {   \
    TYPE x, y;       \
  } NAME##2;         \
  typedef struct {   \
    TYPE x, y, z;    \
  } NAME##3;         \
  typedef struct {   \
    TYPE x, y, z, w; \
  } NAME##4;         \
  __host__ __device__ static __inline__ NAME##1 make_##NAME##1(TYPE x) \
  { \
    return { x }; \
  } \
  __host__ __device__ static __inline__ NAME##2 make_##NAME##2(TYPE x, TYPE y) \
  { \
    return { x, y }; \
  } \
  __host__ __device__ static __inline__ NAME##2 make_##NAME##2(TYPE x) \
  { \
    return make_##NAME##2(x, x); \
  } \
  __host__ __device__ static __inline__ NAME##3 make_##NAME##3(TYPE x, TYPE y, TYPE z) \
  { \
    return { x, y, z }; \
  } \
  __host__ __device__ static __inline__ NAME##3 make_##NAME##3(TYPE x) \
  { \
    return make_##NAME##3(x, x, x); \
  } \
  __host__ __device__ static __inline__ NAME##4 make_##NAME##4(TYPE x, TYPE y, TYPE z, TYPE w) \
  { \
    return { x, y, z, w }; \
  } \
  __device__ static __inline__ NAME##4 make_##NAME##4(TYPE x) \
  { \
    return make_##NAME##4(x, x, x, x); \
  }

__MAKE_VECTOR_OPERATIONS(signed char,char)
__MAKE_VECTOR_OPERATIONS(unsigned char,uchar)
__MAKE_VECTOR_OPERATIONS(short, short)
__MAKE_VECTOR_OPERATIONS(unsigned short,ushort)
__MAKE_VECTOR_OPERATIONS(int,int)
__MAKE_VECTOR_OPERATIONS(unsigned int,uint)
__MAKE_VECTOR_OPERATIONS(long,long)
__MAKE_VECTOR_OPERATIONS(unsigned long,ulong)
__MAKE_VECTOR_OPERATIONS(long long,longlong)
__MAKE_VECTOR_OPERATIONS(unsigned long long,ulonglong)
__MAKE_VECTOR_OPERATIONS(float,float)
__MAKE_VECTOR_OPERATIONS(double,double)

#undef __MAKE_VECTOR_OPERATIONS

/* from helper_math.h */

#define __MAKE_VECTOR_FROM_SIMILAR(TYPE,ZERO) \
  __host__ __device__ static __inline__ TYPE##2 make_##TYPE##2(TYPE##3 a) \
  { \
    return make_##TYPE##2(a.x, a.y);  /* discards z */ \
  } \
  __host__ __device__ static __inline__ TYPE##3 make_##TYPE##3(TYPE##2 a) \
  { \
    return make_##TYPE##3(a.x, a.y, ZERO); \
  } \
  __host__ __device__ static __inline__ TYPE##3 make_##TYPE##3(TYPE##2 a, TYPE s) \
  { \
    return make_##TYPE##3(a.x, a.y, s); \
  } \
  __host__ __device__ static __inline__ TYPE##3 make_##TYPE##3(TYPE##4 a) \
  { \
    return make_##TYPE##3(a.x, a.y, a.z); \
  } \
  __host__ __device__ static __inline__ TYPE##4 make_##TYPE##4(TYPE##3 a) \
  { \
    return make_##TYPE##4(a.x, a.y, a.z, ZERO); \
  } \
  __host__ __device__ static __inline__ TYPE##4 make_##TYPE##4(TYPE##3 a, TYPE w) \
  { \
    return make_##TYPE##4(a.x, a.y, a.z, w); \
  }

__MAKE_VECTOR_FROM_SIMILAR(float,0.0f)
__MAKE_VECTOR_FROM_SIMILAR(int,0)
__MAKE_VECTOR_FROM_SIMILAR(uint,0)

#undef __MAKE_VECTOR_FROM_SIMILAR

#define __MAKE_CONVERT(TYPE_TO,TYPE_FROM) \
  __host__ __device__ static __inline__ TYPE_TO##2 make_##TYPE_TO##2(TYPE_FROM##2 a) \
  { \
    return make_##TYPE_TO##2(TYPE_TO(a.x), TYPE_TO(a.y)); \
  } \
  __host__ __device__ static __inline__ TYPE_TO##3 make_##TYPE_TO##3(TYPE_FROM##3 a) \
  { \
    return make_##TYPE_TO##3(TYPE_TO(a.x), TYPE_TO(a.y), TYPE_TO(a.z)); \
  } \
  __host__ __device__ static __inline__ TYPE_TO##4 make_##TYPE_TO##4(TYPE_FROM##4 a) \
  { \
    return make_##TYPE_TO##4(TYPE_TO(a.x), TYPE_TO(a.y), TYPE_TO(a.z), TYPE_TO(a.w)); \
  }

__MAKE_CONVERT(float,int)
__MAKE_CONVERT(float,uint)
__MAKE_CONVERT(int,uint)
__MAKE_CONVERT(int,float)
__MAKE_CONVERT(uint,int)

#undef __MAKE_CONVERT

inline __device__ float3 operator/(float3 b, float a) {
  return make_float3(a/b.x,a/b.y,a/b.z);
}
inline __device__ float4 operator/(float4 b, float a) {
  return make_float4(a/b.x,a/b.y,a/b.z,a/b.w);
}
inline __device__ float3 operator/(float3 a,float3 b) {
  return make_float3(a.x/b.x,a.y/b.y,a.z/b.z);
}
inline __device__ float4 operator/(float4 a,float4 b) {
  return make_float4(a.x/b.x,a.y/b.y,a.z/b.z, a.w/b.w);
}

inline __device__ float4 operator*(float4 b, float a) {
  return make_float4(a*b.x,a*b.y,a*b.z,a*b.w);
}
inline __device__ float3 operator*(float3 b, float a) {
  return make_float3(a*b.x,a*b.y,a*b.z);
}
inline __device__ float4 operator*(float a,float4 b) {
  return make_float4(a*b.x,a*b.y,a*b.z,a*b.w);
}
inline __device__ float3 operator*(float a,float3 b) {
  return make_float3(a*b.x,a*b.y,a*b.z);
}
inline __device__ float2 operator*(float a,float2 b) {
  return make_float2(a*b.x,a*b.y);
}
inline __device__ float4 operator*(float4 a,float4 b) {
  return make_float4(a.x*b.x,a.y*b.y,a.z*b.z,a.w*b.w);
}
inline __device__ float3 operator*(float3 a,float3 b) {
  return make_float3(a.x*b.x,a.y*b.y,a.z*b.z);
}

inline __device__ float4 operator+(float4 a,float4 b) {
  return make_float4(a.x+b.x,a.y+b.y,a.z+b.z,a.w+b.w);
}
inline __device__ float3 operator+(float3 a,float3 b) {
  return make_float3(a.x+b.x,a.y+b.y,a.z+b.z);
}
inline __device__ int3 operator+(int3 a,int3 b) {
  return make_int3(a.x+b.x,a.y+b.y,a.z+b.z);
}
inline __device__ float2 operator+(float2 a,float2 b) {
  return make_float2(a.x+b.x,a.y+b.y);
}

inline __device__ float4 operator-(float4 a,float4 b) {
  return make_float4(a.x-b.x,a.y-b.y,a.z-b.z,a.w-b.w);
}
inline __device__ float3 operator-(float3 a,float3 b) {
  return make_float3(a.x-b.x,a.y-b.y,a.z-b.z);
}
inline __device__ float2 operator-(float2 a,float2 b) {
  return make_float2(a.x-b.x,a.y-b.y);
}

inline __device__ void operator*=(float4 &a, float b) {
  a = make_float4(a.x * b, a.y * b, a.z * b, a.w * b);
}

inline __device__ void operator+=(float4 &a, float b) {
  a = make_float4(a.x + b, a.y + b, a.z + b, a.w + b);
}
inline __device__ void operator+=(float3 &a, float b) {
  a = make_float3(a.x + b, a.y + b, a.z + b);
}
inline __device__ void operator+=(float3 &a, float3 b) {
  a = make_float3(a.x + b.x, a.y + b.y, a.z + b.z);
}
inline __device__ void operator+=(float4 &a, float4 b) {
  a = make_float4(a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w);
}

inline __device__ void operator-=(float4 &a, float b) {
  a = make_float4(a.x - b, a.y - b, a.z - b, a.w - b);
}
inline __device__ void operator-=(float3 &a, float b) {
  a = make_float3(a.x - b, a.y - b, a.z - b);
}
inline __device__ void operator-=(float3 &a, float3 b) {
  a = make_float3(a.x - b.x, a.y - b.y, a.z - b.z);
}
inline __device__ void operator-=(float4 &a, float4 b) {
  a = make_float4(a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w);
}

inline __device__ void operator*=(float4 &a, float4 b) {
  a = make_float4(a.x * b.x, a.y * b.y, a.z * b.z, a.w * b.w);
}

struct dim3 {
  unsigned int x, y, z;
  __host__ __device__ dim3(
    unsigned int x,
    unsigned int y = 1,
    unsigned int z = 1
  ) : x(x), y(y), z(z) {}
};

struct __attribute__((device_builtin)) dim4 {
  unsigned int x, y, z, w;

__host__ __device__ dim4(
    unsigned int x,
    unsigned int y = 1,
    unsigned int z = 1,
    unsigned int w = 1
) : x(x), y(y), z(z), w(w) {}
};

//typedef __attribute__((device_builtin)) struct dim4 dim4;

extern __device__ float length(float1 v);
extern __device__ float length(float2 v);
extern __device__ float length(float3 v);
extern __device__ float length(float4 v);

extern __device__ float dot(float  a, float  b);
extern __device__ float dot(float1 a, float1 b);
extern __device__ float dot(float2 a, float2 b);
extern __device__ float dot(float3 a, float3 b);
extern __device__ float dot(float4 a, float4 b);

namespace std {
template <class T> const T& max (const T& a, const T& b) {
  return (a<b)?b:a;
}
template <class T> const T& min (const T& a, const T& b) {
  return (a<b)?a:b;
}
}

extern __host__ __device__ float  max(float  a, float  b);
extern __device__ float1 max(float1 a, float1 b);
extern __device__ float2 max(float2 a, float2 b);
extern __device__ float3 max(float3 a, float3 b);
extern __device__ float4 max(float4 a, float4 b);

extern __host__ __device__ float  min(float  a, float  b);
extern __device__ float1 min(float1 a, float1 b);
extern __device__ float2 min(float2 a, float2 b);
extern __device__ float3 min(float3 a, float3 b);
extern __device__ float4 min(float4 a, float4 b);

extern __device__ float  lerp(float a, float b, float w);
extern __device__ float1 lerp(float1 a, float1 b, float1 w);
extern __device__ float2 lerp(float2 a, float2 b, float2 w);
extern __device__ float3 lerp(float3 a, float3 b, float3 w);
extern __device__ float4 lerp(float4 a, float4 b, float4 w);

extern __device__ float1 lerp(float1 a, float1 b, float w);
extern __device__ float2 lerp(float2 a, float2 b, float w);
extern __device__ float3 lerp(float3 a, float3 b, float w);
extern __device__ float4 lerp(float4 a, float4 b, float w);

extern __device__ float3 cross(float3 a, float3 b);

extern __device__ float fminf ( float  x, float  y );
extern __device__ float3 fminf ( float3  x, float3  y );
extern __device__ float fmaxf ( float  x, float  y );
extern __device__ float3 fmaxf ( float3  x, float3  y );

extern __device__ float fabs(float v);
extern __device__ float2 fabs(float2 v);
extern __device__ float3 fabs(float3 v);
extern __device__ float4 fabs(float4 v);

extern __device__ float  saturate(float x);
extern __device__ float1 saturate(float1 x);
extern __device__ float2 saturate(float2 x);
extern __device__ float3 saturate(float3 x);
extern __device__ float4 saturate(float4 x);

extern __device__ float normalize(float v);
extern __device__ float2 normalize(float2 v);
extern __device__ float3 normalize(float3 v);
extern __device__ float4 normalize(float4 v);

#define __saturatef saturate

uint3  extern const threadIdx;
uint3 extern const blockIdx;
dim3 extern const blockDim;
dim3 extern const gridDim;
int extern const warpSize;

extern __device__ void __syncthreads(void);
extern __device__ int __syncthreads_count(int predicate);
extern __device__ int __syncthreads_and(int predicate);
extern __device__ int __syncthreads_or(int predicate);
extern __device__ void __syncwarp(unsigned mask=0xffffffff);

extern __device__ int atomicInc(int * address, int val);
extern __device__ unsigned int atomicInc(unsigned int * address, int val);

extern __device__ int atomicDec(int * address, int val);
extern __device__ unsigned int atomicDec(unsigned int * address, int val);

extern __device__ int atomicCAS(int * address, int val, int val2);
extern __device__ int atomicAnd(int * address, int val);
extern __device__ int atomicOr(int * address, int val);
extern __device__ int atomicXor(int * address, int val);
extern __device__ int atomicMin(int * address, int val);
extern __device__ int atomicMax(int * address, int val);
extern __device__ int atomicExch(int * address, int val);
extern __device__ int atomicSub(int * address, int val);
extern __device__ int atomicAdd(int * address, int val);
extern __device__ int atomicAdd(float * address, float val);
extern __device__ double atomicAdd(double* address, double val);
extern __device__ unsigned int atomicAdd(unsigned int * address, int val);
extern __device__ long long atomicAdd(long long* address, int val);
extern __device__ unsigned long long atomicAdd(unsigned long long* address, int val);
extern __device__ int __shfl_sync(unsigned mask, int val, int src_line, int width=warpSize);
extern __device__ int __shfl_down_sync(unsigned mask, int var, unsigned detla, 
                     int width=warpSize);
extern __device__ int __ballot_sync(unsigned mask, int predicate);

enum enumcudaError {};

typedef enumcudaError cudaError_t;
enum cudaFuncCache {
cudaFuncCachePreferNone = 0,
cudaFuncCachePreferShared = 1,
cudaFuncCachePreferL1 = 2,
cudaFuncCachePreferEqual = 3,
};

enum cudaDeviceAttr {
cudaDevAttrMaxThreadsPerBlock = 1,
cudaDevAttrMaxBlockDimX = 2,
cudaDevAttrMaxBlockDimY = 3,
cudaDevAttrMaxBlockDimZ = 4,
cudaDevAttrMaxGridDimX = 5,
cudaDevAttrMaxGridDimY = 6,
cudaDevAttrMaxGridDimZ = 7,
cudaDevAttrMaxSharedMemoryPerBlock = 8,
cudaDevAttrTotalConstantMemory = 9,
cudaDevAttrWarpSize = 10,
cudaDevAttrMaxPitch = 11,
cudaDevAttrMaxRegistersPerBlock = 12,
cudaDevAttrClockRate = 13,
cudaDevAttrTextureAlignment = 14,
cudaDevAttrGpuOverlap = 15,
cudaDevAttrMultiProcessorCount = 16,
cudaDevAttrKernelExecTimeout = 17,
cudaDevAttrIntegrated = 18,
cudaDevAttrCanMapHostMemory = 19,
cudaDevAttrComputeMode = 20,
cudaDevAttrMaxTexture1DWidth = 21,
cudaDevAttrMaxTexture2DWidth = 22,
cudaDevAttrMaxTexture2DHeight = 23,
cudaDevAttrMaxTexture3DWidth = 24,
cudaDevAttrMaxTexture3DHeight = 25,
cudaDevAttrMaxTexture3DDepth = 26,
cudaDevAttrMaxTexture2DLayeredWidth = 27,
cudaDevAttrMaxTexture2DLayeredHeight = 28,
cudaDevAttrMaxTexture2DLayeredLayers = 29,
cudaDevAttrSurfaceAlignment = 30,
cudaDevAttrConcurrentKernels = 31,
cudaDevAttrEccEnabled = 32,
cudaDevAttrPciBusId = 33,
cudaDevAttrPciDeviceId = 34,
cudaDevAttrTccDriver = 35,
cudaDevAttrMemoryClockRate = 36,
cudaDevAttrGlobalMemoryBusWidth = 37,
cudaDevAttrL2CacheSize = 38,
cudaDevAttrMaxThreadsPerMultiProcessor = 39,
cudaDevAttrAsyncEngineCount = 40,
cudaDevAttrUnifiedAddressing = 41,
cudaDevAttrMaxTexture1DLayeredWidth = 42,
cudaDevAttrMaxTexture1DLayeredLayers = 43,
cudaDevAttrMaxTexture2DGatherWidth = 45,
cudaDevAttrMaxTexture2DGatherHeight = 46,
cudaDevAttrMaxTexture3DWidthAlt = 47,
cudaDevAttrMaxTexture3DHeightAlt = 48,
cudaDevAttrMaxTexture3DDepthAlt = 49,
cudaDevAttrPciDomainId = 50,
cudaDevAttrTexturePitchAlignment = 51,
cudaDevAttrMaxTextureCubemapWidth = 52,
cudaDevAttrMaxTextureCubemapLayeredWidth = 53,
cudaDevAttrMaxTextureCubemapLayeredLayers = 54,
cudaDevAttrMaxSurface1DWidth = 55,
cudaDevAttrMaxSurface2DWidth = 56,
cudaDevAttrMaxSurface2DHeight = 57,
cudaDevAttrMaxSurface3DWidth = 58,
cudaDevAttrMaxSurface3DHeight = 59,
cudaDevAttrMaxSurface3DDepth = 60,
cudaDevAttrMaxSurface1DLayeredWidth = 61,
cudaDevAttrMaxSurface1DLayeredLayers = 62,
cudaDevAttrMaxSurface2DLayeredWidth = 63,
cudaDevAttrMaxSurface2DLayeredHeight = 64,
cudaDevAttrMaxSurface2DLayeredLayers = 65,
cudaDevAttrMaxSurfaceCubemapWidth = 66,
cudaDevAttrMaxSurfaceCubemapLayeredWidth = 67,
cudaDevAttrMaxSurfaceCubemapLayeredLayers = 68,
cudaDevAttrMaxTexture1DLinearWidth = 69,
cudaDevAttrMaxTexture2DLinearWidth = 70,
cudaDevAttrMaxTexture2DLinearHeight = 71,
cudaDevAttrMaxTexture2DLinearPitch = 72,
cudaDevAttrMaxTexture2DMipmappedWidth = 73,
cudaDevAttrMaxTexture2DMipmappedHeight = 74,
cudaDevAttrComputeCapabilityMajor = 75,
cudaDevAttrComputeCapabilityMinor = 76,
cudaDevAttrMaxTexture1DMipmappedWidth = 77,
cudaDevAttrStreamPrioritiesSupported = 78,
cudaDevAttrGlobalL1CacheSupported = 79,
cudaDevAttrLocalL1CacheSupported = 80,
cudaDevAttrMaxSharedMemoryPerMultiprocessor = 81,
cudaDevAttrMaxRegistersPerMultiprocessor = 82,
cudaDevAttrManagedMemory = 83,
cudaDevAttrIsMultiGpuBoard = 84,
cudaDevAttrMultiGpuBoardGroupID = 85,
cudaDevAttrHostNativeAtomicSupported = 86,
cudaDevAttrSingleToDoublePrecisionPerfRatio = 87,
cudaDevAttrPageableMemoryAccess = 88,
cudaDevAttrConcurrentManagedAccess = 89,
cudaDevAttrComputePreemptionSupported = 90,
cudaDevAttrCanUseHostPointerForRegisteredMem = 91,
cudaDevAttrReserved92 = 92,
cudaDevAttrReserved93 = 93,
cudaDevAttrReserved94 = 94,
cudaDevAttrCooperativeLaunch = 95,
cudaDevAttrCooperativeMultiDeviceLaunch = 96,
cudaDevAttrMaxSharedMemoryPerBlockOptin = 97,
cudaDevAttrCanFlushRemoteWrites = 98,
cudaDevAttrHostRegisterSupported = 99,
cudaDevAttrPageableMemoryAccessUsesHostPageTables = 100,
cudaDevAttrDirectManagedMemAccessFromHost = 101,
cudaDevAttrMaxBlocksPerMultiprocessor = 106,
cudaDevAttrMaxPersistingL2CacheSize = 108,
cudaDevAttrMaxAccessPolicyWindowSize = 109,
cudaDevAttrReservedSharedMemoryPerBlock = 111,
cudaDevAttrSparseCudaArraySupported = 112,
cudaDevAttrHostRegisterReadOnlySupported = 113,
cudaDevAttrTimelineSemaphoreInteropSupported = 114,
cudaDevAttrMaxTimelineSemaphoreInteropSupported = 114,
cudaDevAttrMemoryPoolsSupported = 115,
cudaDevAttrGPUDirectRDMASupported = 116,
cudaDevAttrGPUDirectRDMAFlushWritesOptions = 117,
cudaDevAttrGPUDirectRDMAWritesOrdering = 118,
cudaDevAttrMemoryPoolSupportedHandleTypes = 119,
cudaDevAttrDeferredMappingCudaArraySupported = 121,
cudaDevAttrMax
};

template <class T>
extern __host__ cudaError_t cudaFuncSetCacheConfig (T* func, cudaFuncCache cacheConfig);

extern __host__ cudaError_t cudaFuncSetCacheConfig (const void* func, cudaFuncCache cacheConfig);

extern __host__  __device__ cudaError_t cudaDeviceGetAttribute ( int* value, cudaDeviceAttr attr, int  device );

extern __host__ __device__ cudaError_t cudaGetLastError (void); 
extern __host__ __device__ const char* cudaGetErrorName (cudaError_t error);
extern __host__ __device__ const char* cudaGetErrorString (cudaError_t error);
extern cudaError_t cudaSuccess;

extern cudaError_t cudaMalloc( void** devPtr, size_t size );
extern cudaError_t cudaMalloc( float** devPtr, size_t size );
extern cudaError_t cudaMalloc( int** devPtr, size_t size );
extern __host__ __device__ cudaError_t cudaFree ( void* devPtr );
enum cudaMemcpyKind {
    cudaMemcpyHostToHost = 0,
    cudaMemcpyHostToDevice = 1,
    cudaMemcpyDeviceToHost = 2,
    cudaMemcpyDeviceToDevice = 3,
    cudaMemcpyDefault = 4
};
extern cudaError_t cudaMemcpy (void* dst, const void* src, size_t count, cudaMemcpyKind kind);
extern cudaError_t cudaDeviceReset (void);
extern cudaError_t cudaDeviceSynchronize (void);
extern __host__ __device__ cudaError_t cudaGetDevice ( int* device );

typedef struct cudaStream *cudaStream_t;
template <class T> __host__ cudaError_t cudaLaunchKernel( const T* func, dim3 gridDim, dim3 blockDim, void** args, size_t sharedMem = 0, cudaStream_t stream = 0 );
__host__ int cudaConfigureCall(dim3 gridSize, dim3 blockSize, size_t sharedSize = 0,
                      cudaStream_t stream = 0);

struct cudaExtent { size_t depth; size_t height; size_t width;};
typedef struct cudaExtent cudaExtent;

struct cudaPitched {size_t  pitch; void* ptr; size_t  xsize; size_t  ysize;};
typedef struct cudaPitched cudaPitched;
typedef cudaPitched* cudaPitchedPtr;
extern __host__ cudaError_t cudaMemset (void* devPtr, int  value, size_t count);
extern __host__  __device__ cudaError_t cudaMemcpy2DAsync ( void* dst, size_t dpitch, const void* src, size_t spitch, size_t width, size_t height, cudaMemcpyKind kind, cudaStream_t stream = 0 );
extern __host__  __device__ cudaError_t cudaMemset3DAsync ( cudaPitchedPtr pitchedDevPtr, int  value, cudaExtent extent, cudaStream_t stream = 0 );
extern __host__  __device__ cudaError_t cudaMemsetAsync ( void* devPtr, int  value, size_t count, cudaStream_t stream = 0 );
__device__ void printf(const char*);
__device__ void printf(const char*, int, double);

#endif /* CUDA_H */
