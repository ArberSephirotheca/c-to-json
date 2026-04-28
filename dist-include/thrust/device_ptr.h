#pragma once

namespace thrust {
  template <class T>
  struct device_ptr {
    device_ptr();
    explicit device_ptr(T*);
    T* get() const;
    T& operator*() const;
    T* operator->() const;
    device_ptr& operator++();
    device_ptr operator+(int) const;
    device_ptr operator-(int) const;
  };
  template <class T> device_ptr<T> device_pointer_cast(T*);
}
