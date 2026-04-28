#pragma once

namespace thrust {
  template <class T>
  struct device_ptr {
    typedef T value_type;
    typedef T element_type;
    typedef long difference_type;
    __host__ __device__ device_ptr();
    __host__ __device__ device_ptr(T*);
    template <class U> __host__ __device__ device_ptr(U*);
    __host__ __device__ T* get() const;
    __host__ __device__ T& operator*() const;
    __host__ __device__ T* operator->() const;
    __host__ __device__ T& operator[](size_t i) const;
    __host__ __device__ device_ptr& operator++();
    __host__ __device__ device_ptr& operator--();
    __host__ __device__ device_ptr operator++(int);
    __host__ __device__ device_ptr operator--(int);
    __host__ __device__ device_ptr operator+(long) const;
    __host__ __device__ device_ptr operator-(long) const;
    __host__ __device__ device_ptr& operator+=(long);
    __host__ __device__ device_ptr& operator-=(long);
    __host__ __device__ long operator-(const device_ptr&) const;
    __host__ __device__ bool operator==(const device_ptr&) const;
    __host__ __device__ bool operator!=(const device_ptr&) const;
    __host__ __device__ bool operator<(const device_ptr&) const;
    __host__ __device__ bool operator>(const device_ptr&) const;
  };
  template <class T> __host__ __device__ device_ptr<T> device_pointer_cast(T*);
  template <class T> __host__ __device__ T* raw_pointer_cast(const device_ptr<T>&);
}
