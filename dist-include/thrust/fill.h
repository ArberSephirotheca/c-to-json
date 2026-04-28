#pragma once
#include <thrust/execution_policy.h>
#include <thrust/functional.h>

namespace thrust {
  template <class It, class T>
  __host__ __device__ void fill(It first, It last, const T& value);
  template <class It, class T>
  __host__ __device__ It fill_n(It first, size_t n, const T& value);
  template <class ExecPolicy, class It, class T>
  __host__ __device__ void fill(ExecPolicy&, It first, It last, const T& value);
}
