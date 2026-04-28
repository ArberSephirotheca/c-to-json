#pragma once
#include <thrust/execution_policy.h>
#include <thrust/functional.h>

namespace thrust {
  template <class It1, class It2, class UnaryOp>
  __host__ __device__ It2 transform(It1 first, It1 last, It2 result, UnaryOp op);
  template <class It1, class It2, class It3, class BinaryOp>
  __host__ __device__ It3 transform(It1 first1, It1 last1, It2 first2, It3 result, BinaryOp op);
  template <class Policy, class It1, class It2, class UnaryOp>
  __host__ __device__ It2 transform(const Policy&, It1 first, It1 last, It2 result, UnaryOp op);
  template <class Policy, class It1, class It2, class It3, class BinaryOp>
  __host__ __device__ It3 transform(const Policy&, It1, It1, It2, It3, BinaryOp);
}
