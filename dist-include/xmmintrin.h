/* SSE intrinsics stub. cu-to-json sees __SSE2__ defined when targeting
   CUDA (clang's host-side preprocessor inherits x86 features), so
   files that conditionally include this header still pull it in even
   though their SSE code paths are never executed by __global__
   kernels. We only need types and prototypes that satisfy clang's
   type-checker; the verifier looks at kernel bodies, not host SIMD. */

#pragma once

typedef float __m128 __attribute__((__vector_size__(16), __aligned__(16)));
typedef float __m128_u __attribute__((__vector_size__(16), __aligned__(1)));

#define _MM_SHUFFLE(z, y, x, w) (((z) << 6) | ((y) << 4) | ((x) << 2) | (w))

static __inline__ __m128 __attribute__((__always_inline__, __nodebug__))
_mm_load_ps(const float *__p) { __m128 __r = {0}; return __r; }

static __inline__ __m128 __attribute__((__always_inline__, __nodebug__))
_mm_load1_ps(const float *__p) { __m128 __r = {0}; return __r; }

static __inline__ __m128 __attribute__((__always_inline__, __nodebug__))
_mm_load_ps1(const float *__p) { __m128 __r = {0}; return __r; }

static __inline__ __m128 __attribute__((__always_inline__, __nodebug__))
_mm_loadu_ps(const float *__p) { __m128 __r = {0}; return __r; }

static __inline__ __m128 __attribute__((__always_inline__, __nodebug__))
_mm_setzero_ps(void) { __m128 __r = {0}; return __r; }

static __inline__ __m128 __attribute__((__always_inline__, __nodebug__))
_mm_set1_ps(float __w) { __m128 __r = {0}; return __r; }

static __inline__ __m128 __attribute__((__always_inline__, __nodebug__))
_mm_set_ps(float __z, float __y, float __x, float __w) { __m128 __r = {0}; return __r; }

static __inline__ __m128 __attribute__((__always_inline__, __nodebug__))
_mm_add_ps(__m128 __a, __m128 __b) { return __a; }

static __inline__ __m128 __attribute__((__always_inline__, __nodebug__))
_mm_sub_ps(__m128 __a, __m128 __b) { return __a; }

static __inline__ __m128 __attribute__((__always_inline__, __nodebug__))
_mm_mul_ps(__m128 __a, __m128 __b) { return __a; }

static __inline__ __m128 __attribute__((__always_inline__, __nodebug__))
_mm_div_ps(__m128 __a, __m128 __b) { return __a; }

static __inline__ __m128 __attribute__((__always_inline__, __nodebug__))
_mm_min_ps(__m128 __a, __m128 __b) { return __a; }

static __inline__ __m128 __attribute__((__always_inline__, __nodebug__))
_mm_max_ps(__m128 __a, __m128 __b) { return __a; }

static __inline__ void __attribute__((__always_inline__, __nodebug__))
_mm_store_ps(float *__p, __m128 __a) {}

static __inline__ void __attribute__((__always_inline__, __nodebug__))
_mm_storeu_ps(float *__p, __m128 __a) {}

static __inline__ __m128 __attribute__((__always_inline__, __nodebug__))
_mm_shuffle_ps(__m128 __a, __m128 __b, unsigned int __imm) { return __a; }
