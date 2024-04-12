#pragma once

__host__ __device__ float sinf(float);
__host__ __device__ float cosf(float);
__host__ __device__ double tan(double);
__host__ __device__ float rintf(float x);
__host__ __device__ float fmodf(float x, float y);
#define M_PI 3.14159265358979323846
#define INFINITY __builtin_inff()
