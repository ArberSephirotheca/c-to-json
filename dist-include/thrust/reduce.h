#pragma once
#include <thrust/execution_policy.h>
#include <thrust/functional.h>

namespace thrust {
  template <class It> auto reduce(It first, It last) -> int;
  template <class It, class T> T reduce(It first, It last, T init);
  template <class It, class T, class BinaryOp> T reduce(It first, It last, T init, BinaryOp op);
  template <class Policy, class It> auto reduce(const Policy&, It first, It last) -> int;
  template <class Policy, class It, class T> T reduce(const Policy&, It first, It last, T init);
  template <class Policy, class It, class T, class BinaryOp>
  T reduce(const Policy&, It first, It last, T init, BinaryOp op);
  template <class Policy, class It1, class It2, class It3, class It4>
  void reduce_by_key(const Policy&, It1, It1, It2, It3, It4);
  template <class It1, class It2, class It3, class It4>
  void reduce_by_key(It1, It1, It2, It3, It4);
}
