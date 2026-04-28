#pragma once

namespace thrust {
  template <class T> struct complex {
    __host__ __device__ complex();
    __host__ __device__ complex(const T& re);
    __host__ __device__ complex(const T& re, const T& im);
    __host__ __device__ T real() const;
    __host__ __device__ T imag() const;
    __host__ __device__ void real(T);
    __host__ __device__ void imag(T);
    __host__ __device__ complex& operator+=(const complex&);
    __host__ __device__ complex& operator-=(const complex&);
    __host__ __device__ complex& operator*=(const complex&);
    __host__ __device__ complex& operator/=(const complex&);
  };

  template <class T> __host__ __device__ complex<T> operator+(const complex<T>&, const complex<T>&);
  template <class T> __host__ __device__ complex<T> operator-(const complex<T>&, const complex<T>&);
  template <class T> __host__ __device__ complex<T> operator*(const complex<T>&, const complex<T>&);
  template <class T> __host__ __device__ complex<T> operator/(const complex<T>&, const complex<T>&);
  /* Mixed-scalar overloads: real CUDA's thrust::complex defines these
   * so users can write `re_scalar * cmplx` (e.g. tsne-cuda/nbodyfft.cu
   * does `float * complex<float>`). */
  template <class T> __host__ __device__ complex<T> operator+(const complex<T>&, const T&);
  template <class T> __host__ __device__ complex<T> operator+(const T&, const complex<T>&);
  template <class T> __host__ __device__ complex<T> operator-(const complex<T>&, const T&);
  template <class T> __host__ __device__ complex<T> operator-(const T&, const complex<T>&);
  template <class T> __host__ __device__ complex<T> operator*(const complex<T>&, const T&);
  template <class T> __host__ __device__ complex<T> operator*(const T&, const complex<T>&);
  template <class T> __host__ __device__ complex<T> operator/(const complex<T>&, const T&);
  template <class T> __host__ __device__ complex<T> operator/(const T&, const complex<T>&);
  template <class T> __host__ __device__ bool operator==(const complex<T>&, const complex<T>&);
  template <class T> __host__ __device__ bool operator!=(const complex<T>&, const complex<T>&);

  template <class T> __host__ __device__ T abs(const complex<T>&);
  template <class T> __host__ __device__ T arg(const complex<T>&);
  template <class T> __host__ __device__ T norm(const complex<T>&);
  template <class T> __host__ __device__ complex<T> conj(const complex<T>&);
  template <class T> __host__ __device__ T real(const complex<T>&);
  template <class T> __host__ __device__ T imag(const complex<T>&);
  template <class T> __host__ __device__ complex<T> exp(const complex<T>&);
  template <class T> __host__ __device__ complex<T> log(const complex<T>&);
  template <class T> __host__ __device__ complex<T> sqrt(const complex<T>&);
  template <class T> __host__ __device__ complex<T> polar(const T&, const T& = 0);
}
