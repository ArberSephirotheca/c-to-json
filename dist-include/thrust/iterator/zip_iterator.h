#pragma once
#include <thrust/tuple.h>

namespace thrust {
  template <class TupleType>
  struct zip_iterator {
    __host__ __device__ zip_iterator();
    __host__ __device__ explicit zip_iterator(const TupleType&);
    __host__ __device__ TupleType operator*() const;
    __host__ __device__ zip_iterator& operator++();
    __host__ __device__ zip_iterator operator+(int) const;
  };
  template <class TupleType>
  __host__ __device__ zip_iterator<TupleType> make_zip_iterator(const TupleType&);
  /* Variadic form: `make_zip_iterator(it1, it2, ...)` */
  template <class... Iterators>
  __host__ __device__ auto make_zip_iterator(Iterators... iters) -> zip_iterator<tuple<Iterators...>>;
}
