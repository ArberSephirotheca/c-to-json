#pragma once
#include <vector>
#include <thrust/copy.h>
#include <thrust/fill.h>
#include <thrust/transform.h>
#include <thrust/reduce.h>
#include <thrust/extrema.h>

namespace thrust {
  template <class T> T* raw_pointer_cast(T*);
  template <class T> T* raw_pointer_cast(const T*);

  template <class U> struct host_vector;
  template <class T>
  struct device_vector {
    typedef T* iterator;
    typedef const T* const_iterator;
    typedef T value_type;
    device_vector();
    device_vector(size_t n);
    device_vector(size_t n, const T& value);
    device_vector(const device_vector&);
    template <class U> device_vector(const host_vector<U>&);
    template <class It> device_vector(It first, It last);
    device_vector& operator=(const device_vector&);
    template <class U> device_vector& operator=(const host_vector<U>&);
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
    void push_back(const T&);
    void pop_back();
    bool empty() const;
    size_t capacity() const;
    void reserve(size_t n);
    void shrink_to_fit();
    void swap(device_vector&);
    void assign(size_t n, const T& value);
    template <class It> void assign(It first, It last);
    T& front();
    T& back();
    const T& front() const;
    const T& back() const;
  };

}
