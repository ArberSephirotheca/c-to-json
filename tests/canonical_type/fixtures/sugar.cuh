#pragma once

struct S;

/* Three prototypes whose definitions in sugar_def.cu spell the same types
 * differently: a by-value parameter that gains a top-level const, a typedef
 * standing in for the type it aliases, and an elaborated struct name. */
__device__ void byval(int n);
__device__ void tdef(unsigned long n);
__device__ void sref(struct S *p);

/* Two functions the canonical type must keep apart. The qualifier in
 * `int *__restrict *` is not top-level, so it survives canonicalisation and
 * this stays distinct from `int **`. */
__device__ void nested(int *__restrict__ *p);
__device__ void plain(int **p);
