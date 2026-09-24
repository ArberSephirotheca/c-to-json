#ifndef CUDA_H

#define CUDA_H
#ifndef __CUDACC__
#define __CUDACC__ 1
#endif
#ifndef __NVCC__
#define __NVCC__ 1
#endif
#define CUDART_VERSION 11000
#define UINT_MAX 4294967295u
#define INT_MAX 2147483647
#define INT_MIN (-2147483647 - 1)
#define LONG_MAX 9223372036854775807L
#define ULONG_MAX 18446744073709551615UL
#define CHAR_BIT 8

/* ------- */
#define __constant__ __attribute__((constant))
#define __device__ __attribute__((device))
#define __global__ __attribute__((global))
#define __host__ __attribute__((host))
#define __shared__ __attribute__((shared))
/* Real CUDA's __managed__ declares unified memory accessible from
 * both host and device. Clang doesn't accept `managed` in the GNU
 * __attribute__ form (-Wignored-attributes) and has no equivalent
 * GNU/[[clang::]] spelling we can reach from a header. The next-best
 * approximation for AST analysis is `__device__`: device code can
 * read/write the variable, and clang permits host-side references
 * to __device__ vars without an error in non-RDC mode (they'd resolve
 * to a runtime symbol). Good enough — we don't simulate the unified
 * memory semantics, only need both sides to parse. */
#define __managed__ __device__
#define __builtin__ __attribute__((device_builtin))
#define __forceinline__ 
#define __launch_bounds__(...)

#ifndef _PTRDIFF_T_DEFINED
typedef long int ptrdiff_t;
#define _PTRDIFF_T_DEFINED
#endif

namespace std {
  typedef ::ptrdiff_t ptrdiff_t;
}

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
typedef unsigned long size_t;
namespace std {
typedef unsigned long size_t;
}
#endif

#ifndef _SSIZE_T_DEFINED
typedef long ssize_t;
#define _SSIZE_T_DEFINED
#endif

#include "stdlib.h"
#include "stdio.h"
#include "string.h"
#include "cstdlib"
#include "time.h"
#include "cmath"
#include "iostream"
#include "chrono"

#ifndef int8_t
typedef signed char int8_t;
namespace std {
  typedef signed char int8_t;
}
#endif

#ifndef int16_t
typedef signed short int16_t;
namespace std {
  typedef signed short int16_t;
}
#endif

#ifndef int32_t
typedef signed int int32_t;
namespace std {
typedef signed int int32_t;
}
#endif

#ifndef int64_t
typedef signed long int int64_t;
namespace std {
typedef signed long int int64_t;
}
#endif

#ifndef uint8_t
typedef unsigned char uint8_t;
namespace std {
typedef unsigned char uint8_t;
}
#endif

#ifndef uint16_t
typedef unsigned short uint16_t;
namespace std {
typedef unsigned short uint16_t;
}
#endif

#ifndef uint32_t
typedef unsigned int uint32_t;
namespace std {
  typedef unsigned int uint32_t;
}
#endif

#ifndef uint64_t
typedef long unsigned int uint64_t;
namespace std {
typedef long unsigned int uint64_t;
}
#endif

namespace std {
template< class T >
struct make_unsigned;
}

__host__ __device__ void __requires(bool);
__host__ __device__ bool __other_int(int);
__host__ __device__ bool __is_thread_unif(int);
__host__ __device__ bool __is_thread_distinct(int);
__device__ bool __is_pow2(int);
/* ------- */

#define __assume(x) __requires(x)
#define CUDART_PI_F             3.141592654f
#define _DEVICE_QUALIFIER extern
#define __mul24(x,y) ((x)*(y))
#define __umul24(x,y) ((x)*(y))
#define __read(p) true
#define __write(p) true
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
#define __align__(N) __attribute__((aligned(N)))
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
#ifndef assert
__host__ __device__ void assert(int x);
#endif

/* C-1 */
__device__ float atan(float x);
__device__ double atan(double x);
__device__ int __float_as_int(float  x); 
__host__ __device__ double log(double x);
__host__ __device__ double sqrt(double x);
extern __device__ float tanhf(float x);
__device__ double __longlong_as_double ( long long int x );
__device__ long long int __double_as_longlong ( double  x );
__device__ float fmaf ( float  x, float  y, float  z );
__device__ double asin ( double x );
__device__ float __fmul_rn ( float  x, float  y );
__host__ __device__ double tanh ( double  x );
__device__ __host__ float __sinf ( float  x );
__host__ __device__ float sinf(float);
__device__ float __cosf ( float  x );
__device__ unsigned int __umulhi ( unsigned int  x, unsigned int  y );
__device__ unsigned long long int __umul64hi ( unsigned long long int  x, unsigned long long int  y );
__host__ __device__ float erff ( float  x );
__device__ double atan2 ( double  y, double  x );
__device__ void sincos ( double  x, double* sptr, double* cptr );
__host__ __device__ float atan2f ( float  y, float  x );
__host__ __device__ float powf ( float  x, float  y );
__host__ __device__ double acos ( double  x );
__device__ float __fsqrt_rn ( float  x );
/* Functions that store through a pointer parameter carry a body rather
 * than a bare declaration, so that the store is visible to an analysis
 * walking this AST. A declaration alone hides it, and the value written
 * is left as an uninitialised local because it is the location that is
 * being modelled, not the arithmetic: pinning it to the argument would
 * claim sptr[0] == x, which is false. */
__host__ __device__ void __sincosf( float  x, float* sptr, float* cptr ) {
  float s, c;
  sptr[0] = s;
  cptr[0] = c;
}
__host__ __device__ void sincosf( float  x, float* sptr, float* cptr ) {
  float s, c;
  sptr[0] = s;
  cptr[0] = c;
}
__host__ __device__ double pow(double x, double y);
extern __host__ __device__ float rsqrtf(float x);
extern __host__ __device__ double rsqrt(double x);
extern __host__ __device__ float sqrtf(float x);
__host__ __device__ float exp(float x);
__host__ __device__ double exp(double x);
__host__ __device__ double exp2(double x);
__host__ __device__ double log2(double x);
__host__ __device__ double log10(double x);
__host__ __device__ double log1p(double x);
__host__ __device__ float powf(float base, float e);
extern __host__ __device__ float expf(float x);
extern __device__ float __expf(float x);
extern __host__ __device__ float exp2f(float x);
extern __host__ __device__ float logf(float x);
extern __device__ float __logf(float x);
extern __host__ __device__ float log2f(float x);
extern __host__ __device__ float log10f(float x);
extern __host__ __device__ float log1pf(float x);
__device__ __host__ float fabsf(float x);
extern __device__ int __ffs(int x);
extern __device__ float abs(float x);
extern __device__ float tanf(float x);
__host__ __device__ double sin(double x);
__host__ __device__ double cos(double x);
__host__ __device__ float cosf(float);
__host__ __device__ double ceil ( double  x );

extern __host__ __device__ float atanf(float x);

/* C-2 */
extern __device__ float __fdividef(float x, float y);
extern __device__ float fdividef(float x, float y);
extern __device__ float __fdiv_rn(float x, float y);
extern __device__ float __fdiv_rd(float x, float y);
extern __device__ float __fdiv_ru(float x, float y);
extern __device__ float __fdiv_rz(float x, float y);
extern __device__ double __ddiv_rn(double x, double y);
extern __device__ double __ddiv_rd(double x, double y);
extern __device__ double __ddiv_ru(double x, double y);
extern __device__ double __ddiv_rz(double x, double y);
extern __device__ float __frcp_rn(float x);
extern __device__ float __frcp_rd(float x);
extern __device__ float __frcp_ru(float x);
extern __device__ float __frcp_rz(float x);
extern __device__ double __drcp_rn(double x);
extern __device__ double __drcp_rd(double x);
extern __device__ double __drcp_ru(double x);
extern __device__ double __drcp_rz(double x);
extern __device__ float __frsqrt_rn(float x);
extern __device__ double __dsqrt_rn(double x);
extern __device__ double __dsqrt_rd(double x);
extern __device__ double __dsqrt_ru(double x);
extern __device__ double __dsqrt_rz(double x);
extern __device__ float __fsqrt_rn(float x);
extern __device__ float __fsqrt_rd(float x);
extern __device__ float __fsqrt_ru(float x);
extern __device__ float __fsqrt_rz(float x);
extern __device__ float __fmul_rn(float x, float y);
extern __device__ float __fmul_rd(float x, float y);
extern __device__ float __fmul_ru(float x, float y);
extern __device__ float __fmul_rz(float x, float y);
extern __device__ float __fadd_rn(float x, float y);
extern __device__ float __fadd_rd(float x, float y);
extern __device__ float __fadd_ru(float x, float y);
extern __device__ float __fadd_rz(float x, float y);
extern __device__ float __fsub_rn(float x, float y);
extern __device__ float __fsub_rd(float x, float y);
extern __device__ float __fsub_ru(float x, float y);
extern __device__ float __fsub_rz(float x, float y);
extern __device__ double __dmul_rn(double x, double y);
extern __device__ double __dadd_rn(double x, double y);
extern __device__ double __dsub_rn(double x, double y);
extern __device__ float __fmaf_rn(float x, float y, float z);
extern __device__ float __fmaf_rd(float x, float y, float z);
extern __device__ float __fmaf_ru(float x, float y, float z);
extern __device__ float __fmaf_rz(float x, float y, float z);
extern __device__ double __fma_rn(double x, double y, double z);
extern __device__ double __fma_rd(double x, double y, double z);
extern __device__ double __fma_ru(double x, double y, double z);
extern __device__ double __fma_rz(double x, double y, double z);
extern __host__ __device__ double round(double x);
extern __host__ __device__ float roundf(float x);
extern __host__ __device__ double floor(double x);
extern __host__ __device__ float ceilf(float x);
extern __host__ __device__ float floorf(float x);
extern __host__ __device__ float fminf(float x, float y);
extern __host__ __device__ float hypotf(float x, float y);
extern __host__ __device__ double hypot(double x, double y);
extern __host__ __device__ float expm1f(float x);
extern __host__ __device__ double expm1(double x);
extern __host__ __device__ float acosf(float x);
extern __host__ __device__ float asinf(float x);
extern __host__ __device__ long lroundf(float x);
extern __host__ __device__ long lround(double x);
__host__ __device__ float frexpf(float x, int *exp) {
  float mantissa;
  int e;
  exp[0] = e;
  return mantissa;
}
extern __host__ __device__ double frexp(double x, int *exp);
extern __host__ __device__ float sinpif(float x);
extern __host__ __device__ double sinpi(double x);
extern __host__ __device__ float cospif(float x);
extern __host__ __device__ double cospi(double x);
extern __host__ __device__ float rintf(float x);
extern __host__ __device__ double rint(double x);
extern __host__ __device__ float truncf(float x);
extern __host__ __device__ double trunc(double x);
extern __host__ __device__ float nearbyintf(float x);
extern __host__ __device__ double nearbyint(double x);
extern __host__ __device__ int isinf(double x);
extern __host__ __device__ int isinf(float x);
extern __host__ __device__ int isnan(double x);
extern __host__ __device__ int isnan(float x);
extern __host__ __device__ int signbit(double x);
extern __host__ __device__ int signbit(float x);
extern __host__ __device__ double fmin(double x, double y);
extern __host__ __device__ float fmin(float x, float y);
extern __host__ __device__ double fmax(double x, double y);
extern __host__ __device__ float fmax(float x, float y);
extern __host__ __device__ double fmax(double x, float y);
extern __host__ __device__ double fmax(float x, double y);
extern __host__ __device__ double fmin(double x, float y);
extern __host__ __device__ double fmin(float x, double y);
extern __host__ __device__ long double sqrtl(long double x);
extern __host__ __device__ double lgamma(double x);
extern __host__ __device__ float lgammaf(float x);
/* GNU reentrant variants used by sss-cuda/gwish.cpp; not __device__. */
extern double lgamma_r(double x, int *signp);
extern float lgammaf_r(float x, int *signp);
extern __host__ __device__ float cbrtf(float x);
extern __host__ __device__ double cbrt(double x);
extern __host__ __device__ float erfcf(float x);
extern __host__ __device__ double erfc(double x);
extern __host__ __device__ double erf(double x);
extern __host__ __device__ float ldexpf(float x, int exp);
extern __host__ __device__ double ldexp(double x, int exp);
extern __host__ __device__ float fmodf(float x, float y);
extern __host__ __device__ double fmod(double x, double y);
extern __host__ __device__ float remainderf(float x, float y);
extern __host__ __device__ double remainder(double x, double y);

__device__ int __double2int_rd(double x);
__device__ int __double2int_ru(double x);
__device__ int __double2int_rn(double x);
__device__ int __double2int_rz(double x);
__device__ int __float2int_rd(float x);
__device__ int __float2int_ru(float x);
__device__ int __float2int_rn(float x);
__device__ int __float2int_rz(float x);
__device__ float __int2float_rd(int x);
__device__ float __int2float_ru(int x);
__device__ float __int2float_rn(int x);
__device__ float __int2float_rz(int x);
__device__ float __ll2float_rd(long long x);
__device__ float __ll2float_ru(long long x);
__device__ float __ll2float_rn(long long x);
__device__ float __ll2float_rz(long long x);
__device__ float __ull2float_rd(unsigned long long x);
__device__ float __ull2float_ru(unsigned long long x);
__device__ float __ull2float_rn(unsigned long long x);
__device__ float __ull2float_rz(unsigned long long x);
__device__ float __uint2float_rd(unsigned int x);
__device__ float __uint2float_ru(unsigned int x);
__device__ float __uint2float_rn(unsigned int x);
__device__ float __uint2float_rz(unsigned int x);
__device__ double __int2double_rn(int x);
__device__ double __uint2double_rn(unsigned int x);
__device__ double __ll2double_rn(long long x);
__device__ double __ll2double_rd(long long x);
__device__ double __ll2double_ru(long long x);
__device__ double __ll2double_rz(long long x);
__device__ double __ull2double_rn(unsigned long long x);
__device__ double __ull2double_rd(unsigned long long x);
__device__ double __ull2double_ru(unsigned long long x);
__device__ double __ull2double_rz(unsigned long long x);
__device__ double __uint_as_double(unsigned int x);
__device__ unsigned int __double_as_uint(double x);
__device__ unsigned int __float2uint_rd(float x);
__device__ unsigned int __float2uint_ru(float x);
__device__ unsigned int __float2uint_rn(float x);
__device__ unsigned int __float2uint_rz(float x);
__device__ long long __float2ll_rd(float x);
__device__ long long __float2ll_ru(float x);
__device__ long long __float2ll_rn(float x);
__device__ long long __float2ll_rz(float x);
__device__ unsigned long long __double2ull_rd(double x);
__device__ unsigned long long __double2ull_ru(double x);
__device__ unsigned long long __double2ull_rn(double x);
__device__ unsigned long long __double2ull_rz(double x);
__device__ unsigned long long __float2ull_rd(float x);
__device__ unsigned long long __float2ull_ru(float x);
__device__ unsigned long long __float2ull_rn(float x);
__device__ unsigned long long __float2ull_rz(float x);
extern __host__ __device__ long double cbrtl(long double x);
extern __host__ __device__ long double fabsl(long double x);
extern __host__ __device__ long double powl(long double x, long double y);
extern __host__ __device__ long double sinl(long double x);
extern __host__ __device__ long double cosl(long double x);
__device__ unsigned int __double2uint_rd(double x);
__device__ unsigned int __double2uint_ru(double x);
__device__ unsigned int __double2uint_rn(double x);
__device__ unsigned int __double2uint_rz(double x);
__device__ long long __double2ll_rd(double x);
__device__ long long __double2ll_ru(double x);
__device__ long long __double2ll_rn(double x);
__device__ long long __double2ll_rz(double x);

