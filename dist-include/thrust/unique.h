#pragma once
#include <thrust/execution_policy.h>
#include <thrust/functional.h>
#include <thrust/pair.h>

namespace thrust {
  template <class It> __host__ __device__ It unique(It first, It last);
  template <class It, class Pred> __host__ __device__ It unique(It first, It last, Pred);
  template <class Policy, class It> __host__ __device__ It unique(const Policy&, It first, It last);
  template <class It1, class It2>
  __host__ __device__ pair<It1, It2> unique_by_key(It1 keys_first, It1 keys_last, It2 values_first);
  template <class It1, class It2, class Pred>
  __host__ __device__ pair<It1, It2> unique_by_key(It1, It1, It2, Pred);
  template <class It1, class It2, class It3, class It4>
  __host__ __device__ pair<It3, It4> unique_by_key_copy(It1, It1, It2, It3, It4);
  template <class It1, class It2> __host__ __device__ It2 unique_copy(It1, It1, It2);
}
