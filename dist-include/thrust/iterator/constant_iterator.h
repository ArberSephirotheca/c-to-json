#pragma once

namespace thrust {
  template <typename T, typename Incrementable = long, typename System = void>
  class constant_iterator {
  public:
    typedef T value_type;
    typedef Incrementable difference_type;
    __host__ __device__ constant_iterator();
    __host__ __device__ constant_iterator(const T&);
    __host__ __device__ constant_iterator(const T&, Incrementable);
    __host__ __device__ T operator*() const;
    __host__ __device__ T operator[](Incrementable) const;
    __host__ __device__ constant_iterator& operator++();
    __host__ __device__ constant_iterator operator+(Incrementable) const;
  };
  template <typename T>
  __host__ __device__ constant_iterator<T> make_constant_iterator(const T&);
  /* Real thrust namespace also exposes `thrust::constant_iterator` as
   * a non-template typedef-friendly alias in some old code; keep
   * unqualified availability minimal. */
}
