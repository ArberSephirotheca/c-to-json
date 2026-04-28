#pragma once
#include <thrust/execution_policy.h>
#include <thrust/pair.h>

namespace thrust {
  template <class It> __host__ __device__ It min_element(It first, It last);
  template <class It, class Cmp> __host__ __device__ It min_element(It first, It last, Cmp);
  template <class It> __host__ __device__ It max_element(It first, It last);
  template <class It, class Cmp> __host__ __device__ It max_element(It first, It last, Cmp);
  template <class It> __host__ __device__ pair<It, It> minmax_element(It first, It last);
  template <class It, class Cmp> __host__ __device__ pair<It, It> minmax_element(It first, It last, Cmp);
  template <class Policy, class It> __host__ __device__ It min_element(const Policy&, It first, It last);
  template <class Policy, class It> __host__ __device__ It max_element(const Policy&, It first, It last);
  template <class Policy, class It> __host__ __device__ pair<It, It> minmax_element(const Policy&, It first, It last);
}
