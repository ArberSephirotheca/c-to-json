#pragma once
#include <thrust/execution_policy.h>
#include <thrust/functional.h>

namespace thrust {
  template <class It, class UnaryOp, class T, class BinaryOp>
  T transform_reduce(It first, It last, UnaryOp unary_op, T init, BinaryOp binary_op);
  template <class Policy, class It, class UnaryOp, class T, class BinaryOp>
  T transform_reduce(const Policy&, It first, It last, UnaryOp unary_op, T init, BinaryOp binary_op);
}
