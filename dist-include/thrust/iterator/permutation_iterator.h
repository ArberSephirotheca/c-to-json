#pragma once

namespace thrust {
  template <typename ElementIterator, typename IndexIterator>
  class permutation_iterator {
  public:
    /* Defined, with the two iterators as members, so a consumer that models
     * constructors as calls knows what the iterator was built from. */
    ElementIterator elements;
    IndexIterator indices;
    __host__ __device__ permutation_iterator() : elements(), indices() {}
    __host__ __device__ permutation_iterator(ElementIterator e, IndexIterator i)
        : elements(e), indices(i) {}
  };
  template <typename ElementIterator, typename IndexIterator>
  __host__ __device__ permutation_iterator<ElementIterator, IndexIterator>
  make_permutation_iterator(ElementIterator, IndexIterator);
}
