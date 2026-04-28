#pragma once
#include <thrust/execution_policy.h>
#include <thrust/functional.h>

namespace thrust {
  template <class It> void sort(It first, It last);
  template <class It, class Cmp> void sort(It first, It last, Cmp comp);
  template <class It1, class It2> void sort_by_key(It1 keys_first, It1 keys_last, It2 values_first);
  template <class It1, class It2, class Cmp>
  void sort_by_key(It1 keys_first, It1 keys_last, It2 values_first, Cmp comp);
  template <class It> void stable_sort(It first, It last);
  template <class It1, class It2> void stable_sort_by_key(It1, It1, It2);
}
