#pragma once
#include <cuda.h>

/* In real CUDA, cuFloatComplex is `typedef float2 cuFloatComplex` and
 * cuDoubleComplex is `typedef double2 cuDoubleComplex`. Some
 * benchmarks (complex-cuda) define their own FloatComplex = float2 and
 * mix it with cuCabsf etc., so the two types must be the same. */
typedef float2 cuFloatComplex;
typedef double2 cuDoubleComplex;

__host__ __device__ float cuCrealf(cuFloatComplex z);
__host__ __device__ float cuCimagf(cuFloatComplex z);
__host__ __device__ double cuCreal(cuDoubleComplex z);
__host__ __device__ double cuCimag(cuDoubleComplex z);

__host__ __device__ cuFloatComplex cuConjf(cuFloatComplex);
__host__ __device__ cuDoubleComplex cuConj(cuDoubleComplex);
__host__ __device__ cuFloatComplex cuCmulf(cuFloatComplex, cuFloatComplex);
__host__ __device__ cuDoubleComplex cuCmul(cuDoubleComplex, cuDoubleComplex);
__host__ __device__ cuFloatComplex cuCdivf(cuFloatComplex, cuFloatComplex);
__host__ __device__ cuDoubleComplex cuCdiv(cuDoubleComplex, cuDoubleComplex);
__host__ __device__ cuFloatComplex cuCaddf(cuFloatComplex, cuFloatComplex);
__host__ __device__ cuDoubleComplex cuCadd(cuDoubleComplex, cuDoubleComplex);
__host__ __device__ cuFloatComplex cuCsubf(cuFloatComplex, cuFloatComplex);
__host__ __device__ cuDoubleComplex cuCsub(cuDoubleComplex, cuDoubleComplex);
__host__ __device__ float cuCabsf(cuFloatComplex);
__host__ __device__ double cuCabs(cuDoubleComplex);
__host__ __device__ cuFloatComplex cuCfmaf(cuFloatComplex, cuFloatComplex, cuFloatComplex);
__host__ __device__ cuDoubleComplex cuCfma(cuDoubleComplex, cuDoubleComplex, cuDoubleComplex);

__host__ __device__ cuFloatComplex make_cuFloatComplex(float, float);
__host__ __device__ cuDoubleComplex make_cuDoubleComplex(double, double);

typedef cuFloatComplex cuComplex;
__host__ __device__ cuComplex make_cuComplex(float, float);