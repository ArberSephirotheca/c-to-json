#pragma once
#include <thrust/execution_policy.h>
#include <thrust/functional.h>

namespace thrust {
  template <class It1, class It2>
  __host__ __device__ It2 copy(It1 first, It1 last, It2 result);
  template <class It1, class It2>
  __host__ __device__ It2 copy_n(It1 first, size_t n, It2 result);
  template <class It1, class It2, class Pred>
  __host__ __device__ It2 copy_if(It1 first, It1 last, It2 result, Pred pred);
  template <class It1, class It2, class It3, class Pred>
  __host__ __device__ It2 copy_if(It1 first, It1 last, It3 stencil, It2 result, Pred pred);
  template <class Policy, class It1, class It2>
  __host__ __device__ It2 copy(const Policy&, It1 first, It1 last, It2 result);
  template <class Policy, class It1, class It2, class Pred>
  __host__ __device__ It2 copy_if(const Policy&, It1, It1, It2, Pred);
  template <class Policy, class It1, class It2, class It3, class Pred>
  __host__ __device__ It2 copy_if(const Policy&, It1, It1, It3 stencil, It2, Pred);
  template <class Policy, class It1, class It2>
  __host__ __device__ It2 copy_n(const Policy&, It1, size_t n, It2);
}