__device__ unsigned int __vabsdiffs2(unsigned int a, unsigned int b);
__device__ unsigned int __vabsdiffs4(unsigned int a, unsigned int b);
__device__ unsigned int __vabsdiffu2(unsigned int a, unsigned int b);
__device__ unsigned int __vabsdiffu4(unsigned int a, unsigned int b);
__device__ unsigned int __vabsss2(unsigned int a);
__device__ unsigned int __vabsss4(unsigned int a);
__device__ unsigned int __vaddss2(unsigned int a, unsigned int b);
__device__ unsigned int __vaddss4(unsigned int a, unsigned int b);
__device__ unsigned int __vsubss2(unsigned int a, unsigned int b);
__device__ unsigned int __vsubss4(unsigned int a, unsigned int b);
__device__ unsigned int __vaddus2(unsigned int a, unsigned int b);
__device__ unsigned int __vaddus4(unsigned int a, unsigned int b);
__device__ unsigned int __vsubus2(unsigned int a, unsigned int b);
__device__ unsigned int __vsubus4(unsigned int a, unsigned int b);
__device__ unsigned int __vavgs2(unsigned int a, unsigned int b);
__device__ unsigned int __vavgs4(unsigned int a, unsigned int b);
__device__ unsigned int __vavgu2(unsigned int a, unsigned int b);
__device__ unsigned int __vavgu4(unsigned int a, unsigned int b);
__device__ unsigned int __vminu2(unsigned int a, unsigned int b);
__device__ unsigned int __vminu4(unsigned int a, unsigned int b);
__device__ unsigned int __vmaxu2(unsigned int a, unsigned int b);
__device__ unsigned int __vmaxu4(unsigned int a, unsigned int b);
__device__ unsigned int __vcmpeq2(unsigned int a, unsigned int b);
__device__ unsigned int __vcmpeq4(unsigned int a, unsigned int b);
__device__ unsigned int __vcmpne2(unsigned int a, unsigned int b);
__device__ unsigned int __vcmpne4(unsigned int a, unsigned int b);
__device__ unsigned int __vcmpgts2(unsigned int a, unsigned int b);
__device__ unsigned int __vcmplts2(unsigned int a, unsigned int b);
__device__ unsigned int __vcmpges2(unsigned int a, unsigned int b);
__device__ unsigned int __vcmples2(unsigned int a, unsigned int b);
__device__ unsigned int __vcmpgtu2(unsigned int a, unsigned int b);
__device__ unsigned int __vcmpltu2(unsigned int a, unsigned int b);
__device__ unsigned int __vcmpgeu2(unsigned int a, unsigned int b);
__device__ unsigned int __vcmpleu2(unsigned int a, unsigned int b);
__device__ unsigned int __vsetgts2(unsigned int a, unsigned int b);
__device__ unsigned int __vsetlts2(unsigned int a, unsigned int b);
__device__ unsigned int __vsetges2(unsigned int a, unsigned int b);
__device__ unsigned int __vsetles2(unsigned int a, unsigned int b);
__device__ unsigned int __vcmpges4(unsigned int a, unsigned int b);
__device__ unsigned int __vcmples4(unsigned int a, unsigned int b);
__device__ unsigned int __vcmpgts4(unsigned int a, unsigned int b);
__device__ unsigned int __vcmplts4(unsigned int a, unsigned int b);
__device__ unsigned int __vcmpgeu4(unsigned int a, unsigned int b);
__device__ unsigned int __vcmpleu4(unsigned int a, unsigned int b);
__device__ unsigned int __vcmpgtu4(unsigned int a, unsigned int b);
__device__ unsigned int __vcmpltu4(unsigned int a, unsigned int b);
__device__ unsigned int __vsetges4(unsigned int a, unsigned int b);
__device__ unsigned int __vsetles4(unsigned int a, unsigned int b);
__device__ unsigned int __vsetgts4(unsigned int a, unsigned int b);
__device__ unsigned int __vsetlts4(unsigned int a, unsigned int b);
__device__ unsigned int __vseteq2(unsigned int a, unsigned int b);
__device__ unsigned int __vseteq4(unsigned int a, unsigned int b);
__device__ unsigned int __vsetne2(unsigned int a, unsigned int b);
__device__ unsigned int __vsetne4(unsigned int a, unsigned int b);
__device__ unsigned int __vsadu2(unsigned int a, unsigned int b);
__device__ unsigned int __vsadu4(unsigned int a, unsigned int b);
__device__ unsigned int __viaddmax_s16x2(unsigned int a, unsigned int b, unsigned int c);
__device__ unsigned int __viaddmax_s16x2_relu(unsigned int a, unsigned int b, unsigned int c);
__device__ unsigned int __viaddmax_u16x2(unsigned int a, unsigned int b, unsigned int c);
__device__ unsigned int __viaddmin_s16x2(unsigned int a, unsigned int b, unsigned int c);
__device__ unsigned int __viaddmin_u16x2(unsigned int a, unsigned int b, unsigned int c);
__device__ unsigned int __vimax3_s16x2(unsigned int a, unsigned int b, unsigned int c);
__device__ unsigned int __vimax3_u16x2(unsigned int a, unsigned int b, unsigned int c);
__device__ unsigned int __vimin3_s16x2(unsigned int a, unsigned int b, unsigned int c);
__device__ unsigned int __vimin3_u16x2(unsigned int a, unsigned int b, unsigned int c);
__device__ int __viaddmax_s32(int a, int b, int c);
__device__ unsigned int __viaddmax_u32(unsigned int a, unsigned int b, unsigned int c);
__device__ int __viaddmin_s32(int a, int b, int c);
__device__ unsigned int __viaddmin_u32(unsigned int a, unsigned int b, unsigned int c);
__device__ int __vimax3_s32(int a, int b, int c);
__device__ unsigned int __vimax3_u32(unsigned int a, unsigned int b, unsigned int c);
__device__ int __vimin3_s32(int a, int b, int c);
__device__ unsigned int __vimin3_u32(unsigned int a, unsigned int b, unsigned int c);
__device__ int __viaddmax_s32_relu(int a, int b, int c);
__device__ int __viaddmin_s32_relu(int a, int b, int c);
__device__ unsigned int __viaddmin_s16x2_relu(unsigned int a, unsigned int b, unsigned int c);
__device__ unsigned int __viaddmax_s16x2_relu_(unsigned int a, unsigned int b, unsigned int c);
__device__ int __vimax_s32_relu(int a, int b);
__device__ int __vimin_s32_relu(int a, int b);
__device__ unsigned int __vibmax_s32(int a, int b, bool *p) {
  unsigned int r;
  bool flag;
  p[0] = flag;
  return r;
}
__device__ unsigned int __vibmin_s32(int a, int b, bool *p) {
  unsigned int r;
  bool flag;
  p[0] = flag;
  return r;
}
__device__ unsigned int __vibmax_u32(unsigned int a, unsigned int b, bool *p) {
  unsigned int r;
  bool flag;
  p[0] = flag;
  return r;
}
__device__ unsigned int __vibmin_u32(unsigned int a, unsigned int b, bool *p) {
  unsigned int r;
  bool flag;
  p[0] = flag;
  return r;
}
__device__ unsigned int __vibmax_s16x2(unsigned int a, unsigned int b, bool *p_hi, bool *p_lo) {
  unsigned int r;
  bool hi, lo;
  p_hi[0] = hi;
  p_lo[0] = lo;
  return r;
}
__device__ unsigned int __vibmin_s16x2(unsigned int a, unsigned int b, bool *p_hi, bool *p_lo) {
  unsigned int r;
  bool hi, lo;
  p_hi[0] = hi;
  p_lo[0] = lo;
  return r;
}
__device__ unsigned int __vibmax_u16x2(unsigned int a, unsigned int b, bool *p_hi, bool *p_lo) {
  unsigned int r;
  bool hi, lo;
  p_hi[0] = hi;
  p_lo[0] = lo;
  return r;
}
__device__ unsigned int __vibmin_u16x2(unsigned int a, unsigned int b, bool *p_hi, bool *p_lo) {
  unsigned int r;
  bool hi, lo;
  p_hi[0] = hi;
  p_lo[0] = lo;
  return r;
}
__device__ unsigned int __vimax_s16x2_relu(unsigned int a, unsigned int b);
__device__ unsigned int __vimin_s16x2_relu(unsigned int a, unsigned int b);
__device__ int __vimax3_s32(int a, int b, int c);
__device__ int __vimin3_s32(int a, int b, int c);
__device__ unsigned int __vimax3_u32(unsigned int a, unsigned int b, unsigned int c);
__device__ unsigned int __vimin3_u32(unsigned int a, unsigned int b, unsigned int c);
__device__ unsigned int __vimax3_s16x2(unsigned int a, unsigned int b, unsigned int c);
__device__ unsigned int __vimin3_s16x2(unsigned int a, unsigned int b, unsigned int c);
__device__ unsigned int __vimax3_u16x2(unsigned int a, unsigned int b, unsigned int c);
__device__ unsigned int __vimin3_u16x2(unsigned int a, unsigned int b, unsigned int c);
__device__ int __vimax3_s32_relu(int a, int b, int c);
__device__ int __vimin3_s32_relu(int a, int b, int c);
__device__ unsigned int __vimax3_s16x2_relu(unsigned int a, unsigned int b, unsigned int c);
__device__ unsigned int __vimin3_s16x2_relu(unsigned int a, unsigned int b, unsigned int c);
__device__ unsigned int __vsads2(unsigned int a, unsigned int b);
__device__ unsigned int __vsads4(unsigned int a, unsigned int b);
__device__ unsigned int __vsadu2(unsigned int a, unsigned int b);
__device__ unsigned int __vsadu4(unsigned int a, unsigned int b);
__device__ unsigned int __vsetgeu2(unsigned int a, unsigned int b);
__device__ unsigned int __vsetgeu4(unsigned int a, unsigned int b);
__device__ unsigned int __vsetges2(unsigned int a, unsigned int b);
__device__ unsigned int __vsetges4(unsigned int a, unsigned int b);
__device__ unsigned int __vsetgtu2(unsigned int a, unsigned int b);
__device__ unsigned int __vsetgtu4(unsigned int a, unsigned int b);
__device__ unsigned int __vsetgts2(unsigned int a, unsigned int b);
__device__ unsigned int __vsetgts4(unsigned int a, unsigned int b);
__device__ unsigned int __vsetleu2(unsigned int a, unsigned int b);
__device__ unsigned int __vsetleu4(unsigned int a, unsigned int b);
__device__ unsigned int __vsetles2(unsigned int a, unsigned int b);
__device__ unsigned int __vsetles4(unsigned int a, unsigned int b);
__device__ unsigned int __vsetltu2(unsigned int a, unsigned int b);
__device__ unsigned int __vsetltu4(unsigned int a, unsigned int b);
__device__ unsigned int __vsetlts2(unsigned int a, unsigned int b);
__device__ unsigned int __vsetlts4(unsigned int a, unsigned int b);
__device__ unsigned int __vseteq2(unsigned int a, unsigned int b);
__device__ unsigned int __vseteq4(unsigned int a, unsigned int b);
__device__ unsigned int __vsetne2(unsigned int a, unsigned int b);
__device__ unsigned int __vsetne4(unsigned int a, unsigned int b);
__device__ unsigned int __vhaddu2(unsigned int a, unsigned int b);
__device__ unsigned int __vhaddu4(unsigned int a, unsigned int b);
__device__ unsigned int __vneg2(unsigned int a);
__device__ unsigned int __vneg4(unsigned int a);
__device__ unsigned int __vnegss2(unsigned int a);
__device__ unsigned int __vnegss4(unsigned int a);
__device__ unsigned int __vmins2(unsigned int a, unsigned int b);
__device__ unsigned int __vmaxs2(unsigned int a, unsigned int b);
__device__ unsigned int __vmins4(unsigned int a, unsigned int b);
__device__ unsigned int __vmaxs4(unsigned int a, unsigned int b);

#define cudaComputeModeProhibited 2
#define cudaComputeModeDefault    0
#define cudaComputeModeExclusive  1
#define cudaComputeModeExclusiveProcess 3

#ifndef ULLONG_MAX
#define ULLONG_MAX 18446744073709551615ULL
#endif
#ifndef LLONG_MAX
#define LLONG_MAX 9223372036854775807LL
#endif
#ifndef LLONG_MIN
#define LLONG_MIN (-LLONG_MAX-1)
#endif
#ifndef SHRT_MAX
#define SHRT_MAX 32767
#endif
#ifndef SHRT_MIN
#define SHRT_MIN (-32768)
#endif
#ifndef USHRT_MAX
#define USHRT_MAX 65535
#endif
#ifndef UINT_MAX
#define UINT_MAX 4294967295U
#endif
#ifndef SCHAR_MIN
#define SCHAR_MIN (-128)
#endif
#ifndef SCHAR_MAX
#define SCHAR_MAX 127
#endif
#ifndef UCHAR_MAX
#define UCHAR_MAX 255
#endif

/* cuda_vectors.h */

/* INTEGER INTRINSICS */
extern __device__ int __clz(int x);
extern __device__ int __clzll(long long x);
extern __device__ int __ffsll(long long x);
extern __device__ int __popcll(unsigned long long x);
extern __device__ int __popc(unsigned int x);


