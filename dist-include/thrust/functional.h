#pragma once

namespace thrust {
  template <class T> struct plus      { __host__ __device__ T operator()(const T&, const T&) const; };
  template <class T> struct minus     { __host__ __device__ T operator()(const T&, const T&) const; };
  template <class T> struct multiplies{ __host__ __device__ T operator()(const T&, const T&) const; };
  template <class T> struct divides   { __host__ __device__ T operator()(const T&, const T&) const; };
  template <class T> struct modulus   { __host__ __device__ T operator()(const T&, const T&) const; };
  template <class T> struct negate    { __host__ __device__ T operator()(const T&) const; };
  template <class T> struct equal_to  { __host__ __device__ bool operator()(const T&, const T&) const; };
  template <class T> struct not_equal_to { __host__ __device__ bool operator()(const T&, const T&) const; };
  template <class T> struct less      { __host__ __device__ bool operator()(const T&, const T&) const; };
  template <class T> struct less_equal{ __host__ __device__ bool operator()(const T&, const T&) const; };
  template <class T> struct greater   { __host__ __device__ bool operator()(const T&, const T&) const; };
  template <class T> struct greater_equal { __host__ __device__ bool operator()(const T&, const T&) const; };
  template <class T> struct minimum   { __host__ __device__ T operator()(const T&, const T&) const; };
  template <class T> struct maximum   { __host__ __device__ T operator()(const T&, const T&) const; };
  template <class T> struct identity  { __host__ __device__ T operator()(const T&) const; };
  template <class T> struct logical_and { __host__ __device__ bool operator()(const T&, const T&) const; };
  template <class T> struct logical_or  { __host__ __device__ bool operator()(const T&, const T&) const; };
  template <class T> struct logical_not { __host__ __device__ bool operator()(const T&) const; };
  template <class T> struct bit_and { __host__ __device__ T operator()(const T&, const T&) const; };
  template <class T> struct bit_or  { __host__ __device__ T operator()(const T&, const T&) const; };
  template <class T> struct bit_xor { __host__ __device__ T operator()(const T&, const T&) const; };
  template <class T> struct unary_negate { __host__ __device__ bool operator()(const T&) const; };

  template <class T1, class T2 = T1, class R = T1> struct binary_function {
    typedef T1 first_argument_type;
    typedef T2 second_argument_type;
    typedef R result_type;
  };
  template <class T, class R = T> struct unary_function {
    typedef T argument_type;
    typedef R result_type;
  };
}
