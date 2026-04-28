#pragma once

namespace thrust {
  template <typename Incrementable, typename System = void, typename Traversal = void, typename Difference = long>
  class counting_iterator {
  public:
    typedef Incrementable value_type;
    typedef Difference difference_type;
    __host__ __device__ counting_iterator();
    __host__ __device__ counting_iterator(const Incrementable&);
    __host__ __device__ counting_iterator(const counting_iterator&);
    __host__ __device__ Incrementable operator*() const;
    __host__ __device__ Incrementable operator[](Difference) const;
    __host__ __device__ counting_iterator& operator++();
    __host__ __device__ counting_iterator& operator--();
    __host__ __device__ counting_iterator operator+(Difference) const;
    __host__ __device__ counting_iterator operator-(Difference) const;
    __host__ __device__ Difference operator-(const counting_iterator&) const;
    __host__ __device__ bool operator==(const counting_iterator&) const;
    __host__ __device__ bool operator!=(const counting_iterator&) const;
    __host__ __device__ bool operator<(const counting_iterator&) const;
  };
  template <typename Incrementable>
  __host__ __device__ counting_iterator<Incrementable> make_counting_iterator(Incrementable);
}
