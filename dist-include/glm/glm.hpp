#pragma once
// Minimal stub for the glm vector/matrix library. Only the symbols
// referenced by HeCBench's voxelizer-cuda are provided. All members
// are __host__ __device__ so kernel code can use them.
#include <cstddef>

namespace glm {

template <class T>
struct tvec2 {
    T x, y;
    __host__ __device__ tvec2();
    __host__ __device__ tvec2(T, T);
    __host__ __device__ explicit tvec2(T);
    __host__ __device__ T& operator[](int);
    __host__ __device__ const T& operator[](int) const;
    __host__ __device__ tvec2 operator+(const tvec2&) const;
    __host__ __device__ tvec2 operator-(const tvec2&) const;
    __host__ __device__ tvec2 operator-() const;
    __host__ __device__ tvec2 operator*(const tvec2&) const;
    __host__ __device__ tvec2 operator*(T) const;
    __host__ __device__ tvec2 operator/(const tvec2&) const;
    __host__ __device__ tvec2 operator/(T) const;
};

template <class T>
struct tvec3 {
    T x, y, z;
    __host__ __device__ tvec3();
    __host__ __device__ tvec3(T, T, T);
    __host__ __device__ explicit tvec3(T);
    template <class U> __host__ __device__ tvec3(const tvec3<U>&);
    __host__ __device__ T& operator[](int);
    __host__ __device__ const T& operator[](int) const;
    __host__ __device__ tvec3 operator+(const tvec3&) const;
    __host__ __device__ tvec3 operator-(const tvec3&) const;
    __host__ __device__ tvec3 operator-() const;
    __host__ __device__ tvec3 operator*(const tvec3&) const;
    __host__ __device__ tvec3 operator*(T) const;
    __host__ __device__ tvec3 operator/(const tvec3&) const;
    __host__ __device__ tvec3 operator/(T) const;
};

using vec2  = tvec2<float>;
using vec3  = tvec3<float>;
using ivec3 = tvec3<int>;
using uvec3 = tvec3<unsigned int>;

template <class T> __host__ __device__ tvec3<T> max(const tvec3<T>&, const tvec3<T>&);
template <class T> __host__ __device__ T        max(T, T);
template <class T> __host__ __device__ tvec3<T> min(const tvec3<T>&, const tvec3<T>&);
template <class T> __host__ __device__ T        min(T, T);
template <class T> __host__ __device__ tvec3<T> clamp(const tvec3<T>&, const tvec3<T>&, const tvec3<T>&);
template <class T> __host__ __device__ T        clamp(T, T, T);
template <class T> __host__ __device__ tvec3<T> cross(const tvec3<T>&, const tvec3<T>&);
template <class T> __host__ __device__ T        dot(const tvec3<T>&, const tvec3<T>&);
template <class T> __host__ __device__ T        dot(const tvec2<T>&, const tvec2<T>&);
template <class T> __host__ __device__ tvec3<T> normalize(const tvec3<T>&);
template <class T> __host__ __device__ const T* value_ptr(const tvec3<T>&);
template <class T> __host__ __device__       T* value_ptr(tvec3<T>&);

}  // namespace glm
