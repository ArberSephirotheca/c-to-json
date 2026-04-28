#pragma once
#include <thrust/execution_policy.h>
#include <thrust/functional.h>

namespace thrust {
  template <class It> __host__ __device__ void sequence(It first, It last);
  template <class It, class T> __host__ __device__ void sequence(It first, It last, T init);
  template <class It, class T> __host__ __device__ void sequence(It first, It last, T init, T step);
  template <class Policy, class It> __host__ __device__ void sequence(const Policy&, It first, It last);
  template <class Policy, class It, class T> __host__ __device__ void sequence(const Policy&, It first, It last, T init);
  template <class Policy, class It, class T> __host__ __device__ void sequence(const Policy&, It first, It last, T init, T step);
}
