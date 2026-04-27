#pragma once
__host__ __device__ double tan(double);
__host__ __device__ float rintf(float x);
__host__ __device__ float fmodf(float x, float y);
__host__ __device__ double fma(double x, double y, double z);
__host__ __device__ double log2(double x);
bool isfinite(double x);
bool isfinite(float x);
bool isfinite(long double x);
#define M_PI 3.14159265358979323846
#define INFINITY __builtin_inff()
