#pragma once

namespace thrust {
  template <class T1, class T2> struct pair {
    T1 first;
    T2 second;
    __host__ __device__ pair();
    __host__ __device__ pair(const T1&, const T2&);
    template <class U1, class U2> __host__ __device__ pair(const pair<U1, U2>&);
  };
  template <class T1, class T2>
  __host__ __device__ pair<T1, T2> make_pair(const T1&, const T2&);
  template <class T1, class T2>
  __host__ __device__ bool operator==(const pair<T1, T2>&, const pair<T1, T2>&);
  template <class T1, class T2>
  __host__ __device__ bool operator!=(const pair<T1, T2>&, const pair<T1, T2>&);
  template <class T1, class T2>
  __host__ __device__ bool operator<(const pair<T1, T2>&, const pair<T1, T2>&);
}
