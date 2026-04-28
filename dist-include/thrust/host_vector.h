#pragma once
#include <vector>

namespace thrust {
  template <class T>
  struct host_vector {
    typedef T* iterator;
    typedef const T* const_iterator;
    host_vector();
    host_vector(size_t n);
    host_vector(size_t n, const T& value);
    host_vector(const host_vector&);
    template <class It> host_vector(It first, It last);
    T& operator[](size_t i);
    const T& operator[](size_t i) const;
    T* data();
    const T* data() const;
    size_t size() const;
    void resize(size_t n);
    void resize(size_t n, const T& value);
    void push_back(const T&);
    void clear();
    iterator begin();
    iterator end();
    const_iterator begin() const;
    const_iterator end() const;
  };
}
