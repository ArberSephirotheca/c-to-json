#pragma once

namespace thrust {
  template <typename UnaryFunc, typename InputIter, typename ValueType = void, typename Reference = void>
  class transform_iterator {
  public:
    typedef ValueType value_type;
    /* The constructors are defined, with the wrapped iterator and the
     * function as members. operator* stays declared only: ValueType
     * defaults to void here, where real thrust deduces it, so a body
     * returning f(*it) would not compile once instantiated. */
    InputIter it;
    UnaryFunc f;
    __host__ __device__ transform_iterator() : it(), f() {}
    __host__ __device__ transform_iterator(InputIter i, UnaryFunc fn) : it(i), f(fn) {}
    __host__ __device__ ValueType operator*() const;
    __host__ __device__ transform_iterator& operator++() { ++it; return *this; }
  };
  template <typename UnaryFunc, typename InputIter>
  __host__ __device__ transform_iterator<UnaryFunc, InputIter> make_transform_iterator(InputIter, UnaryFunc);
}
