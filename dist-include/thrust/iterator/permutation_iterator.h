#pragma once

namespace thrust {
  template <typename ElementIterator, typename IndexIterator>
  class permutation_iterator {
  public:
    __host__ __device__ permutation_iterator();
    __host__ __device__ permutation_iterator(ElementIterator, IndexIterator);
  };
  template <typename ElementIterator, typename IndexIterator>
  __host__ __device__ permutation_iterator<ElementIterator, IndexIterator>
  make_permutation_iterator(ElementIterator, IndexIterator);
}
