#pragma once
#include <thrust/execution_policy.h>
#include <thrust/functional.h>
#include <cstddef>

namespace thrust {

template <class It, class T>
__host__ __device__ ptrdiff_t count(It, It, const T&);

template <class Policy, class It, class T>
__host__ __device__ ptrdiff_t count(const Policy&, It, It, const T&);

template <class It, class Pred>
__host__ __device__ ptrdiff_t count_if(It, It, Pred);

template <class Policy, class It, class Pred>
__host__ __device__ ptrdiff_t count_if(const Policy&, It, It, Pred);

}  // namespace thrust
