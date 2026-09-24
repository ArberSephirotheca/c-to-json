#pragma once

namespace thrust {
  template <typename T, typename Incrementable = long, typename System = void>
  class constant_iterator {
  public:
    typedef T value_type;
    typedef Incrementable difference_type;
    /* Defined, with the constant and the position as members, so the value
     * the iterator yields reaches a consumer that models these as calls. */
    T value;
    Incrementable index;
    __host__ __device__ constant_iterator() : value(), index() {}
    __host__ __device__ constant_iterator(const T& v) : value(v), index() {}
    __host__ __device__ constant_iterator(const T& v, Incrementable i) : value(v), index(i) {}
    __host__ __device__ T operator*() const { return value; }
    __host__ __device__ T operator[](Incrementable) const { return value; }
    __host__ __device__ constant_iterator& operator++() { ++index; return *this; }
    __host__ __device__ constant_iterator operator+(Incrementable i) const { return constant_iterator(value, index + i); }
  };
  template <typename T>
  __host__ __device__ constant_iterator<T> make_constant_iterator(const T&);
  /* Real thrust namespace also exposes `thrust::constant_iterator` as
   * a non-template typedef-friendly alias in some old code; keep
   * unqualified availability minimal. */
}
