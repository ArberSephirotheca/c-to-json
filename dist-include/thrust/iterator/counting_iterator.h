#pragma once

namespace thrust {
  template <typename Incrementable, typename System = void, typename Traversal = void, typename Difference = long>
  class counting_iterator {
  public:
    typedef Incrementable value_type;
    typedef Difference difference_type;
    /* Defined, not merely declared, with the counter as a member: the value
     * a counting iterator yields is what ends up in an index, and a consumer
     * that models these as calls gets it only from a body. */
    Incrementable count;
    __host__ __device__ counting_iterator() : count() {}
    __host__ __device__ counting_iterator(const Incrementable& c) : count(c) {}
    __host__ __device__ counting_iterator(const counting_iterator& o) : count(o.count) {}
    __host__ __device__ Incrementable operator*() const { return count; }
    __host__ __device__ Incrementable operator[](Difference d) const { return count + d; }
    __host__ __device__ counting_iterator& operator++() { ++count; return *this; }
    __host__ __device__ counting_iterator& operator--() { --count; return *this; }
    __host__ __device__ counting_iterator operator+(Difference d) const { return counting_iterator(count + d); }
    __host__ __device__ counting_iterator operator-(Difference d) const { return counting_iterator(count - d); }
    __host__ __device__ Difference operator-(const counting_iterator& o) const { return count - o.count; }
    __host__ __device__ bool operator==(const counting_iterator& o) const { return count == o.count; }
    __host__ __device__ bool operator!=(const counting_iterator& o) const { return count != o.count; }
    __host__ __device__ bool operator<(const counting_iterator& o) const { return count < o.count; }
  };
  template <typename Incrementable>
  __host__ __device__ counting_iterator<Incrementable> make_counting_iterator(Incrementable);
}
