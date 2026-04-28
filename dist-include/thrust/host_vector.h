#pragma once
#include <vector>
/* Real thrust pulls many algorithm headers transitively through
 * host_vector.h. Mirror this so benchmarks that just `#include
 * <thrust/host_vector.h>` can also use thrust::copy etc. */
#include <thrust/copy.h>
#include <thrust/fill.h>
#include <thrust/transform.h>
#include <thrust/reduce.h>
#include <thrust/extrema.h>

namespace thrust {
  template <class U> struct device_vector;
  template <class T>
  struct host_vector {
    typedef T* iterator;
    typedef const T* const_iterator;
    typedef T value_type;
    host_vector();
    host_vector(size_t n);
    host_vector(size_t n, const T& value);
    host_vector(const host_vector&);
    template <class U> host_vector(const device_vector<U>&);
    template <class It> host_vector(It first, It last);
    host_vector& operator=(const host_vector&);
    template <class U> host_vector& operator=(const device_vector<U>&);
    T& operator[](size_t i);
    const T& operator[](size_t i) const;
    T* data();
    const T* data() const;
    size_t size() const;
    void resize(size_t n);
    void resize(size_t n, const T& value);
    void push_back(const T&);
    void pop_back();
    void clear();
    bool empty() const;
    size_t capacity() const;
    void reserve(size_t n);
    void shrink_to_fit();
    void swap(host_vector&);
    iterator begin();
    iterator end();
    const_iterator begin() const;
    const_iterator end() const;
    T& front();
    T& back();
    const T& front() const;
    const T& back() const;
  };
}