typedef unsigned short ushort;
typedef unsigned int uint;
typedef unsigned long ulong;
typedef unsigned long long ullong;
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
  __host__ __device__ static __inline__ NAME##3 make_##NAME##3(TYPE x, TYPE y, TYPE z) \
  { \
    return { x, y, z }; \
  } \
  __host__ __device__ static __inline__ NAME##4 make_##NAME##4(TYPE x, TYPE y, TYPE z, TYPE w) \
  { \
    return { x, y, z, w }; \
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

__host__ __device__ float2 make_float2(float3 a);
__host__ __device__ float3 make_float3(float2 a);
__host__ __device__ float3 make_float3(float2 a, float s);
__host__ __device__ float3 make_float3(float4 a);
__host__ __device__ float4 make_float4(float3 a);
__host__ __device__ float4 make_float4(float3 a, float w);
__host__ __device__ int2 make_int2(int3 a);
/* The broadcast (single-arg) and inter-vector conversion forms of
 * make_xN are NOT in real cuda.h — they live in helper_math.h. Many
 * projects supply their own (e.g. radixsort-cuda/Scan.h has
 * `__device__ uint4 make_uint4(uint s)`) and clash with our
 * `__host__ __device__` versions. See helper_math.h stub. */

/* Note: real cuda.h does NOT supply arithmetic operators on float2/3/4 etc.
 * Those live in helper_math.h (a CUDA Sample) and are typically defined
 * locally by individual projects. Supplying them here causes ambiguous-
 * overload errors when projects define their own (e.g. lr-cuda/kernel.h,
 * dpid-cuda/kernels.cu). Files that need these without a local definition
 * will need to #include "helper_math.h" — see the stub at this same path. */


struct dim3 {
  unsigned int x, y, z;
  __host__ __device__ dim3(
    unsigned int x = 1,
    unsigned int y = 1,
    unsigned int z = 1
  ) : x(x), y(y), z(z) {}
  __host__ __device__ dim3(uint3 v) : x(v.x), y(v.y), z(v.z) {}
  __host__ __device__ operator uint3() const { uint3 r = {x, y, z}; return r; }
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


namespace std {
template <class T> constexpr __host__ __device__ const T& max (const T& a, const T& b) {
  return (a<b)?b:a;
}
template <class T> constexpr __host__ __device__ const T& min (const T& a, const T& b) {
  return (a<b)?a:b;
}
}

__host__ __device__ float  max(float  a, float  b);
__host__ __device__ double max(double a, double b);
extern __device__ float1 max(float1 a, float1 b);
extern __device__ float2 max(float2 a, float2 b);
extern __device__ float3 max(float3 a, float3 b);
extern __device__ float4 max(float4 a, float4 b);
__host__ __device__ int max(int a, int b);
__host__ __device__ unsigned int max(unsigned int a, unsigned int b);
__host__ __device__ long max(long a, long b);
__host__ __device__ unsigned long max(unsigned long a, unsigned long b);
__host__ __device__ long long max(long long a, long long b);
__host__ __device__ unsigned long long max(unsigned long long a, unsigned long long b);
__host__ __device__ unsigned int max(int a, unsigned int b);
__host__ __device__ unsigned int max(unsigned int a, int b);
__host__ __device__ unsigned long max(int a, unsigned long b);
__host__ __device__ unsigned long max(unsigned long a, int b);
__host__ __device__ unsigned long long max(int a, unsigned long long b);
__host__ __device__ unsigned long long max(unsigned long long a, int b);

__host__ __device__ int min(int a, int b);
__host__ __device__ unsigned int min(unsigned int a, unsigned int b);
__host__ __device__ long min(long a, long b);
__host__ __device__ unsigned long min(unsigned long a, unsigned long b);
__host__ __device__ long long min(long long a, long long b);
__host__ __device__ unsigned long long min(unsigned long long a, unsigned long long b);
__host__ __device__ unsigned long min(unsigned long a, int b);
__host__ __device__ unsigned long min(int a, unsigned long b);
__host__ __device__ unsigned int min(int a, unsigned int b);
__host__ __device__ unsigned int min(unsigned int a, int b);
__host__ __device__ unsigned long long min(int a, unsigned long long b);
__host__ __device__ unsigned long long min(unsigned long long a, int b);
__host__ __device__ float  min(float  a, float  b);
__host__ __device__ double min(double a, double b);
extern __device__ float1 min(float1 a, float1 b);
extern __device__ float2 min(float2 a, float2 b);
extern __device__ float3 min(float3 a, float3 b);
extern __device__ float4 min(float4 a, float4 b);



extern __host__ __device__ float fminf ( float  x, float  y );
extern __host__ __device__ float3 fminf ( float3 x, float3 y );
extern __host__ __device__ float2 fminf ( float2 x, float2 y );
extern __host__ __device__ float4 fminf ( float4 x, float4 y );
extern __host__ __device__ float fmaxf ( float  x, float  y );
extern __host__ __device__ float3 fmaxf ( float3 x, float3 y );
extern __host__ __device__ float2 fmaxf ( float2 x, float2 y );
extern __host__ __device__ float4 fmaxf ( float4 x, float4 y );

extern __host__ __device__ float clamp(float f, float a, float b);
extern __host__ __device__ int clamp(int f, int a, int b);
extern __host__ __device__ float2 clamp(float2 f, float2 a, float2 b);
extern __host__ __device__ float3 clamp(float3 f, float3 a, float3 b);
extern __host__ __device__ float4 clamp(float4 f, float4 a, float4 b);

/* lerp, dot, length, saturate are NOT in real cuda.h — they live in
 * helper_math.h. Projects often define their own (e.g. perlin-cuda
 * has `__device__ float lerp(...)`). Supplying ours conflicts. See
 * helper_math.h stub for declarations. */
extern __host__ __device__ float saturate(float x);
extern __host__ __device__ float2 saturate(float2 x);
extern __host__ __device__ float3 saturate(float3 x);
extern __host__ __device__ float4 saturate(float4 x);

extern __host__ __device__ float3 cross(float3 a, float3 b);
extern __host__ __device__ float3 normalize(float3 v);
extern __host__ __device__ float4 normalize(float4 v);
extern __host__ __device__ float2 normalize(float2 v);
__host__ __device__ float coshf(float x);
__host__ __device__ double cosh(double x);
__host__ __device__ float sinhf(float x);
__host__ __device__ double sinh(double x);
__host__ __device__ float roundf(float x);
__device__ double __drcp_rn(double x);
__device__ unsigned int __float_as_uint(float x);
__host__ __device__ double normcdf(double x);
__host__ __device__ float normcdff(float x);
__device__ int __shfl_up_sync(unsigned mask, int val, unsigned delta, int width = 32);
__device__ unsigned int __shfl_up_sync(unsigned mask, unsigned int val, unsigned delta, int width = 32);
__device__ long __shfl_up_sync(unsigned mask, long val, unsigned delta, int width = 32);
__device__ unsigned long __shfl_up_sync(unsigned mask, unsigned long val, unsigned delta, int width = 32);
__device__ long long __shfl_up_sync(unsigned mask, long long val, unsigned delta, int width = 32);
__device__ unsigned long long __shfl_up_sync(unsigned mask, unsigned long long val, unsigned delta, int width = 32);
__device__ float __shfl_up_sync(unsigned mask, float val, unsigned delta, int width = 32);
__device__ double __shfl_up_sync(unsigned mask, double val, unsigned delta, int width = 32);
__device__ int atomicExch_system(int * address, int val);
__device__ unsigned int atomicExch_system(unsigned int * address, unsigned int val);
__device__ int atomicMax_system(int * address, int val);
__device__ unsigned int atomicMax_system(unsigned int * address, unsigned int val);
__device__ unsigned int __byte_perm(unsigned int x, unsigned int y, unsigned int s);
__device__ int atomicMin_system(int * address, int val);
__device__ unsigned int atomicMin_system(unsigned int * address, unsigned int val);
__device__ int atomicCAS_system(int * address, int val, int val2);
__device__ unsigned int atomicCAS_system(unsigned int * address, unsigned int val, unsigned int val2);
#define cudaEventDisableTiming 0x02
#define cudaDeviceMapHost      0x08
#define cudaHostRegisterMapped 0x02
#define cudaHostAllocMapped    0x02
#define cudaHostAllocDefault   0x00
#define cudaHostAllocPortable  0x01
#define cudaHostAllocWriteCombined 0x04
#define cudaCpuDeviceId        (-1)
#define cudaStreamNonBlocking  0x01
#define cudaStreamDefault      0x00
__host__ __device__ long lrintf(float x);
__host__ __device__ long lrint(double x);

__host__ __device__ float fabs(float v);
__host__ __device__ float2 fabs(float2 v);
__host__ __device__ float3 fabs(float3 v);
__host__ __device__ float4 fabs(float4 v);

#define __saturatef saturate

__device__ uint3  extern const threadIdx;
__device__ uint3 extern const blockIdx;
__device__ dim3 extern const blockDim;
__device__ dim3 extern const gridDim;
__device__ int extern const warpSize;

__device__ int __shfl_down(int var, unsigned int delta, int width=warpSize);
__device__ unsigned int __shfl_down(unsigned int var, unsigned int delta, int width=warpSize);
__device__ float __shfl_down(float var, unsigned int delta, int width=warpSize);
__device__ double __shfl_down(double var, unsigned int delta, int width=warpSize);
__device__ long long __shfl_down(long long var, unsigned int delta, int width=warpSize);
__device__ int __shfl(int var, int srcLane, int width=warpSize);
__device__ unsigned int __shfl(unsigned int var, int srcLane, int width=warpSize);
__device__ long __shfl(long var, int srcLane, int width=warpSize);
__device__ unsigned long __shfl(unsigned long var, int srcLane, int width=warpSize);
__device__ long long __shfl(long long var, int srcLane, int width=warpSize);
__device__ unsigned long long __shfl(unsigned long long var, int srcLane, int width=warpSize);
__device__ short __shfl(short var, int srcLane, int width=warpSize);
__device__ unsigned short __shfl(unsigned short var, int srcLane, int width=warpSize);
__device__ float __shfl(float var, int srcLane, int width=warpSize);
__device__ double __shfl(double var, int srcLane, int width=warpSize);
__device__ int __shfl_up(int var, unsigned int delta, int width=warpSize);
__device__ unsigned int __shfl_up(unsigned int var, unsigned int delta, int width=warpSize);
__device__ float __shfl_up(float var, unsigned int delta, int width=warpSize);
__device__ double __shfl_up(double var, unsigned int delta, int width=warpSize);
__device__ int __shfl_xor(int var, int laneMask, int width=warpSize);
__device__ unsigned int __shfl_xor(unsigned int var, int laneMask, int width=warpSize);
__device__ float __shfl_xor(float var, int laneMask, int width=warpSize);
__device__ int __shfl_down_sync(unsigned mask, int var, int delta, int width=warpSize);
__device__ unsigned int __shfl_down_sync(unsigned mask, unsigned int var, int delta, int width=warpSize);
__device__ long __shfl_down_sync(unsigned mask, long var, int delta, int width=warpSize);
__device__ unsigned long __shfl_down_sync(unsigned mask, unsigned long var, int delta, int width=warpSize);
__device__ long long __shfl_down_sync(unsigned mask, long long var, int delta, int width=warpSize);
__device__ unsigned long long __shfl_down_sync(unsigned mask, unsigned long long var, int delta, int width=warpSize);
__device__ float __shfl_down_sync(unsigned mask, float var, int delta, int width=warpSize);
__device__ double __shfl_down_sync(unsigned mask, double var, int delta, int width=warpSize);
__device__ short __shfl_down_sync(unsigned mask, short var, int delta, int width=warpSize);
__device__ unsigned short __shfl_down_sync(unsigned mask, unsigned short var, int delta, int width=warpSize);
__device__ int __shfl_sync(unsigned mask, int val, int src_line, int width=warpSize);
__device__ unsigned int __shfl_sync(unsigned mask, unsigned int val, int src_line, int width=warpSize);
__device__ float __shfl_sync(unsigned mask, float val, int src_line, int width=warpSize);
__device__ double __shfl_sync(unsigned mask, double val, int src_line, int width=warpSize);
__device__ long long __shfl_sync(unsigned mask, long long val, int src_line, int width=warpSize);
__device__ unsigned long long __shfl_sync(unsigned mask, unsigned long long val, int src_line, int width=warpSize);
__device__ long __shfl_sync(unsigned mask, long val, int src_line, int width=warpSize);
__device__ unsigned long __shfl_sync(unsigned mask, unsigned long val, int src_line, int width=warpSize);
__device__ short __shfl_sync(unsigned mask, short val, int src_line, int width=warpSize);
__device__ unsigned short __shfl_sync(unsigned mask, unsigned short val, int src_line, int width=warpSize);
extern __device__ void __syncthreads(void);
extern __device__ __attribute__((noreturn)) void __trap(void);
__host__ __device__ int __isnanf(float);
extern __device__ int __syncthreads_count(int predicate);
extern __device__ int __syncthreads_and(int predicate);
extern __device__ int __syncthreads_or(int predicate);
extern __device__ void __syncwarp(unsigned mask=0xffffffff);
__device__ void __threadfence();
__device__ void __threadfence_system();
__device__ void __threadfence_block();

/* `__half` is a distinct 16-bit type (NOT just float).
 * Defining it as `typedef float __half` causes redefinition errors in
 * benchmarks that specialize templates on both `__half` and `float`
 * (e.g. reverse2D-cuda's `struct IOType<__half, N>` vs `IOType<float, N>`). */
typedef struct __half_t {
    unsigned short __raw;
    /* Default ctor is trivial (= default) so `__shared__ __half_t arr[N]`
     * passes clang's "initialization not supported for __shared__"
     * check (f16sp-cuda/main.cu, reverse2D-cuda/main.cu, etc.). */
    __host__ __device__ __half_t() = default;
    /* The converting constructors stay declared only, on purpose. __raw is
     * the IEEE half bit pattern, which a body here cannot compute, and
     * storing the value truncated would hand a consumer that models
     * constructors as calls a wrong value (0.5 becomes 0) where it now gets
     * an unknown. Widening __raw to hold the value would break sizeof == 2,
     * and with it the element size of every __half array. */
    __host__ __device__ __half_t(float);
    __host__ __device__ __half_t(int);
    __host__ __device__ __half_t(unsigned int);
    __host__ __device__ __half_t(long);
    __host__ __device__ __half_t(unsigned long);
    __host__ __device__ __half_t(long long);
    __host__ __device__ __half_t(unsigned long long);
    __host__ __device__ __half_t(short);
    __host__ __device__ __half_t(unsigned short);
    __host__ __device__ __half_t(double);
    __host__ __device__ operator float() const;
    __host__ __device__ operator double() const;
    __host__ __device__ operator int() const;
    __host__ __device__ operator unsigned int() const;
    __host__ __device__ operator short() const;
    __host__ __device__ operator unsigned short() const;
    __host__ __device__ operator long() const;
    __host__ __device__ operator unsigned long() const;
    __host__ __device__ operator long long() const;
    __host__ __device__ operator unsigned long long() const;
    __host__ __device__ operator signed char() const;
    __host__ __device__ operator unsigned char() const;
    __host__ __device__ operator char() const;
    __host__ __device__ operator bool() const;
} __half;
__host__ __device__ __half operator+(__half, __half);
__host__ __device__ __half operator-(__half, __half);
__host__ __device__ __half operator*(__half, __half);
__host__ __device__ __half operator/(__half, __half);
__host__ __device__ __half operator-(__half);
__host__ __device__ bool operator==(__half, __half);
__host__ __device__ bool operator!=(__half, __half);
__host__ __device__ bool operator<(__half, __half);
__host__ __device__ bool operator>(__half, __half);
__host__ __device__ bool operator<=(__half, __half);
__host__ __device__ bool operator>=(__half, __half);
__host__ __device__ __half& operator+=(__half&, __half);
__host__ __device__ __half& operator-=(__half&, __half);
__host__ __device__ __half& operator*=(__half&, __half);
__host__ __device__ __half& operator/=(__half&, __half);

typedef struct __half2
{
    __half x, y;
    /* Default ctor is trivial — see __half_t above. */
    __host__ __device__ __half2() = default;
    __host__ __device__ __half2(__half a, __half b) : x(a), y(b) {}
} __half2;
__host__ __device__ __half2 operator-(__half2, __half2);
__host__ __device__ __half2 operator+(__half2, __half2);
__host__ __device__ __half2 operator*(__half2, __half2);
__host__ __device__ __half2 operator/(__half2, __half2);
__host__ __device__ __half2 operator-(__half2);
__host__ __device__ __half2& operator+=(__half2&, __half2);
__host__ __device__ __half2& operator-=(__half2&, __half2);
__host__ __device__ __half2& operator*=(__half2&, __half2);
__host__ __device__ __half2& operator/=(__half2&, __half2);
__host__ __device__ bool operator==(__half2, __half2);
__host__ __device__ bool operator!=(__half2, __half2);

typedef __half half;
typedef __half2 half2;
__host__ __device__ float2 __half22float2(const __half2 a);
__host__ __device__ half2 __float22half2_rn(const float2);

__host__ __device__ half2 __hadd2(const half2 a, const half2 b);

__host__ __device__ half2 __hmax2(const half2 a, const half2 b);

__host__ __device__ float __half2float(const half a);

__host__ __device__ half __low2half(const half2 a);

__host__ __device__ half __high2half(const half2 a);

__host__ __device__ half2 make_half2(const half x, const half y);

__host__ __device__ half2 __hmul2(const half2 a, const half2 b);

__host__ __device__ half2 __half2half2(const half a);

__host__ __device__ half __float2half(const float  a);
__host__ __device__ half __float2half_rn(const float a);
__host__ __device__ half __float2half_rd(const float a);
__host__ __device__ half __float2half_ru(const float a);
__host__ __device__ half __float2half_rz(const float a);
__host__ __device__ half2 __float2half2_rn(const float a);
__host__ __device__ half2 __floats2half2_rn(const float a, const float b);
__host__ __device__ half2 __hsub2(const half2 a, const half2 b);
__host__ __device__ half2 __hadd2(const half2 a, const half2 b);
__host__ __device__ half2 __hmul2(const half2 a, const half2 b);
__host__ __device__ half __hsub(const half a, const half b);
__host__ __device__ half __hadd(const half a, const half b);
__host__ __device__ half __hmul(const half a, const half b);

__device__ bool __hgt(half a, half b);
__device__ bool __hlt(half a, half b);
__device__ bool __heq(half a, half b);
__device__ half2 __hgt2(half2 a, half2 b);
__device__ half2 __hlt2(half2 a, half2 b);
__device__ half2 __heq2(half2 a, half2 b);
__device__ half __hneg(half a);
__device__ half2 __hneg2(half2 a);
__device__ half hexp(half a);
__device__ half2 h2exp(half2 a);
__device__ half hlog(half a);
__device__ half2 h2log(half2 a);
__device__ half hsqrt(half a);
__device__ half2 h2sqrt(half2 a);
__device__ half hrsqrt(half a);
__device__ half2 h2rsqrt(half2 a);

__device__ int __double2hiint(double x);
__device__ int __double2loint(double x);
__device__ double __hiloint2double(int hi, int lo);
__device__ float __uint_as_float(unsigned int x);
__device__ unsigned int __float_as_uint2(float x);
__device__ int __float_as_int(float x);
__device__ float __int_as_float(int x);

__device__ unsigned int __vabs2(unsigned int a);
__device__ unsigned int __vabs4(unsigned int a);
__device__ unsigned int __vadd2(unsigned int a, unsigned int b);
__device__ unsigned int __vsub2(unsigned int a, unsigned int b);
__device__ unsigned int __vadd4(unsigned int a, unsigned int b);
__device__ unsigned int __vsub4(unsigned int a, unsigned int b);

/* __nv_bfloat16 / __nv_bfloat162 — forward declared here, defined in
 * <cuda_bf16.h>. Originally declared as `typedef unsigned short` but
 * that conflicts with the struct definition in cuda_bf16.h that some
 * benchmarks need (e.g. addBiasResidualLayerNorm-cuda includes both).
 * Forward struct decls are compatible with both no-include and
 * full-include scenarios. */
struct __nv_bfloat16_t;
typedef struct __nv_bfloat16_t __nv_bfloat16;
struct __nv_bfloat162_t;
typedef struct __nv_bfloat162_t __nv_bfloat162;

template <typename T>
__device__ T __shfl_xor_sync(unsigned mask, float var, int delta, int width=warpSize);

template <>
__device__ half2 __shfl_xor_sync<half2>(unsigned mask, float var, int delta, int width);

template <>
__device__ float __shfl_xor_sync<float>(unsigned mask, float var, int delta, int width);

template <>
__device__ half __shfl_xor_sync<half>(unsigned mask, float var, int delta, int width);

__device__ int __shfl_xor_sync(unsigned mask, int var, int laneMask, int width=warpSize);
__device__ unsigned int __shfl_xor_sync(unsigned mask, unsigned int var, int laneMask, int width=warpSize);
__device__ float __shfl_xor_sync(unsigned mask, float var, int laneMask, int width=warpSize);
__device__ double __shfl_xor_sync(unsigned mask, double var, int laneMask, int width=warpSize);
__device__ long __shfl_xor_sync(unsigned mask, long var, int laneMask, int width=warpSize);
__device__ unsigned long __shfl_xor_sync(unsigned mask, unsigned long var, int laneMask, int width=warpSize);
__device__ long long __shfl_xor_sync(unsigned mask, long long var, int laneMask, int width=warpSize);
__device__ unsigned long long __shfl_xor_sync(unsigned mask, unsigned long long var, int laneMask, int width=warpSize);


extern __device__ int atomicInc(int * address, int val);
extern __device__ unsigned int atomicInc(unsigned int * address, int val);

extern __device__ int atomicDec(int * address, int val);
extern __device__ unsigned int atomicDec(unsigned int * address, int val);

extern __device__ int atomicAdd(int * address, int val);
extern __device__ unsigned int atomicAdd(unsigned int * address, int val);
extern __device__ long long atomicAdd(long long* address, int val);
extern __device__ unsigned long long atomicAdd(unsigned long long* address, int val);
extern __device__ float atomicAdd(float * address, float val);
extern __device__ double atomicAdd(double* address, double val);

extern __device__ int atomicAdd_block(int * address, int val);
extern __device__ unsigned int atomicAdd_block(unsigned int * address, int val);
extern __device__ long long atomicAdd_block(long long* address, int val);
extern __device__ unsigned long long atomicAdd_block(unsigned long long* address, int val);
extern __device__ float atomicAdd_block(float * address, float val);
extern __device__ double atomicAdd_block(double* address, double val);

extern __device__ int atomicAdd_system(int * address, int val);
extern __device__ unsigned int atomicAdd_system(unsigned int * address, int val);
extern __device__ long long atomicAdd_system(long long* address, int val);
extern __device__ unsigned long long atomicAdd_system(unsigned long long* address, int val);
extern __device__ float atomicAdd_system(float * address, float val);
extern __device__ double atomicAdd_system(double* address, double val);

__device__ int atomicCAS_block(unsigned long long * address, unsigned long long val, unsigned long long val2);
__device__ int atomicCAS_block(long long * address, long long val, long long val2);
__device__ int atomicCAS_block(long int * address, long int val, long int val2);
__device__ int atomicCAS_block(int * address, int val, int val2);

__device__ int atomicCAS(unsigned long long * address, unsigned long long val, unsigned long long val2);
__device__ int atomicCAS(long long * address, long long val, long long val2);
__device__ int atomicCAS(long int * address, long int val, long int val2);
__device__ int atomicCAS(int * address, int val, int val2);
__device__ unsigned int atomicCAS(unsigned int * address, unsigned int val, unsigned int val2);

extern __device__ int atomicAnd(int * address, int val);
extern __device__ int atomicOr(int * address, int val);
extern __device__ int atomicXor(int * address, int val);
extern __device__ unsigned int atomicXor(unsigned int * address, unsigned int val);
extern __device__ unsigned long long atomicXor(unsigned long long * address, unsigned long long val);
extern __device__ unsigned long long atomicAnd(unsigned long long * address, unsigned long long val);
extern __device__ unsigned long long atomicOr(unsigned long long * address, unsigned long long val);
extern __device__ unsigned int atomicAnd(unsigned int * address, unsigned int val);
extern __device__ unsigned int atomicOr(unsigned int * address, unsigned int val);
extern __device__ unsigned long long atomicMin(unsigned long long * address, unsigned long long val);
extern __device__ unsigned long long atomicMax(unsigned long long * address, unsigned long long val);
extern __device__ long long atomicMin(long long * address, long long val);
extern __device__ long long atomicMax(long long * address, long long val);
extern __device__ int atomicAnd_system(int * address, int val);
extern __device__ unsigned int atomicAnd_system(unsigned int * address, unsigned int val);
extern __device__ int atomicOr_system(int * address, int val);
extern __device__ unsigned int atomicOr_system(unsigned int * address, unsigned int val);
extern __device__ int atomicXor_system(int * address, int val);
extern __device__ unsigned int atomicXor_system(unsigned int * address, unsigned int val);
extern __device__ int atomicMin(int * address, int val);
extern __device__ unsigned int atomicMin(unsigned int * address, unsigned int val);
extern __device__ int atomicMax(int * address, int val);
extern __device__ unsigned int atomicMax(unsigned int * address, unsigned int val);
extern __device__ float atomicMin(float * address, float val);
extern __device__ float atomicMax(float * address, float val);
extern __device__ double atomicMin(double * address, double val);
extern __device__ double atomicMax(double * address, double val);

__device__ int atomicExch(int * address, int val);
__device__ unsigned int atomicExch(unsigned int * address, unsigned int val);
__device__ float atomicExch(float * address, float val);
__device__ double atomicExch(double * address, double val);
__device__ int atomicExch(int * address, int val);

__device__ float atomicExch_block(float * address, float val);
__device__ double atomicExch_block(double * address, double val);
__device__ int atomicExch_block(int * address, int val);
__device__ unsigned int atomicExch_block(unsigned int * address, unsigned int val);

__device__ int atomicSub(int * address, int val);
__device__ unsigned int atomicSub(unsigned int * address, unsigned int val);

__device__ int __all_sync(unsigned mask, int predicate);
__device__ int __any_sync(unsigned mask, int predicate);
__device__ unsigned __ballot_sync(unsigned mask, int predicate);
__device__ unsigned __activemask();

enum cudaError {
cudaSuccess = 0,
cudaErrorInvalidValue = 1,
cudaErrorMemoryAllocation = 2,
cudaErrorInitializationError = 3,
cudaErrorCudartUnloading = 4,
cudaErrorProfilerDisabled = 5,
cudaErrorProfilerNotInitialized = 6,
cudaErrorProfilerAlreadyStarted = 7,
cudaErrorProfilerAlreadyStopped = 8,
cudaErrorInvalidConfiguration = 9,
cudaErrorInvalidPitchValue = 12,
cudaErrorInvalidSymbol = 13,
cudaErrorInvalidHostPointer = 16,
cudaErrorInvalidDevicePointer = 17,
cudaErrorInvalidTexture = 18,
cudaErrorInvalidTextureBinding = 19,
cudaErrorInvalidChannelDescriptor = 20,
cudaErrorInvalidMemcpyDirection = 21,
cudaErrorAddressOfConstant = 22,
cudaErrorTextureFetchFailed = 23,
cudaErrorTextureNotBound = 24,
cudaErrorSynchronizationError = 25,
cudaErrorInvalidFilterSetting = 26,
cudaErrorInvalidNormSetting = 27,
cudaErrorMixedDeviceExecution = 28,
cudaErrorNotYetImplemented = 31,
cudaErrorMemoryValueTooLarge = 32,
cudaErrorStubLibrary = 34,
cudaErrorInsufficientDriver = 35,
cudaErrorCallRequiresNewerDriver = 36,
cudaErrorInvalidSurface = 37,
cudaErrorDuplicateVariableName = 43,
cudaErrorDuplicateTextureName = 44,
cudaErrorDuplicateSurfaceName = 45,
cudaErrorDevicesUnavailable = 46,
cudaErrorIncompatibleDriverContext = 49,
cudaErrorMissingConfiguration = 52,
cudaErrorPriorLaunchFailure = 53,
cudaErrorLaunchMaxDepthExceeded = 65,
cudaErrorLaunchFileScopedTex = 66,
cudaErrorLaunchFileScopedSurf = 67,
cudaErrorSyncDepthExceeded = 68,
cudaErrorLaunchPendingCountExceeded = 69,
cudaErrorInvalidDeviceFunction = 98,
cudaErrorNoDevice = 100,
cudaErrorInvalidDevice = 101,
cudaErrorDeviceNotLicensed = 102,
cudaErrorSoftwareValidityNotEstablished = 103,
cudaErrorStartupFailure = 127,
cudaErrorInvalidKernelImage = 200,
cudaErrorDeviceUninitialized = 201,
cudaErrorMapBufferObjectFailed = 205,
cudaErrorUnmapBufferObjectFailed = 206,
cudaErrorArrayIsMapped = 207,
cudaErrorAlreadyMapped = 208,
cudaErrorNoKernelImageForDevice = 209,
cudaErrorAlreadyAcquired = 210,
cudaErrorNotMapped = 211,
cudaErrorNotMappedAsArray = 212,
cudaErrorNotMappedAsPointer = 213,
cudaErrorECCUncorrectable = 214,
cudaErrorUnsupportedLimit = 215,
cudaErrorDeviceAlreadyInUse = 216,
cudaErrorPeerAccessUnsupported = 217,
cudaErrorInvalidPtx = 218,
cudaErrorInvalidGraphicsContext = 219,
cudaErrorNvlinkUncorrectable = 220,
cudaErrorJitCompilerNotFound = 221,
cudaErrorUnsupportedPtxVersion = 222,
cudaErrorJitCompilationDisabled = 223,
cudaErrorUnsupportedExecAffinity = 224,
cudaErrorInvalidSource = 300,
cudaErrorFileNotFound = 301,
cudaErrorSharedObjectSymbolNotFound = 302,
cudaErrorSharedObjectInitFailed = 303,
cudaErrorOperatingSystem = 304,
cudaErrorInvalidResourceHandle = 400,
cudaErrorIllegalState = 401,
cudaErrorSymbolNotFound = 500,
cudaErrorNotReady = 600,
cudaErrorIllegalAddress = 700,
cudaErrorLaunchOutOfResources = 701,
cudaErrorLaunchTimeout = 702,
cudaErrorLaunchIncompatibleTexturing = 703,
cudaErrorPeerAccessAlreadyEnabled = 704,
cudaErrorPeerAccessNotEnabled = 705,
cudaErrorSetOnActiveProcess = 708,
cudaErrorContextIsDestroyed = 709,
cudaErrorAssert = 710,
cudaErrorTooManyPeers = 711,
cudaErrorHostMemoryAlreadyRegistered = 712,
cudaErrorHostMemoryNotRegistered = 713,
cudaErrorHardwareStackError = 714,
cudaErrorIllegalInstruction = 715,
cudaErrorMisalignedAddress = 716,
cudaErrorInvalidAddressSpace = 717,
cudaErrorInvalidPc = 718,
cudaErrorLaunchFailure = 719,
cudaErrorCooperativeLaunchTooLarge = 720,
cudaErrorNotPermitted = 800,
cudaErrorNotSupported = 801,
cudaErrorSystemNotReady = 802,
cudaErrorSystemDriverMismatch = 803,
cudaErrorCompatNotSupportedOnDevice = 804,
cudaErrorMpsConnectionFailed = 805,
cudaErrorMpsRpcFailure = 806,
cudaErrorMpsServerNotReady = 807,
cudaErrorMpsMaxClientsReached = 808,
cudaErrorMpsMaxConnectionsReached = 809,
cudaErrorMpsClientTerminated = 810,
cudaErrorStreamCaptureUnsupported = 900,
cudaErrorStreamCaptureInvalidated = 901,
cudaErrorStreamCaptureMerge = 902,
cudaErrorStreamCaptureUnmatched = 903,
cudaErrorStreamCaptureUnjoined = 904,
cudaErrorStreamCaptureIsolation = 905,
cudaErrorStreamCaptureImplicit = 906,
cudaErrorCapturedEvent = 907,
cudaErrorStreamCaptureWrongThread = 908,
cudaErrorTimeout = 909,
cudaErrorGraphExecUpdateFailure = 910,
cudaErrorExternalDevice = 911,
cudaErrorInvalidClusterSize = 912,
cudaErrorUnknown = 999,
cudaErrorApiFailureBase = 10000,
};

typedef cudaError cudaError_t;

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

enum cudaSharedMemConfig {
cudaSharedMemBankSizeDefault = 0,
cudaSharedMemBankSizeFourByte = 1,
cudaSharedMemBankSizeEightByte = 2,
};

enum cudaLimit {
cudaLimitStackSize = 0x00,
cudaLimitPrintfFifoSize = 0x01,
cudaLimitMallocHeapSize = 0x02,
cudaLimitDevRuntimeSyncDepth = 0x03,
cudaLimitDevRuntimePendingLaunchCount = 0x04,
cudaLimitMaxL2FetchGranularity = 0x05,
cudaLimitPersistingL2CacheSize = 0x06,
};

enum cudaDeviceP2PAttr {
cudaDevP2PAttrPerformanceRank = 1,
cudaDevP2PAttrAccessSupported = 2,
cudaDevP2PAttrNativeAtomicSupported = 3,
cudaDevP2PAttrCudaArrayAccessSupported = 4,
};

enum cudaChannelFormatKind {
cudaChannelFormatKindSigned = 0,
cudaChannelFormatKindUnsigned = 1,
cudaChannelFormatKindFloat = 2,
cudaChannelFormatKindNone = 3,
cudaChannelFormatKindNV12 = 4,
cudaChannelFormatKindUnsignedNormalized8X1 = 5,
cudaChannelFormatKindUnsignedNormalized8X2 = 6,
cudaChannelFormatKindUnsignedNormalized8X4 = 7,
cudaChannelFormatKindUnsignedNormalized16X1 = 8,
cudaChannelFormatKindUnsignedNormalized16X2 = 9,
cudaChannelFormatKindUnsignedNormalized16X4 = 10,
cudaChannelFormatKindSignedNormalized8X1 = 11,
cudaChannelFormatKindSignedNormalized8X2 = 12,
cudaChannelFormatKindSignedNormalized8X4 = 13,
cudaChannelFormatKindSignedNormalized16X1 = 14,
cudaChannelFormatKindSignedNormalized16X2 = 15,
cudaChannelFormatKindSignedNormalized16X4 = 16,
cudaChannelFormatKindUnsignedBlockCompressed1 = 17,
cudaChannelFormatKindUnsignedBlockCompressed1SRGB = 18,
cudaChannelFormatKindUnsignedBlockCompressed2 = 19,
cudaChannelFormatKindUnsignedBlockCompressed2SRGB = 20,
cudaChannelFormatKindUnsignedBlockCompressed3 = 21,
cudaChannelFormatKindUnsignedBlockCompressed3SRGB = 22,
cudaChannelFormatKindUnsignedBlockCompressed4 = 23,
cudaChannelFormatKindSignedBlockCompressed4 = 24,
cudaChannelFormatKindUnsignedBlockCompressed5 = 25,
cudaChannelFormatKindSignedBlockCompressed5 = 26,
cudaChannelFormatKindUnsignedBlockCompressed6H = 27,
cudaChannelFormatKindSignedBlockCompressed6H = 28,
cudaChannelFormatKindUnsignedBlockCompressed7 = 29,
cudaChannelFormatKindUnsignedBlockCompressed7SRGB = 30,
};

struct cudaIpcEventHandle_t {};

struct cudaIpcMemHandle_t{};
struct CUevent_st{};
typedef CUevent_st * cudaEvent_t;

struct cudaChannelFormatDesc {
cudaChannelFormatKind f;
int  w;
int  x;
int  y;
int  z;
};

typedef struct cudaStream *cudaStream_t;

#define cudaStreamLegacy       ((cudaStream_t) 0x1)
#define cudaStreamPerThread    ((cudaStream_t) 0x2)
#define cudaDeviceScheduleAuto         0x00
#define cudaDeviceScheduleSpin         0x01
#define cudaDeviceScheduleYield        0x02
#define cudaDeviceScheduleBlockingSync 0x04

struct cudaLaunchParams {
void * args;
dim3  blockDim;
void * func;
dim3  gridDim;
size_t  sharedMem;
cudaStream_t stream;
};

#define CUDART_CB
#define cudaMemAttachSingle 0x04
#define cudaStreamAttrID cudaLaunchAttributeID
#define cudaStreamAttrValue cudaLaunchAttributeValue

typedef void(CUDART_CB* cudaStreamCallback_t )( cudaStream_t stream,  cudaError_t status, void*  userData );
typedef void(CUDART_CB* cudaHostFn_t )( void*  userData ) ;

enum cudaStreamCaptureMode {
cudaStreamCaptureModeGlobal = 0,
cudaStreamCaptureModeThreadLocal = 1,
cudaStreamCaptureModeRelaxed = 2,
};
struct CUgraph_st{};
typedef CUgraph_st * cudaGraph_t;

enum cudaLaunchAttributeID {
cudaLaunchAttributeIgnore = 0,
cudaLaunchAttributeAccessPolicyWindow = 1,
cudaLaunchAttributeCooperative = 2,
cudaLaunchAttributeSynchronizationPolicy = 3,
cudaLaunchAttributeClusterDimension = 4,
cudaLaunchAttributeClusterSchedulingPolicyPreference = 5,
cudaLaunchAttributeProgrammaticStreamSerialization = 6,
cudaLaunchAttributeProgrammaticEvent = 7,
cudaLaunchAttributePriority = 8,
};

struct cudaLaunchAttributeValue {};

enum cudaStreamCaptureStatus {
cudaStreamCaptureStatusNone = 0,
cudaStreamCaptureStatusActive = 1,
cudaStreamCaptureStatusInvalidated = 2,
};

struct CUgraphNode_st{};

typedef CUgraphNode_st * cudaGraphNode_t;

/* group__CUDART__STREAM.html */
__host__ cudaError_t cudaCtxResetPersistingL2Cache ( void );
__host__ cudaError_t cudaStreamAddCallback ( cudaStream_t stream, cudaStreamCallback_t callback, void* userData, unsigned int flags );
__host__ cudaError_t cudaStreamAttachMemAsync ( cudaStream_t stream, void* devPtr, size_t length = 0, unsigned int flags = cudaMemAttachSingle );
__host__ cudaError_t cudaStreamBeginCapture ( cudaStream_t stream, cudaStreamCaptureMode mode );
__host__ cudaError_t cudaStreamCopyAttributes ( cudaStream_t dst, cudaStream_t src );
__host__ cudaError_t cudaStreamCreate ( cudaStream_t* pStream );
__host__ __device__ cudaError_t cudaStreamCreateWithFlags ( cudaStream_t* pStream, unsigned int flags );
__host__ cudaError_t cudaStreamCreateWithPriority ( cudaStream_t* pStream, unsigned int flags, int priority );
__host__ __device__ cudaError_t cudaStreamDestroy ( cudaStream_t stream );
__host__ cudaError_t cudaStreamEndCapture ( cudaStream_t stream, cudaGraph_t* pGraph );
__host__ cudaError_t cudaStreamGetAttribute ( cudaStream_t hStream, cudaStreamAttrID attr, cudaStreamAttrValue* value_out );
__host__ cudaError_t cudaStreamGetCaptureInfo ( cudaStream_t stream, cudaStreamCaptureStatus ** pCaptureStatus, unsigned long long* pId );
__host__ cudaError_t cudaStreamGetCaptureInfo_v2 ( cudaStream_t stream, cudaStreamCaptureStatus ** captureStatus_out, unsigned long long* id_out = 0, cudaGraph_t* graph_out = 0, const cudaGraphNode_t** dependencies_out = 0, size_t* numDependencies_out = 0 );
__host__ cudaError_t cudaStreamGetFlags ( cudaStream_t hStream, unsigned int* flags );
__host__ cudaError_t cudaStreamGetPriority ( cudaStream_t hStream, int* priority );
__host__ cudaError_t cudaStreamIsCapturing ( cudaStream_t stream, cudaStreamCaptureStatus ** pCaptureStatus );
__host__ cudaError_t cudaStreamQuery ( cudaStream_t stream );
__host__ cudaError_t cudaStreamSetAttribute ( cudaStream_t hStream, cudaStreamAttrID attr, const cudaStreamAttrValue* value );
__host__ cudaError_t cudaStreamSynchronize ( cudaStream_t stream );
__host__ cudaError_t cudaStreamUpdateCaptureDependencies ( cudaStream_t stream, cudaGraphNode_t* dependencies, size_t numDependencies, unsigned int flags = 0 );
__host__ __device__ cudaError_t cudaStreamWaitEvent ( cudaStream_t stream, cudaEvent_t event, unsigned int flags = 0 );
__host__ cudaError_t cudaThreadExchangeStreamCaptureMode ( cudaStreamCaptureMode ** mode );

struct cudaLaunchAttribute {};
struct cudaDeviceProp{
int  ECCEnabled;
int  accessPolicyMaxWindowSize;
int  asyncEngineCount;
int  canMapHostMemory;
int  canUseHostPointerForRegisteredMem;
int  clockRate;
int  computeMode;
int  computePreemptionSupported;
int  concurrentKernels;
int  concurrentManagedAccess;
int  cooperativeLaunch;
int  cooperativeMultiDeviceLaunch;
int  deviceOverlap;
int  directManagedMemAccessFromHost;
int  globalL1CacheSupported;
int  hostNativeAtomicSupported;
int  integrated;
int  isMultiGpuBoard;
int  kernelExecTimeoutEnabled;
int  l2CacheSize;
int  localL1CacheSupported;
char  luid[8];
unsigned int  luidDeviceNodeMask;
int  major;
int  managedMemory;
int  maxBlocksPerMultiProcessor;
int  maxGridSize[3];
int  maxSurface1D;
int  maxSurface1DLayered[2];
int  maxSurface2D[2];
int  maxSurface2DLayered[3];
int  maxSurface3D[3];
int  maxSurfaceCubemap;
int  maxSurfaceCubemapLayered[2];
int  maxTexture1D;
int  maxTexture1DLayered[2];
int  maxTexture1DLinear;
int  maxTexture1DMipmap;
int  maxTexture2D[2];
int  maxTexture2DGather[2];
int  maxTexture2DLayered[3];
int  maxTexture2DLinear[3];
int  maxTexture2DMipmap[2];
int  maxTexture3D[3];
int  maxTexture3DAlt[3];
int  maxTextureCubemap;
int  maxTextureCubemapLayered[2];
int  maxThreadsDim[3];
int  maxThreadsPerBlock;
int  maxThreadsPerMultiProcessor;
size_t  memPitch;
int  memoryBusWidth;
int  memoryClockRate;
int  minor;
int  multiGpuBoardGroupID;
int  multiProcessorCount;
char  name[256];
int  pageableMemoryAccess;
int  pageableMemoryAccessUsesHostPageTables;
int  pciBusID;
int  pciDeviceID;
int  pciDomainID;
int  persistingL2CacheMaxSize;
int  regsPerBlock;
int  regsPerMultiprocessor;
size_t  reservedSharedMemPerBlock;
size_t  sharedMemPerBlock;
size_t  sharedMemPerBlockOptin;
size_t  sharedMemPerMultiprocessor;
int  singleToDoublePrecisionPerfRatio;
int  streamPrioritiesSupported;
size_t  surfaceAlignment;
int  tccDriver;
size_t  textureAlignment;
size_t  texturePitchAlignment;
size_t  totalConstMem;
size_t  totalGlobalMem;
int  unifiedAddressing;
int  warpSize;
};

struct cudaMemPool_t{};

enum cudaFlushGPUDirectRDMAWritesTarget {
  cudaFlushGPUDirectRDMAWritesTargetCurrentDevice,
};
enum cudaFlushGPUDirectRDMAWritesScope {
cudaFlushGPUDirectRDMAWritesToOwner = 100,
cudaFlushGPUDirectRDMAWritesToAllDevices = 200,
};

struct cudaLaunchConfig_t{
cudaLaunchAttribute * attrs;
dim3  blockDim;
size_t  dynamicSmemBytes;
dim3  gridDim;
unsigned int  numAttrs;
cudaStream_t stream;
};

template <class T>
extern __host__ cudaError_t cudaFuncSetCacheConfig (T* func, cudaFuncCache cacheConfig);
extern __host__ cudaError_t cudaFuncSetCacheConfig (const void* func, cudaFuncCache cacheConfig);

struct cudaFuncAttributes{
int  binaryVersion;
int  cacheModeCA;
size_t  constSizeBytes;
size_t  localSizeBytes;
int  maxDynamicSharedSizeBytes;
int  maxThreadsPerBlock;
int  numRegs;
int  preferredShmemCarveout;
int  ptxVersion;
size_t  sharedSizeBytes;
};

enum cudaFuncAttribute {
cudaFuncAttributeMaxDynamicSharedMemorySize = 8,
cudaFuncAttributePreferredSharedMemoryCarveout = 9,
cudaFuncAttributeClusterDimMustBeSet = 10,
cudaFuncAttributeRequiredClusterWidth = 11,
cudaFuncAttributeRequiredClusterHeight = 12,
cudaFuncAttributeRequiredClusterDepth = 13,
cudaFuncAttributeNonPortableClusterSizeAllowed = 14,
cudaFuncAttributeClusterSchedulingPolicyPreference = 15,
cudaFuncAttributeMax
};


/* group__CUDART__EXECUTION.html */
__host__ __device__ cudaError_t cudaFuncGetAttributes ( cudaFuncAttributes* attr, const void* func );
__host__ cudaError_t cudaFuncSetAttribute ( const void* func, cudaFuncAttribute attr, int value );
// Templated overload: real CUDA accepts any (function) pointer entry, so a typed
// __global__ kernel pointer binds without a const void* conversion.
template <class T>
__host__ cudaError_t cudaFuncSetAttribute ( T* entry, cudaFuncAttribute attr, int value );
__host__ cudaError_t cudaFuncSetSharedMemConfig ( const void* func, cudaSharedMemConfig config );
__device__ void* cudaGetParameterBuffer ( size_t alignment, size_t size );
__device__ void* cudaGetParameterBufferV2 ( void* func, dim3 gridDimension, dim3 blockDimension, unsigned int sharedMemSize );
__host__ cudaError_t cudaLaunchCooperativeKernel ( const void* func, dim3 gridDim, dim3 blockDim, void** args, size_t sharedMem, cudaStream_t stream );
__host__ cudaError_t cudaLaunchCooperativeKernelMultiDevice ( cudaLaunchParams* launchParamsList, unsigned int numDevices, unsigned int flags = 0 );
__host__ cudaError_t cudaLaunchHostFunc ( cudaStream_t stream, cudaHostFn_t fn, void* userData );
__host__ cudaError_t cudaLaunchKernel ( const void* func, dim3 gridDim, dim3 blockDim, void** args, size_t sharedMem, cudaStream_t stream );
__host__ cudaError_t cudaLaunchKernelExC ( const cudaLaunchConfig_t* config, const void* func, void** args );
__host__ cudaError_t cudaSetDoubleForDevice ( double* d );
__host__ cudaError_t cudaSetDoubleForHost ( double* d );
/* group__CUDART__DEVICE.html */
__host__ cudaError_t cudaChooseDevice ( int* device, const cudaDeviceProp* prop );
__host__ cudaError_t cudaDeviceFlushGPUDirectRDMAWrites ( cudaFlushGPUDirectRDMAWritesTarget target, cudaFlushGPUDirectRDMAWritesScope scope );
__host__ __device__ cudaError_t cudaDeviceGetAttribute ( int* value, cudaDeviceAttr attr, int device );
__host__ cudaError_t cudaDeviceGetByPCIBusId ( int* device, const char* pciBusId );
__host__ __device__ cudaError_t cudaDeviceGetCacheConfig ( cudaFuncCache ** pCacheConfig );
__host__ cudaError_t cudaDeviceGetDefaultMemPool ( cudaMemPool_t* memPool, int device );
__host__ __device__ cudaError_t cudaDeviceGetLimit ( size_t* pValue, cudaLimit limit );
__host__ cudaError_t cudaDeviceGetMemPool ( cudaMemPool_t* memPool, int device );
__host__ cudaError_t cudaDeviceGetNvSciSyncAttributes ( void* nvSciSyncAttrList, int device, int flags );
__host__ cudaError_t cudaDeviceGetP2PAttribute ( int* value, cudaDeviceP2PAttr attr, int srcDevice, int dstDevice );
__host__ cudaError_t cudaDeviceGetPCIBusId ( char* pciBusId, int len, int device );
__host__ __device__ cudaError_t cudaDeviceGetSharedMemConfig ( cudaSharedMemConfig ** pConfig );
__host__ cudaError_t cudaDeviceGetStreamPriorityRange ( int* leastPriority, int* greatestPriority );
__host__ cudaError_t cudaDeviceGetTexture1DLinearMaxWidth ( size_t* maxWidthInElements, const cudaChannelFormatDesc* fmtDesc, int device );
__host__ cudaError_t cudaDeviceReset ( void );
__host__ cudaError_t cudaDeviceSetCacheConfig ( cudaFuncCache cacheConfig );
__host__ cudaError_t cudaDeviceSetLimit ( cudaLimit limit, size_t value );
__host__ cudaError_t cudaDeviceSetMemPool ( int device, cudaMemPool_t memPool );
__host__ cudaError_t cudaDeviceSetSharedMemConfig ( cudaSharedMemConfig config );
__host__ __device__ cudaError_t cudaDeviceSynchronize ( void );
__host__ __device__ cudaError_t cudaGetDevice ( int* device );
__host__ __device__ cudaError_t cudaGetDeviceCount ( int* count );
__host__ cudaError_t cudaGetDeviceFlags ( unsigned int* flags );
__host__ cudaError_t cudaGetDeviceProperties ( cudaDeviceProp* prop, int device );
__host__ cudaError_t cudaIpcCloseMemHandle ( void* devPtr );
__host__ cudaError_t cudaIpcGetEventHandle ( cudaIpcEventHandle_t* handle, cudaEvent_t event );
__host__ cudaError_t cudaIpcGetMemHandle ( cudaIpcMemHandle_t* handle, void* devPtr );
__host__ cudaError_t cudaIpcOpenEventHandle ( cudaEvent_t* event, cudaIpcEventHandle_t handle );
__host__ cudaError_t cudaIpcOpenMemHandle ( void** devPtr, cudaIpcMemHandle_t handle, unsigned int flags );
__host__ cudaError_t cudaSetDevice ( int device );
__host__ cudaError_t cudaSetDeviceFlags ( unsigned int flags );
__host__ cudaError_t cudaSetValidDevices ( int* device_arr, int len );

extern __host__  __device__ cudaError_t cudaDeviceGetAttribute ( int* value, cudaDeviceAttr attr, int  device );

extern __host__ __device__ cudaError_t cudaGetLastError (void); 
extern __host__ __device__ const char* cudaGetErrorName (cudaError_t error);
extern __host__ __device__ const char* cudaGetErrorString (cudaError_t error);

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
extern __host__ __device__ cudaError_t cudaGetDevice ( int* device );


template <class T> __host__ cudaError_t cudaLaunchKernel( const T* func, dim3 gridDim, dim3 blockDim, void** args, size_t sharedMem = 0, cudaStream_t stream = 0 );
__host__ int cudaConfigureCall(dim3 gridSize, dim3 blockSize, size_t sharedSize = 0,
                      cudaStream_t stream = 0);

struct cudaExtent { size_t depth; size_t height; size_t width;};
typedef struct cudaExtent cudaExtent;

/* `cudaPitchedPtr` is a STRUCT in the CUDA runtime API (not a pointer
 * to one). Benchmarks expect `obj.ptr` member access, not `obj->ptr`.
 * The original `typedef cudaPitched* cudaPitchedPtr` was incorrect. */
struct cudaPitched {
  void *ptr;
  size_t pitch;
  size_t xsize;
  size_t ysize;
};
typedef struct cudaPitched cudaPitchedPtr;
extern __host__ cudaError_t cudaMemset (void* devPtr, int  value, size_t count);
/* extern "C" is load-bearing: clang <= 20 rejects a variadic __device__
 * function outright ("CUDA device code does not support variadic
 * functions") and exempts only a non-defining extern "C" printf. */
extern "C" __device__ int printf(const char* format, ...);
/* A device printf has no effect on memory the analysis sees, so a call
 * resolves to this empty body rather than to the bodiless declaration
 * above. A variadic template is allowed where a variadic function is not. */
template <typename... Args>
__device__ int printf(const char* format, Args... args) { return 0; }

struct cudaArray{};
typedef cudaArray * cudaArray_t;
typedef cudaArray * cudaArray_const_t;

struct cudaArrayMemoryRequirements {
size_t  alignment;
size_t  size;
};

struct cudaArraySparseProperties {
unsigned int  depth;
unsigned int  flags;
unsigned int  height;
unsigned int  miptailFirstLevel;
unsigned long long  miptailSize;
unsigned int  width;
};

struct cudaMipmappedArray {};
typedef cudaMipmappedArray * cudaMipmappedArray_t;

typedef cudaMipmappedArray * cudaMipmappedArray_const_t;

#define cudaMemAttachGlobal 0x01

enum cudaMemoryAdvise {
cudaMemAdviseSetReadMostly = 1,
cudaMemAdviseUnsetReadMostly = 2,
cudaMemAdviseSetPreferredLocation = 3,
cudaMemAdviseUnsetPreferredLocation = 4,
cudaMemAdviseSetAccessedBy = 5,
cudaMemAdviseUnsetAccessedBy = 6,
};

enum cudaMemRangeAttribute {
cudaMemRangeAttributeReadMostly = 1,
cudaMemRangeAttributePreferredLocation = 2,
cudaMemRangeAttributeAccessedBy = 3,
cudaMemRangeAttributeLastPrefetchLocation = 4,
};

struct cudaPos {
size_t  x;
size_t  y;
size_t  z;
};

struct cudaMemcpy3DParms {
cudaArray_t dstArray;
struct cudaPos dstPos;
cudaPitchedPtr dstPtr;
struct cudaExtent extent;
cudaMemcpyKind kind;
cudaArray_t srcArray;
struct cudaPos srcPos;
cudaPitchedPtr srcPtr;
};

struct cudaMemcpy3DPeerParms {
cudaArray_t dstArray;
int  dstDevice;
struct cudaPos dstPos;
cudaPitchedPtr dstPtr;
struct cudaExtent extent;
cudaArray_t srcArray;
int  srcDevice;
struct cudaPos srcPos;
cudaPitchedPtr srcPtr;
};

/* group__CUDART__MEMORY.html */

__host__ cudaError_t cudaArrayGetInfo ( cudaChannelFormatDesc* desc, cudaExtent* extent, unsigned int* flags, cudaArray_t array );
__host__ cudaError_t cudaArrayGetMemoryRequirements ( cudaArrayMemoryRequirements* memoryRequirements, cudaArray_t array, int device );
__host__ cudaError_t cudaArrayGetPlane ( cudaArray_t* pPlaneArray, cudaArray_t hArray, unsigned int planeIdx );
__host__ cudaError_t cudaArrayGetSparseProperties ( cudaArraySparseProperties* sparseProperties, cudaArray_t array );
__host__ __device__ cudaError_t cudaFree ( void* devPtr );
__host__ cudaError_t cudaFreeArray ( cudaArray_t array );
__host__ cudaError_t cudaFreeHost ( void* ptr );
__host__ cudaError_t cudaFreeMipmappedArray ( cudaMipmappedArray_t mipmappedArray );
__host__ cudaError_t cudaGetMipmappedArrayLevel ( cudaArray_t* levelArray, cudaMipmappedArray_const_t mipmappedArray, unsigned int level );
__host__ cudaError_t cudaGetSymbolAddress ( void** devPtr, const void* symbol );
__host__ cudaError_t cudaGetSymbolSize ( size_t* size, const void* symbol );
__host__ cudaError_t cudaHostAlloc ( void* pHost, size_t size, unsigned int flags );
__host__ cudaError_t cudaHostGetDevicePointer ( void* pDevice, void* pHost, unsigned int flags );
__host__ cudaError_t cudaHostGetFlags ( unsigned int* pFlags, void* pHost );
__host__ cudaError_t cudaHostRegister ( void* ptr, size_t size, unsigned int flags );
__host__ cudaError_t cudaHostUnregister ( void* ptr );
__host__ __device__ cudaError_t cudaMalloc ( void* devPtr, size_t size );
__host__ cudaError_t cudaMalloc3D ( cudaPitchedPtr* pitchedDevPtr, cudaExtent extent );
__host__ cudaError_t cudaMalloc3DArray ( cudaArray_t* array, const cudaChannelFormatDesc* desc, cudaExtent extent, unsigned int flags = 0 );
__host__ cudaError_t cudaMallocArray ( cudaArray_t* array, const cudaChannelFormatDesc* desc, size_t width, size_t height = 0, unsigned int flags = 0 );
__host__ cudaError_t cudaMallocHost ( void* ptr, size_t size );
__host__ cudaError_t cudaMallocManaged ( void* devPtr, size_t size, unsigned int flags = cudaMemAttachGlobal );
__host__ cudaError_t cudaMallocMipmappedArray ( cudaMipmappedArray_t* mipmappedArray, const cudaChannelFormatDesc* desc, cudaExtent extent, unsigned int numLevels, unsigned int flags = 0 );
__host__ cudaError_t cudaMallocPitch ( void* devPtr, size_t* pitch, size_t width, size_t height );
__host__ cudaError_t cudaMemAdvise ( const void* devPtr, size_t count, cudaMemoryAdvise advice, int device );
__host__ cudaError_t cudaMemGetInfo ( size_t* free, size_t* total );
__host__ cudaError_t cudaMemPrefetchAsync ( const void* devPtr, size_t count, int dstDevice, cudaStream_t stream = 0 );
__host__ cudaError_t cudaMemRangeGetAttribute ( void* data, size_t dataSize, cudaMemRangeAttribute attribute, const void* devPtr, size_t count );
__host__ cudaError_t cudaMemRangeGetAttributes ( void** data, size_t* dataSizes, cudaMemRangeAttribute ** attributes, size_t numAttributes, const void* devPtr, size_t count );
__host__ cudaError_t cudaMemcpy ( void* dst, const void* src, size_t count, cudaMemcpyKind kind );
__host__ cudaError_t cudaMemcpy2D ( void* dst, size_t dpitch, const void* src, size_t spitch, size_t width, size_t height, cudaMemcpyKind kind );
__host__ cudaError_t cudaMemcpy2DArrayToArray ( cudaArray_t dst, size_t wOffsetDst, size_t hOffsetDst, cudaArray_const_t src, size_t wOffsetSrc, size_t hOffsetSrc, size_t width, size_t height, cudaMemcpyKind kind = cudaMemcpyDeviceToDevice );
__host__ __device__ cudaError_t cudaMemcpy2DAsync ( void* dst, size_t dpitch, const void* src, size_t spitch, size_t width, size_t height, cudaMemcpyKind kind, cudaStream_t stream = 0 );
__host__ cudaError_t cudaMemcpy2DFromArray ( void* dst, size_t dpitch, cudaArray_const_t src, size_t wOffset, size_t hOffset, size_t width, size_t height, cudaMemcpyKind kind );
__host__ cudaError_t cudaMemcpy2DFromArrayAsync ( void* dst, size_t dpitch, cudaArray_const_t src, size_t wOffset, size_t hOffset, size_t width, size_t height, cudaMemcpyKind kind, cudaStream_t stream = 0 );
__host__ cudaError_t cudaMemcpy2DToArray ( cudaArray_t dst, size_t wOffset, size_t hOffset, const void* src, size_t spitch, size_t width, size_t height, cudaMemcpyKind kind );
__host__ cudaError_t cudaMemcpy2DToArrayAsync ( cudaArray_t dst, size_t wOffset, size_t hOffset, const void* src, size_t spitch, size_t width, size_t height, cudaMemcpyKind kind, cudaStream_t stream = 0 );
__host__ cudaError_t cudaMemcpy3D ( const cudaMemcpy3DParms* p );
__host__ __device__ cudaError_t cudaMemcpy3DAsync ( const cudaMemcpy3DParms* p, cudaStream_t stream = 0 );
__host__ cudaError_t cudaMemcpy3DPeer ( const cudaMemcpy3DPeerParms* p );
__host__ cudaError_t cudaMemcpy3DPeerAsync ( const cudaMemcpy3DPeerParms* p, cudaStream_t stream = 0 );
__host__ __device__ cudaError_t cudaMemcpyAsync ( void* dst, const void* src, size_t count, cudaMemcpyKind kind, cudaStream_t stream = 0 );
__host__ cudaError_t cudaMemcpyFromSymbol ( void* dst, const void* symbol, size_t count, size_t offset = 0, cudaMemcpyKind kind = cudaMemcpyDeviceToHost );
template <typename T>
__host__ cudaError_t cudaMemcpyFromSymbol ( void* dst, const T& symbol, size_t count, size_t offset = 0, cudaMemcpyKind kind = cudaMemcpyDeviceToHost );
template <typename T>
__host__ cudaError_t cudaMemcpyToSymbol ( const T& symbol, const void* src, size_t count, size_t offset = 0, cudaMemcpyKind kind = cudaMemcpyHostToDevice );
__host__ cudaError_t cudaMemcpyFromSymbolAsync ( void* dst, const void* symbol, size_t count, size_t offset, cudaMemcpyKind kind, cudaStream_t stream = 0 );
__host__ cudaError_t cudaMemcpyPeer ( void* dst, int dstDevice, const void* src, int srcDevice, size_t count );
__host__ cudaError_t cudaMemcpyPeerAsync ( void* dst, int dstDevice, const void* src, int srcDevice, size_t count, cudaStream_t stream = 0 );
__host__ cudaError_t cudaMemcpyToSymbol ( const void* symbol, const void* src, size_t count, size_t offset = 0, cudaMemcpyKind kind = cudaMemcpyHostToDevice );
__host__ cudaError_t cudaMemcpyToSymbolAsync ( const void* symbol, const void* src, size_t count, size_t offset, cudaMemcpyKind kind, cudaStream_t stream = 0 );
__host__ cudaError_t cudaMemset ( void* devPtr, int value, size_t count );
__host__ cudaError_t cudaMemset2D ( void* devPtr, size_t pitch, int value, size_t width, size_t height );
__host__ __device__ cudaError_t cudaMemset2DAsync ( void* devPtr, size_t pitch, int value, size_t width, size_t height, cudaStream_t stream = 0 );
__host__ cudaError_t cudaMemset3D ( cudaPitchedPtr pitchedDevPtr, int value, cudaExtent extent );
__host__ __device__ cudaError_t cudaMemset3DAsync ( cudaPitchedPtr pitchedDevPtr, int value, cudaExtent extent, cudaStream_t stream = 0 );
__host__ __device__ cudaError_t cudaMemsetAsync ( void* devPtr, int value, size_t count, cudaStream_t stream = 0 );
__host__ cudaError_t cudaMipmappedArrayGetMemoryRequirements ( cudaArrayMemoryRequirements* memoryRequirements, cudaMipmappedArray_t mipmap, int device );
__host__ cudaError_t cudaMipmappedArrayGetSparseProperties ( cudaArraySparseProperties* sparseProperties, cudaMipmappedArray_t mipmap );
__host__ cudaExtent make_cudaExtent ( size_t w, size_t h, size_t d );
__host__ cudaPitchedPtr make_cudaPitchedPtr ( void* d, size_t p, size_t xsz, size_t ysz );
__host__ cudaPos make_cudaPos ( size_t x, size_t y, size_t z );

/* group__CUDART__EVENT.html */
__host__ cudaError_t cudaEventCreate ( cudaEvent_t* event );
__host__ __device__ cudaError_t cudaEventCreateWithFlags ( cudaEvent_t* event, unsigned int flags );
__host__ __device__ cudaError_t cudaEventDestroy ( cudaEvent_t event );
__host__ cudaError_t cudaEventElapsedTime ( float* ms, cudaEvent_t start, cudaEvent_t end );
__host__ cudaError_t cudaEventQuery ( cudaEvent_t event );
__host__ __device__ cudaError_t cudaEventRecord ( cudaEvent_t event, cudaStream_t stream = 0 );
__host__ cudaError_t cudaEventRecordWithFlags ( cudaEvent_t event, cudaStream_t stream = 0, unsigned int flags = 0 );
__host__ cudaError_t cudaEventSynchronize ( cudaEvent_t event );

enum cudaMemAllocationType {
cudaMemAllocationTypeInvalid = 0x0,
cudaMemAllocationTypePinned = 0x1,
cudaMemAllocationTypeMax = 0x7FFFFFFF,
};

enum cudaMemAllocationHandleType {
cudaMemHandleTypeNone = 0x0,
cudaMemHandleTypePosixFileDescriptor = 0x1,
cudaMemHandleTypeWin32 = 0x2,
cudaMemHandleTypeWin32Kmt = 0x4,
};

enum cudaMemLocationType {
cudaMemLocationTypeInvalid = 0,
cudaMemLocationTypeDevice = 1,
};

struct cudaMemPoolPtrExportData {
};

struct cudaMemLocation {
int  id;
cudaMemLocationType type;
};

struct cudaMemPoolProps {
cudaMemAllocationType allocType;
cudaMemAllocationHandleType handleTypes;
struct cudaMemLocation location;
unsigned char  reserved[64];
void * win32SecurityAttributes;
};

enum cudaMemPoolAttr {
cudaMemPoolReuseFollowEventDependencies = 0x1,
cudaMemPoolReuseAllowOpportunistic = 0x2,
cudaMemPoolReuseAllowInternalDependencies = 0x3,
cudaMemPoolAttrReleaseThreshold = 0x4,
cudaMemPoolAttrReservedMemCurrent = 0x5,
cudaMemPoolAttrReservedMemHigh = 0x6,
cudaMemPoolAttrUsedMemCurrent = 0x7,
cudaMemPoolAttrUsedMemHigh = 0x8,
};

enum cudaMemAccessFlags {
cudaMemAccessFlagsProtNone = 0,
cudaMemAccessFlagsProtRead = 1,
cudaMemAccessFlagsProtReadWrite = 3,
};

struct cudaMemAccessDesc {
cudaMemAccessFlags flags;
struct cudaMemLocation location;
};
/* group__CUDART__MEMORY__POOLS.html */
__host__ cudaError_t cudaFreeAsync ( void* devPtr, cudaStream_t hStream );
__host__ cudaError_t cudaMallocAsync ( void* devPtr, size_t size, cudaStream_t hStream );
__host__ cudaError_t cudaMallocFromPoolAsync ( void* ptr, size_t size, cudaMemPool_t memPool, cudaStream_t stream );
__host__ cudaError_t cudaMemPoolCreate ( cudaMemPool_t* memPool, const cudaMemPoolProps* poolProps );
__host__ cudaError_t cudaMemPoolDestroy ( cudaMemPool_t memPool );
__host__ cudaError_t cudaMemPoolExportPointer ( cudaMemPoolPtrExportData* exportData, void* ptr );
__host__ cudaError_t cudaMemPoolExportToShareableHandle ( void* shareableHandle, cudaMemPool_t memPool, cudaMemAllocationHandleType handleType, unsigned int flags );
__host__ cudaError_t cudaMemPoolGetAccess ( cudaMemAccessFlags ** flags, cudaMemPool_t memPool, cudaMemLocation* location );
__host__ cudaError_t cudaMemPoolGetAttribute ( cudaMemPool_t memPool, cudaMemPoolAttr attr, void* value );
__host__ cudaError_t cudaMemPoolImportFromShareableHandle ( cudaMemPool_t* memPool, void* shareableHandle, cudaMemAllocationHandleType handleType, unsigned int flags );
__host__ cudaError_t cudaMemPoolImportPointer ( void** ptr, cudaMemPool_t memPool, cudaMemPoolPtrExportData* exportData );
__host__ cudaError_t cudaMemPoolSetAccess ( cudaMemPool_t memPool, const cudaMemAccessDesc* descList, size_t count );
__host__ cudaError_t cudaMemPoolSetAttribute ( cudaMemPool_t memPool, cudaMemPoolAttr attr, void* value );
__host__ cudaError_t cudaMemPoolTrimTo ( cudaMemPool_t memPool, size_t minBytesToKeep );

/* group__CUDART____VERSION.html */
__host__ cudaError_t cudaDriverGetVersion ( int* driverVersion );
__host__ __device__ cudaError_t cudaRuntimeGetVersion ( int* runtimeVersion );

struct CUexternalMemory_st{};
typedef CUexternalMemory_st * cudaExternalMemory_t;

struct CUexternalSemaphore_st{};
typedef CUexternalSemaphore_st * cudaExternalSemaphore_t;

struct cudaExternalMemoryBufferDesc {
unsigned int  flags;
unsigned long long  offset;
unsigned long long  size;
};

struct cudaExternalMemoryMipmappedArrayDesc {
struct cudaExtent extent;
unsigned int  flags;
struct cudaChannelFormatDesc formatDesc;
unsigned int  numLevels;
unsigned long long  offset;
};

enum cudaExternalMemoryHandleType {
cudaExternalMemoryHandleTypeOpaqueFd = 1,
cudaExternalMemoryHandleTypeOpaqueWin32 = 2,
cudaExternalMemoryHandleTypeOpaqueWin32Kmt = 3,
cudaExternalMemoryHandleTypeD3D12Heap = 4,
cudaExternalMemoryHandleTypeD3D12Resource = 5,
cudaExternalMemoryHandleTypeD3D11Resource = 6,
cudaExternalMemoryHandleTypeD3D11ResourceKmt = 7,
cudaExternalMemoryHandleTypeNvSciBuf = 8,
};

struct cudaExternalMemoryHandleDesc{
int  fd;
unsigned int  flags;
void * handle;
const void * name;
const void * nvSciBufObject;
unsigned long long  size;
cudaExternalMemoryHandleType type;
void*  win32;
};

enum cudaExternalSemaphoreHandleType {
cudaExternalSemaphoreHandleTypeOpaqueFd = 1,
cudaExternalSemaphoreHandleTypeOpaqueWin32 = 2,
cudaExternalSemaphoreHandleTypeOpaqueWin32Kmt = 3,
cudaExternalSemaphoreHandleTypeD3D12Fence = 4,
cudaExternalSemaphoreHandleTypeD3D11Fence = 5,
cudaExternalSemaphoreHandleTypeNvSciSync = 6,
cudaExternalSemaphoreHandleTypeKeyedMutex = 7,
cudaExternalSemaphoreHandleTypeKeyedMutexKmt = 8,
cudaExternalSemaphoreHandleTypeTimelineSemaphoreFd = 9,
cudaExternalSemaphoreHandleTypeTimelineSemaphoreWin32 = 10,
};

struct cudaExternalSemaphoreHandleDesc {
int  fd;
unsigned int  flags;
void * handle;
const void * name;
const void * nvSciSyncObj;
cudaExternalSemaphoreHandleType type;
void* win32;
};

struct cudaExternalSemaphoreSignalParams {
void * fence;
unsigned int  flags;
void * keyedMutex;
unsigned long long  value;
};

struct cudaExternalSemaphoreWaitParams {
void * fence;
unsigned int  flags;
unsigned long long  key;
void* keyedMutex;
unsigned int  timeoutMs;
unsigned long long  value;
};

/* group__CUDART__EXTRES__INTEROP.html */
__host__ cudaError_t cudaDestroyExternalMemory ( cudaExternalMemory_t extMem );
__host__ cudaError_t cudaDestroyExternalSemaphore ( cudaExternalSemaphore_t extSem );
__host__ cudaError_t cudaExternalMemoryGetMappedBuffer ( void** devPtr, cudaExternalMemory_t extMem, const cudaExternalMemoryBufferDesc* bufferDesc );
__host__ cudaError_t cudaExternalMemoryGetMappedMipmappedArray ( cudaMipmappedArray_t* mipmap, cudaExternalMemory_t extMem, const cudaExternalMemoryMipmappedArrayDesc* mipmapDesc );
__host__ cudaError_t cudaImportExternalMemory ( cudaExternalMemory_t* extMem_out, const cudaExternalMemoryHandleDesc* memHandleDesc );
__host__ cudaError_t cudaImportExternalSemaphore ( cudaExternalSemaphore_t* extSem_out, const cudaExternalSemaphoreHandleDesc* semHandleDesc );
__host__ cudaError_t cudaSignalExternalSemaphoresAsync ( const cudaExternalSemaphore_t* extSemArray, const cudaExternalSemaphoreSignalParams* paramsArray, unsigned int numExtSems, cudaStream_t stream = 0 );
__host__ cudaError_t cudaWaitExternalSemaphoresAsync ( const cudaExternalSemaphore_t* extSemArray, const cudaExternalSemaphoreWaitParams* paramsArray, unsigned int numExtSems, cudaStream_t stream = 0 );

enum cudaGraphMemAttributeType {
cudaGraphMemAttrUsedMemCurrent = 0x0,
cudaGraphMemAttrUsedMemHigh = 0x1,
cudaGraphMemAttrReservedMemCurrent = 0x2,
cudaGraphMemAttrReservedMemHigh = 0x3,
};

struct cudaExternalSemaphoreSignalNodeParams {
cudaExternalSemaphore_t* * extSemArray;
unsigned int  numExtSems;
cudaExternalSemaphoreSignalParams * paramsArray;
};

struct cudaExternalSemaphoreWaitNodeParams {
cudaExternalSemaphore_t* * extSemArray;
unsigned int  numExtSems;
cudaExternalSemaphoreWaitParams * paramsArray;
};

struct cudaHostNodeParams {
cudaHostFn_t fn;
void * userData;
};

struct cudaKernelNodeParams {
dim3  blockDim;
void * extra;
void * func;
dim3  gridDim;
void * kernelParams;
unsigned int  sharedMemBytes;
};

struct cudaMemAllocNodeParams {
size_t  accessDescCount;
cudaMemAccessDesc * accessDescs;
size_t  bytesize;
void * dptr;
struct cudaMemPoolProps poolProps;
};

struct cudaMemsetParams {
void * dst;
unsigned int  elementSize;
size_t  height;
size_t  pitch;
unsigned int  value;
size_t  width;
};

struct CUgraphExec_st {};
typedef CUgraphExec_st * cudaGraphExec_t;

enum cudaGraphExecUpdateResult {
cudaGraphExecUpdateSuccess = 0x0,
cudaGraphExecUpdateError = 0x1,
cudaGraphExecUpdateErrorTopologyChanged = 0x2,
cudaGraphExecUpdateErrorNodeTypeChanged = 0x3,
cudaGraphExecUpdateErrorFunctionChanged = 0x4,
cudaGraphExecUpdateErrorParametersChanged = 0x5,
cudaGraphExecUpdateErrorNotSupported = 0x6,
cudaGraphExecUpdateErrorUnsupportedFunctionChange = 0x7,
cudaGraphExecUpdateErrorAttributesChanged = 0x8,
};

#define cudaKernelNodeAttrID cudaLaunchAttributeID
#define cudaKernelNodeAttrValue cudaLaunchAttributeValue

enum cudaGraphNodeType {
cudaGraphNodeTypeKernel = 0x00,
cudaGraphNodeTypeMemcpy = 0x01,
cudaGraphNodeTypeMemset = 0x02,
cudaGraphNodeTypeHost = 0x03,
cudaGraphNodeTypeGraph = 0x04,
cudaGraphNodeTypeEmpty = 0x05,
cudaGraphNodeTypeWaitEvent = 0x06,
cudaGraphNodeTypeEventRecord = 0x07,
cudaGraphNodeTypeExtSemaphoreSignal = 0x08,
cudaGraphNodeTypeExtSemaphoreWait = 0x09,
cudaGraphNodeTypeMemAlloc = 0x0a,
cudaGraphNodeTypeMemFree = 0x0b,
cudaGraphNodeTypeCount,
};

struct CUuserObject_st{};
typedef CUuserObject_st * cudaUserObject_t;

/* group__CUDART__GRAPH.html */
__host__ cudaError_t cudaDeviceGetGraphMemAttribute ( int device, cudaGraphMemAttributeType attr, void* value );
__host__ cudaError_t cudaDeviceGraphMemTrim ( int device );
__host__ cudaError_t cudaDeviceSetGraphMemAttribute ( int device, cudaGraphMemAttributeType attr, void* value );
__host__ cudaError_t cudaGraphAddChildGraphNode ( cudaGraphNode_t* pGraphNode, cudaGraph_t graph, const cudaGraphNode_t* pDependencies, size_t numDependencies, cudaGraph_t childGraph );
__host__ cudaError_t cudaGraphAddDependencies ( cudaGraph_t graph, const cudaGraphNode_t* from, const cudaGraphNode_t* to, size_t numDependencies );
__host__ cudaError_t cudaGraphAddEmptyNode ( cudaGraphNode_t* pGraphNode, cudaGraph_t graph, const cudaGraphNode_t* pDependencies, size_t numDependencies );
__host__ cudaError_t cudaGraphAddEventRecordNode ( cudaGraphNode_t* pGraphNode, cudaGraph_t graph, const cudaGraphNode_t* pDependencies, size_t numDependencies, cudaEvent_t event );
__host__ cudaError_t cudaGraphAddEventWaitNode ( cudaGraphNode_t* pGraphNode, cudaGraph_t graph, const cudaGraphNode_t* pDependencies, size_t numDependencies, cudaEvent_t event );
__host__ cudaError_t cudaGraphAddExternalSemaphoresSignalNode ( cudaGraphNode_t* pGraphNode, cudaGraph_t graph, const cudaGraphNode_t* pDependencies, size_t numDependencies, const cudaExternalSemaphoreSignalNodeParams* nodeParams );
__host__ cudaError_t cudaGraphAddExternalSemaphoresWaitNode ( cudaGraphNode_t* pGraphNode, cudaGraph_t graph, const cudaGraphNode_t* pDependencies, size_t numDependencies, const cudaExternalSemaphoreWaitNodeParams* nodeParams );
__host__ cudaError_t cudaGraphAddHostNode ( cudaGraphNode_t* pGraphNode, cudaGraph_t graph, const cudaGraphNode_t* pDependencies, size_t numDependencies, const cudaHostNodeParams* pNodeParams );
__host__ cudaError_t cudaGraphAddKernelNode ( cudaGraphNode_t* pGraphNode, cudaGraph_t graph, const cudaGraphNode_t* pDependencies, size_t numDependencies, const cudaKernelNodeParams* pNodeParams );
__host__ cudaError_t cudaGraphAddMemAllocNode ( cudaGraphNode_t* pGraphNode, cudaGraph_t graph, const cudaGraphNode_t* pDependencies, size_t numDependencies, cudaMemAllocNodeParams* nodeParams );
__host__ cudaError_t cudaGraphAddMemFreeNode ( cudaGraphNode_t* pGraphNode, cudaGraph_t graph, const cudaGraphNode_t* pDependencies, size_t numDependencies, void* dptr );
__host__ cudaError_t cudaGraphAddMemcpyNode ( cudaGraphNode_t* pGraphNode, cudaGraph_t graph, const cudaGraphNode_t* pDependencies, size_t numDependencies, const cudaMemcpy3DParms* pCopyParams );
__host__ cudaError_t cudaGraphAddMemcpyNode1D ( cudaGraphNode_t* pGraphNode, cudaGraph_t graph, const cudaGraphNode_t* pDependencies, size_t numDependencies, void* dst, const void* src, size_t count, cudaMemcpyKind kind );
__host__ cudaError_t cudaGraphAddMemcpyNodeFromSymbol ( cudaGraphNode_t* pGraphNode, cudaGraph_t graph, const cudaGraphNode_t* pDependencies, size_t numDependencies, void* dst, const void* symbol, size_t count, size_t offset, cudaMemcpyKind kind );
__host__ cudaError_t cudaGraphAddMemcpyNodeToSymbol ( cudaGraphNode_t* pGraphNode, cudaGraph_t graph, const cudaGraphNode_t* pDependencies, size_t numDependencies, const void* symbol, const void* src, size_t count, size_t offset, cudaMemcpyKind kind );
__host__ cudaError_t cudaGraphAddMemsetNode ( cudaGraphNode_t* pGraphNode, cudaGraph_t graph, const cudaGraphNode_t* pDependencies, size_t numDependencies, const cudaMemsetParams* pMemsetParams );
__host__ cudaError_t cudaGraphChildGraphNodeGetGraph ( cudaGraphNode_t node, cudaGraph_t* pGraph );
__host__ cudaError_t cudaGraphClone ( cudaGraph_t* pGraphClone, cudaGraph_t originalGraph );
__host__ cudaError_t cudaGraphCreate ( cudaGraph_t* pGraph, unsigned int flags );
__host__ cudaError_t cudaGraphDebugDotPrint ( cudaGraph_t graph, const char* path, unsigned int flags );
__host__ cudaError_t cudaGraphDestroy ( cudaGraph_t graph );
__host__ cudaError_t cudaGraphDestroyNode ( cudaGraphNode_t node );
__host__ cudaError_t cudaGraphEventRecordNodeGetEvent ( cudaGraphNode_t node, cudaEvent_t* event_out );
__host__ cudaError_t cudaGraphEventRecordNodeSetEvent ( cudaGraphNode_t node, cudaEvent_t event );
__host__ cudaError_t cudaGraphEventWaitNodeGetEvent ( cudaGraphNode_t node, cudaEvent_t* event_out );
__host__ cudaError_t cudaGraphEventWaitNodeSetEvent ( cudaGraphNode_t node, cudaEvent_t event );
__host__ cudaError_t cudaGraphExecChildGraphNodeSetParams ( cudaGraphExec_t hGraphExec, cudaGraphNode_t node, cudaGraph_t childGraph );
__host__ cudaError_t cudaGraphExecDestroy ( cudaGraphExec_t graphExec );
__host__ cudaError_t cudaGraphExecEventRecordNodeSetEvent ( cudaGraphExec_t hGraphExec, cudaGraphNode_t hNode, cudaEvent_t event );
__host__ cudaError_t cudaGraphExecEventWaitNodeSetEvent ( cudaGraphExec_t hGraphExec, cudaGraphNode_t hNode, cudaEvent_t event );
__host__ cudaError_t cudaGraphExecExternalSemaphoresSignalNodeSetParams ( cudaGraphExec_t hGraphExec, cudaGraphNode_t hNode, const cudaExternalSemaphoreSignalNodeParams* nodeParams );
__host__ cudaError_t cudaGraphExecExternalSemaphoresWaitNodeSetParams ( cudaGraphExec_t hGraphExec, cudaGraphNode_t hNode, const cudaExternalSemaphoreWaitNodeParams* nodeParams );
__host__ cudaError_t cudaGraphExecHostNodeSetParams ( cudaGraphExec_t hGraphExec, cudaGraphNode_t node, const cudaHostNodeParams* pNodeParams );
__host__ cudaError_t cudaGraphExecKernelNodeSetParams ( cudaGraphExec_t hGraphExec, cudaGraphNode_t node, const cudaKernelNodeParams* pNodeParams );
__host__ cudaError_t cudaGraphExecMemcpyNodeSetParams ( cudaGraphExec_t hGraphExec, cudaGraphNode_t node, const cudaMemcpy3DParms* pNodeParams );
__host__ cudaError_t cudaGraphExecMemcpyNodeSetParams1D ( cudaGraphExec_t hGraphExec, cudaGraphNode_t node, void* dst, const void* src, size_t count, cudaMemcpyKind kind );
__host__ cudaError_t cudaGraphExecMemcpyNodeSetParamsFromSymbol ( cudaGraphExec_t hGraphExec, cudaGraphNode_t node, void* dst, const void* symbol, size_t count, size_t offset, cudaMemcpyKind kind );
__host__ cudaError_t cudaGraphExecMemcpyNodeSetParamsToSymbol ( cudaGraphExec_t hGraphExec, cudaGraphNode_t node, const void* symbol, const void* src, size_t count, size_t offset, cudaMemcpyKind kind );
__host__ cudaError_t cudaGraphExecMemsetNodeSetParams ( cudaGraphExec_t hGraphExec, cudaGraphNode_t node, const cudaMemsetParams* pNodeParams );
__host__ cudaError_t cudaGraphExecUpdate ( cudaGraphExec_t hGraphExec, cudaGraph_t hGraph, cudaGraphNode_t* hErrorNode_out, cudaGraphExecUpdateResult ** updateResult_out );
__host__ cudaError_t cudaGraphExternalSemaphoresSignalNodeGetParams ( cudaGraphNode_t hNode, cudaExternalSemaphoreSignalNodeParams* params_out );
__host__ cudaError_t cudaGraphExternalSemaphoresSignalNodeSetParams ( cudaGraphNode_t hNode, const cudaExternalSemaphoreSignalNodeParams* nodeParams );
__host__ cudaError_t cudaGraphExternalSemaphoresWaitNodeGetParams ( cudaGraphNode_t hNode, cudaExternalSemaphoreWaitNodeParams* params_out );
__host__ cudaError_t cudaGraphExternalSemaphoresWaitNodeSetParams ( cudaGraphNode_t hNode, const cudaExternalSemaphoreWaitNodeParams* nodeParams );
__host__ cudaError_t cudaGraphGetEdges ( cudaGraph_t graph, cudaGraphNode_t* from, cudaGraphNode_t* to, size_t* numEdges );
__host__ cudaError_t cudaGraphGetNodes ( cudaGraph_t graph, cudaGraphNode_t* nodes, size_t* numNodes );
__host__ cudaError_t cudaGraphGetRootNodes ( cudaGraph_t graph, cudaGraphNode_t* pRootNodes, size_t* pNumRootNodes );
__host__ cudaError_t cudaGraphHostNodeGetParams ( cudaGraphNode_t node, cudaHostNodeParams* pNodeParams );
__host__ cudaError_t cudaGraphHostNodeSetParams ( cudaGraphNode_t node, const cudaHostNodeParams* pNodeParams );
__host__ cudaError_t cudaGraphInstantiate ( cudaGraphExec_t* pGraphExec, cudaGraph_t graph, cudaGraphNode_t* pErrorNode, char* pLogBuffer, size_t bufferSize );
__host__ cudaError_t cudaGraphInstantiateWithFlags ( cudaGraphExec_t* pGraphExec, cudaGraph_t graph, unsigned long long flags );
__host__ cudaError_t cudaGraphKernelNodeCopyAttributes ( cudaGraphNode_t hSrc, cudaGraphNode_t hDst );
__host__ cudaError_t cudaGraphKernelNodeGetAttribute ( cudaGraphNode_t hNode, cudaKernelNodeAttrID attr, cudaKernelNodeAttrValue* value_out );
__host__ cudaError_t cudaGraphKernelNodeGetParams ( cudaGraphNode_t node, cudaKernelNodeParams* pNodeParams );
__host__ cudaError_t cudaGraphKernelNodeSetAttribute ( cudaGraphNode_t hNode, cudaKernelNodeAttrID attr, const cudaKernelNodeAttrValue* value );
__host__ cudaError_t cudaGraphKernelNodeSetParams ( cudaGraphNode_t node, const cudaKernelNodeParams* pNodeParams );
__host__ cudaError_t cudaGraphLaunch ( cudaGraphExec_t graphExec, cudaStream_t stream );
__host__ cudaError_t cudaGraphMemAllocNodeGetParams ( cudaGraphNode_t node, cudaMemAllocNodeParams* params_out );
__host__ cudaError_t cudaGraphMemFreeNodeGetParams ( cudaGraphNode_t node, void* dptr_out );
__host__ cudaError_t cudaGraphMemcpyNodeGetParams ( cudaGraphNode_t node, cudaMemcpy3DParms* pNodeParams );
__host__ cudaError_t cudaGraphMemcpyNodeSetParams ( cudaGraphNode_t node, const cudaMemcpy3DParms* pNodeParams );
__host__ cudaError_t cudaGraphMemcpyNodeSetParams1D ( cudaGraphNode_t node, void* dst, const void* src, size_t count, cudaMemcpyKind kind );
__host__ cudaError_t cudaGraphMemcpyNodeSetParamsFromSymbol ( cudaGraphNode_t node, void* dst, const void* symbol, size_t count, size_t offset, cudaMemcpyKind kind );
__host__ cudaError_t cudaGraphMemcpyNodeSetParamsToSymbol ( cudaGraphNode_t node, const void* symbol, const void* src, size_t count, size_t offset, cudaMemcpyKind kind );
__host__ cudaError_t cudaGraphMemsetNodeGetParams ( cudaGraphNode_t node, cudaMemsetParams* pNodeParams );
__host__ cudaError_t cudaGraphMemsetNodeSetParams ( cudaGraphNode_t node, const cudaMemsetParams* pNodeParams );
__host__ cudaError_t cudaGraphNodeFindInClone ( cudaGraphNode_t* pNode, cudaGraphNode_t originalNode, cudaGraph_t clonedGraph );
__host__ cudaError_t cudaGraphNodeGetDependencies ( cudaGraphNode_t node, cudaGraphNode_t* pDependencies, size_t* pNumDependencies );
__host__ cudaError_t cudaGraphNodeGetDependentNodes ( cudaGraphNode_t node, cudaGraphNode_t* pDependentNodes, size_t* pNumDependentNodes );
__host__ cudaError_t cudaGraphNodeGetEnabled ( cudaGraphExec_t hGraphExec, cudaGraphNode_t hNode, unsigned int* isEnabled );
__host__ cudaError_t cudaGraphNodeGetType ( cudaGraphNode_t node, cudaGraphNodeType ** pType );
__host__ cudaError_t cudaGraphNodeSetEnabled ( cudaGraphExec_t hGraphExec, cudaGraphNode_t hNode, unsigned int isEnabled );
__host__ cudaError_t cudaGraphReleaseUserObject ( cudaGraph_t graph, cudaUserObject_t object, unsigned int count = 1 );
__host__ cudaError_t cudaGraphRemoveDependencies ( cudaGraph_t graph, const cudaGraphNode_t* from, const cudaGraphNode_t* to, size_t numDependencies );
__host__ cudaError_t cudaGraphRetainUserObject ( cudaGraph_t graph, cudaUserObject_t object, unsigned int count = 1, unsigned int flags = 0 );
__host__ cudaError_t cudaGraphUpload ( cudaGraphExec_t graphExec, cudaStream_t stream );
__host__ cudaError_t cudaUserObjectCreate ( cudaUserObject_t* object_out, void* ptr, cudaHostFn_t destroy, unsigned int initialRefcount, unsigned int flags );
__host__ cudaError_t cudaUserObjectRelease ( cudaUserObject_t object, unsigned int count = 1 );
__host__ cudaError_t cudaUserObjectRetain ( cudaUserObject_t object, unsigned int count = 1 );

struct cudaGraphicsResource {};
typedef cudaGraphicsResource * cudaGraphicsResource_t;

/* group__CUDART__INTEROP.html */
__host__ cudaError_t cudaGraphicsMapResources ( int count, cudaGraphicsResource_t* resources, cudaStream_t stream = 0 );
__host__ cudaError_t cudaGraphicsResourceGetMappedMipmappedArray ( cudaMipmappedArray_t* mipmappedArray, cudaGraphicsResource_t resource );
__host__ cudaError_t cudaGraphicsResourceGetMappedPointer ( void** devPtr, size_t* size, cudaGraphicsResource_t resource );
__host__ cudaError_t cudaGraphicsResourceSetMapFlags ( cudaGraphicsResource_t resource, unsigned int flags );
__host__ cudaError_t cudaGraphicsSubResourceGetMappedArray ( cudaArray_t* array, cudaGraphicsResource_t resource, unsigned int arrayIndex, unsigned int mipLevel );
__host__ cudaError_t cudaGraphicsUnmapResources ( int count, cudaGraphicsResource_t* resources, cudaStream_t stream = 0 );
__host__ cudaError_t cudaGraphicsUnregisterResource ( cudaGraphicsResource_t resource );

/* group__CUDART__THREAD__DEPRECATED.html */
__host__ cudaError_t cudaThreadExit ( void );
__host__ cudaError_t cudaThreadGetCacheConfig ( cudaFuncCache ** pCacheConfig );
__host__ cudaError_t cudaThreadGetLimit ( size_t* pValue, cudaLimit limit );
__host__ cudaError_t cudaThreadSetCacheConfig ( cudaFuncCache cacheConfig );
__host__ cudaError_t cudaThreadSetLimit ( cudaLimit limit, size_t value );
__host__ cudaError_t cudaThreadSynchronize ( void );

/* group__CUDART__PEER.html */
__host__ cudaError_t cudaDeviceCanAccessPeer ( int* canAccessPeer, int device, int peerDevice );
__host__ cudaError_t cudaDeviceDisablePeerAccess ( int peerDevice );
__host__ cudaError_t cudaDeviceEnablePeerAccess ( int peerDevice, unsigned int flags );

typedef unsigned long long cudaTextureObject_t;

enum cudaResourceType {
cudaResourceTypeArray = 0x00,
cudaResourceTypeMipmappedArray = 0x01,
cudaResourceTypeLinear = 0x02,
cudaResourceTypePitch2D = 0x03,
};

struct cudaResourceDesc {
cudaArray_t array;
struct cudaChannelFormatDesc desc;
void * devPtr;
size_t  height;
cudaMipmappedArray_t mipmap;
size_t  pitchInBytes;
cudaResourceType resType;
size_t  sizeInBytes;
size_t  width;
};

enum cudaTextureAddressMode {
cudaAddressModeWrap = 0,
cudaAddressModeClamp = 1,
cudaAddressModeMirror = 2,
cudaAddressModeBorder = 3,
};

enum cudaTextureFilterMode {
cudaFilterModePoint = 0,
cudaFilterModeLinear = 1,
};

enum cudaTextureReadMode {
cudaReadModeElementType = 0,
cudaReadModeNormalizedFloat = 1,
};

enum cudaResourceViewFormat {
cudaResViewFormatNone = 0x00,
cudaResViewFormatUnsignedChar1 = 0x01,
cudaResViewFormatUnsignedChar2 = 0x02,
cudaResViewFormatUnsignedChar4 = 0x03,
cudaResViewFormatSignedChar1 = 0x04,
cudaResViewFormatSignedChar2 = 0x05,
cudaResViewFormatSignedChar4 = 0x06,
cudaResViewFormatUnsignedShort1 = 0x07,
cudaResViewFormatUnsignedShort2 = 0x08,
cudaResViewFormatUnsignedShort4 = 0x09,
cudaResViewFormatSignedShort1 = 0x0a,
cudaResViewFormatSignedShort2 = 0x0b,
cudaResViewFormatSignedShort4 = 0x0c,
cudaResViewFormatUnsignedInt1 = 0x0d,
cudaResViewFormatUnsignedInt2 = 0x0e,
cudaResViewFormatUnsignedInt4 = 0x0f,
cudaResViewFormatSignedInt1 = 0x10,
cudaResViewFormatSignedInt2 = 0x11,
cudaResViewFormatSignedInt4 = 0x12,
cudaResViewFormatHalf1 = 0x13,
cudaResViewFormatHalf2 = 0x14,
cudaResViewFormatHalf4 = 0x15,
cudaResViewFormatFloat1 = 0x16,
cudaResViewFormatFloat2 = 0x17,
cudaResViewFormatFloat4 = 0x18,
cudaResViewFormatUnsignedBlockCompressed1 = 0x19,
cudaResViewFormatUnsignedBlockCompressed2 = 0x1a,
cudaResViewFormatUnsignedBlockCompressed3 = 0x1b,
cudaResViewFormatUnsignedBlockCompressed4 = 0x1c,
cudaResViewFormatSignedBlockCompressed4 = 0x1d,
cudaResViewFormatUnsignedBlockCompressed5 = 0x1e,
cudaResViewFormatSignedBlockCompressed5 = 0x1f,
cudaResViewFormatUnsignedBlockCompressed6H = 0x20,
cudaResViewFormatSignedBlockCompressed6H = 0x21,
cudaResViewFormatUnsignedBlockCompressed7 = 0x22,
};

typedef void * cudaTextureDesc_v2;

struct cudaResourceViewDesc {
size_t  depth;
unsigned int  firstLayer;
unsigned int  firstMipmapLevel;
cudaResourceViewFormat format;
size_t  height;
unsigned int  lastLayer;
unsigned int  lastMipmapLevel;
size_t  width;
};

struct cudaTextureDesc {
cudaTextureAddressMode addressMode[3];
float  borderColor[4];
int  disableTrilinearOptimization;
cudaTextureFilterMode filterMode;
unsigned int  maxAnisotropy;
float  maxMipmapLevelClamp;
float  minMipmapLevelClamp;
cudaTextureFilterMode mipmapFilterMode;
float  mipmapLevelBias;
int  normalizedCoords;
cudaTextureReadMode readMode;
int  sRGB;
};

/* group__CUDART__TEXTURE__OBJECT.html */
__host__ cudaChannelFormatDesc cudaCreateChannelDesc ( int x, int y, int z, int w, cudaChannelFormatKind f );
__host__ cudaError_t cudaCreateTextureObject ( cudaTextureObject_t* pTexObject, const cudaResourceDesc* pResDesc, const cudaTextureDesc* pTexDesc, const cudaResourceViewDesc* pResViewDesc );
__host__ cudaError_t cudaCreateTextureObject_v2 ( cudaTextureObject_t* pTexObject, const cudaResourceDesc* pResDesc, const cudaTextureDesc_v2* pTexDesc, const cudaResourceViewDesc* pResViewDesc );
__host__ cudaError_t cudaDestroyTextureObject ( cudaTextureObject_t texObject );
__host__ cudaError_t cudaGetChannelDesc ( cudaChannelFormatDesc* desc, cudaArray_const_t array );
__host__ cudaError_t cudaGetTextureObjectResourceDesc ( cudaResourceDesc* pResDesc, cudaTextureObject_t texObject );
__host__ cudaError_t cudaGetTextureObjectResourceViewDesc ( cudaResourceViewDesc* pResViewDesc, cudaTextureObject_t texObject );
__host__ cudaError_t cudaGetTextureObjectTextureDesc ( cudaTextureDesc* pTexDesc, cudaTextureObject_t texObject );
__host__ cudaError_t cudaGetTextureObjectTextureDesc_v2 ( cudaTextureDesc_v2* pTexDesc, cudaTextureObject_t texObject );

/* group__CUDART__OCCUPANCY.html */
__host__ cudaError_t cudaOccupancyAvailableDynamicSMemPerBlock ( size_t* dynamicSmemSize, const void* func, int numBlocks, int blockSize );
__host__ __device__ cudaError_t cudaOccupancyMaxActiveBlocksPerMultiprocessor ( int* numBlocks, const void* func, int blockSize, size_t dynamicSMemSize );
// Templated overload: accepts a typed __global__ kernel pointer without a const void* cast.
template <class T>
__host__ __device__ cudaError_t cudaOccupancyMaxActiveBlocksPerMultiprocessor ( int* numBlocks, T* func, int blockSize, size_t dynamicSMemSize );
__host__ cudaError_t cudaOccupancyMaxActiveBlocksPerMultiprocessorWithFlags ( int* numBlocks, const void* func, int blockSize, size_t dynamicSMemSize, unsigned int flags );
__host__ cudaError_t cudaOccupancyMaxActiveClusters ( int* numClusters, const void* func, const cudaLaunchConfig_t* launchConfig );
__host__ cudaError_t cudaOccupancyMaxPotentialClusterSize ( int* clusterSize, const void* func, const cudaLaunchConfig_t* launchConfig );

typedef unsigned long long cudaSurfaceObject_t;

/* group__CUDART__SURFACE__OBJECT.html */
__host__ cudaError_t cudaCreateSurfaceObject ( cudaSurfaceObject_t* pSurfObject, const cudaResourceDesc* pResDesc );
__host__ cudaError_t cudaDestroySurfaceObject ( cudaSurfaceObject_t surfObject );
__host__ cudaError_t cudaGetSurfaceObjectResourceDesc ( cudaResourceDesc* pResDesc, cudaSurfaceObject_t surfObject );

/* group__CUDART__ERROR.html */
__host__ __device__ const char* cudaGetErrorName ( cudaError_t error );
__host__ __device__ const char* cudaGetErrorString ( cudaError_t error );
__host__ __device__ cudaError_t cudaGetLastError ( void );
__host__ __device__ cudaError_t cudaPeekAtLastError ( void );

#include "cuda_runtime.h"

namespace std {
  using ::exp;
  using ::expf;
  using ::log;
  using ::logf;
  using ::log2;
  using ::log2f;
  using ::log10;
  using ::log10f;
  using ::log1p;
  using ::pow;
  using ::powf;
  using ::sqrt;
  using ::sqrtf;
  using ::sqrtl;
  using ::cbrt;
  using ::cbrtf;
  using ::fabs;
  using ::fabsf;
  using ::fabsl;
  using ::fmod;
  using ::fmodf;
  using ::sin;
  using ::sinf;
  using ::cos;
  using ::cosf;
  using ::tan;
  using ::tanf;
  using ::asin;
  using ::asinf;
  using ::acos;
  using ::acosf;
  using ::atan;
  using ::atanf;
  using ::atan2;
  using ::atan2f;
  using ::sinh;
  using ::sinhf;
  using ::cosh;
  using ::coshf;
  using ::tanh;
  using ::tanhf;
  using ::ceil;
  using ::ceilf;
  using ::floor;
  using ::floorf;
  using ::fmax;
  using ::fmaxf;
  using ::fmin;
  using ::fminf;
  using ::round;
  using ::roundf;
  using ::lround;
  using ::lroundf;
  using ::trunc;
  using ::truncf;
  using ::rint;
  using ::rintf;
  using ::nearbyint;
  using ::nearbyintf;
  using ::isnan;
  using ::isinf;
  using ::isfinite;
  using ::signbit;
  using ::abs;
  using ::labs;
  using ::llabs;
  using ::frexp;
  using ::frexpf;
  using ::ldexp;
  using ::ldexpf;
  using ::expm1;
  using ::expm1f;
  using ::erf;
  using ::erff;
  using ::erfc;
  using ::erfcf;
  using ::lgamma;
  using ::lgammaf;
  using ::hypot;
  using ::hypotf;
  using ::sinpi;
  using ::sinpif;
  using ::cospi;
  using ::cospif;
  using ::remainder;
  using ::remainderf;
}

#endif /* CUDA_H */
