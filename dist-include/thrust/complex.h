#pragma once

namespace thrust {
  template <class T> struct complex {
    /* Real thrust::complex stores the two parts; the shim does too, so
     * that the constructors below have somewhere to put their arguments.
     * A constructor modelled as a call to a bodiless function leaves the
     * members unknown, and an unknown that feeds an index costs the
     * analysis the index. */
    T x, y;
    __host__ __device__ complex() : x(), y() {}
    __host__ __device__ complex(const T& re) : x(re), y() {}
    __host__ __device__ complex(const T& re, const T& im) : x(re), y(im) {}
    __host__ __device__ T real() const { return x; }
    __host__ __device__ T imag() const { return y; }
    __host__ __device__ void real(T v) { x = v; }
    __host__ __device__ void imag(T v) { y = v; }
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
