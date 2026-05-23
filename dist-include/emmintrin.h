/* SSE2 intrinsics stub. Same rationale as [xmmintrin.h]: corpus
   files (e.g. diamond's [simd.h]) include this conditionally on
   __SSE2__, which clang defines for the CUDA host side. They use
   the include for the type declarations, not for executing SIMD on
   the device. */

#pragma once

#include <xmmintrin.h>

typedef long long __m128i __attribute__((__vector_size__(16), __aligned__(16)));
typedef long long __m128i_u __attribute__((__vector_size__(16), __aligned__(1)));
typedef double __m128d __attribute__((__vector_size__(16), __aligned__(16)));
typedef double __m128d_u __attribute__((__vector_size__(16), __aligned__(1)));

static __inline__ __m128i __attribute__((__always_inline__, __nodebug__))
_mm_setzero_si128(void) { __m128i __r = {0}; return __r; }

static __inline__ __m128i __attribute__((__always_inline__, __nodebug__))
_mm_set1_epi8(char __b) { __m128i __r = {0}; return __r; }

static __inline__ __m128i __attribute__((__always_inline__, __nodebug__))
_mm_set1_epi16(short __w) { __m128i __r = {0}; return __r; }

static __inline__ __m128i __attribute__((__always_inline__, __nodebug__))
_mm_set1_epi32(int __i) { __m128i __r = {0}; return __r; }

static __inline__ __m128i __attribute__((__always_inline__, __nodebug__))
_mm_set1_epi64x(long long __q) { __m128i __r = {0}; return __r; }

static __inline__ __m128i __attribute__((__always_inline__, __nodebug__))
_mm_set_epi8(char b15, char b14, char b13, char b12, char b11, char b10,
             char b9, char b8, char b7, char b6, char b5, char b4,
             char b3, char b2, char b1, char b0)
{ __m128i __r = {0}; return __r; }

static __inline__ __m128i __attribute__((__always_inline__, __nodebug__))
_mm_set_epi16(short w7, short w6, short w5, short w4,
              short w3, short w2, short w1, short w0)
{ __m128i __r = {0}; return __r; }

static __inline__ __m128i __attribute__((__always_inline__, __nodebug__))
_mm_set_epi32(int e3, int e2, int e1, int e0)
{ __m128i __r = {0}; return __r; }

static __inline__ __m128i __attribute__((__always_inline__, __nodebug__))
_mm_load_si128(const __m128i *__p) { __m128i __r = {0}; return __r; }

static __inline__ __m128i __attribute__((__always_inline__, __nodebug__))
_mm_loadu_si128(const __m128i_u *__p) { __m128i __r = {0}; return __r; }

static __inline__ void __attribute__((__always_inline__, __nodebug__))
_mm_store_si128(__m128i *__p, __m128i __a) {}

static __inline__ void __attribute__((__always_inline__, __nodebug__))
_mm_storeu_si128(__m128i_u *__p, __m128i __a) {}

static __inline__ __m128i __attribute__((__always_inline__, __nodebug__))
_mm_and_si128(__m128i __a, __m128i __b) { return __a; }

static __inline__ __m128i __attribute__((__always_inline__, __nodebug__))
_mm_or_si128(__m128i __a, __m128i __b) { return __a; }

static __inline__ __m128i __attribute__((__always_inline__, __nodebug__))
_mm_xor_si128(__m128i __a, __m128i __b) { return __a; }

static __inline__ __m128i __attribute__((__always_inline__, __nodebug__))
_mm_cmpeq_epi8(__m128i __a, __m128i __b) { return __a; }

static __inline__ __m128i __attribute__((__always_inline__, __nodebug__))
_mm_cmpgt_epi8(__m128i __a, __m128i __b) { return __a; }

static __inline__ __m128i __attribute__((__always_inline__, __nodebug__))
_mm_min_epu8(__m128i __a, __m128i __b) { return __a; }

static __inline__ __m128i __attribute__((__always_inline__, __nodebug__))
_mm_max_epu8(__m128i __a, __m128i __b) { return __a; }

static __inline__ __m128i __attribute__((__always_inline__, __nodebug__))
_mm_adds_epu8(__m128i __a, __m128i __b) { return __a; }

static __inline__ __m128i __attribute__((__always_inline__, __nodebug__))
_mm_subs_epu8(__m128i __a, __m128i __b) { return __a; }

static __inline__ int __attribute__((__always_inline__, __nodebug__))
_mm_movemask_epi8(__m128i __a) { return 0; }

static __inline__ __m128i __attribute__((__always_inline__, __nodebug__))
_mm_slli_epi16(__m128i __a, int __c) { return __a; }

static __inline__ __m128i __attribute__((__always_inline__, __nodebug__))
_mm_srli_epi16(__m128i __a, int __c) { return __a; }

static __inline__ __m128i __attribute__((__always_inline__, __nodebug__))
_mm_slli_epi32(__m128i __a, int __c) { return __a; }

static __inline__ __m128i __attribute__((__always_inline__, __nodebug__))
_mm_srli_epi32(__m128i __a, int __c) { return __a; }
