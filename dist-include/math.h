#pragma once
__host__ __device__ double tan(double);
__host__ __device__ float rintf(float x);
__host__ __device__ float fmodf(float x, float y);
__host__ __device__ double modf(double x, double* iptr);
__host__ __device__ float modff(float x, float* iptr);
__host__ __device__ double exp10(double x);
__host__ __device__ float exp10f(float x);
__host__ __device__ double fma(double x, double y, double z);
__host__ __device__ double log2(double x);
bool isfinite(double x);
bool isfinite(float x);
bool isfinite(long double x);
__host__ __device__ float nanf(const char *tagp);
__host__ __device__ double nan(const char *tagp);

#define M_PI 3.14159265358979323846
#define INFINITY __builtin_inff()
#define NAN __builtin_nanf("")
#define HUGE_VAL __builtin_huge_val()
#define HUGE_VALF __builtin_huge_valf()
