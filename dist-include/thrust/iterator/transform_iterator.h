#pragma once

namespace thrust {
  template <typename UnaryFunc, typename InputIter, typename ValueType = void, typename Reference = void>
  class transform_iterator {
  public:
    typedef ValueType value_type;
    __host__ __device__ transform_iterator();
    __host__ __device__ transform_iterator(InputIter, UnaryFunc);
    __host__ __device__ ValueType operator*() const;
    __host__ __device__ transform_iterator& operator++();
  };
  template <typename UnaryFunc, typename InputIter>
  __host__ __device__ transform_iterator<UnaryFunc, InputIter> make_transform_iterator(InputIter, UnaryFunc);
}
