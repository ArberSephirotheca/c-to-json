#pragma once
#include <thrust/execution_policy.h>
#include <thrust/functional.h>
/* Real thrust pulls these in transitively from transform_reduce.h
 * (logic-rewrite-cuda/balance.cu uses thrust::reduce, max_element,
 * copy_if without including their headers explicitly). */
#include <thrust/reduce.h>
#include <thrust/extrema.h>
#include <thrust/copy.h>

namespace thrust {
  template <class It, class UnaryOp, class T, class BinaryOp>
  T transform_reduce(It first, It last, UnaryOp unary_op, T init, BinaryOp binary_op);
  template <class Policy, class It, class UnaryOp, class T, class BinaryOp>
  T transform_reduce(const Policy&, It first, It last, UnaryOp unary_op, T init, BinaryOp binary_op);
}
