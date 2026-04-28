#pragma once
#include <vector>

namespace thrust {
  template <class T> T* raw_pointer_cast(T*);
  template <class T> T* raw_pointer_cast(const T*);

  template <class T>
  struct device_vector {
    typedef T* iterator;
    typedef const T* const_iterator;
    device_vector();
    device_vector(size_t n);
    device_vector(size_t n, const T& value);
    device_vector(const device_vector&);
    template <class It> device_vector(It first, It last);
    T& operator[](size_t i);
    const T& operator[](size_t i) const;
    T* data();
    const T* data() const;
    size_t size() const;
    void resize(size_t n);
    void resize(size_t n, const T& value);
    void clear();
    iterator begin();
    iterator end();
    const_iterator begin() const;
    const_iterator end() const;
  };
}
