#pragma once

namespace thrust {
  struct minstd_rand {
    minstd_rand();
    minstd_rand(int);
    unsigned int operator()();
    void seed(unsigned int);
  };
  struct default_random_engine {
    __host__ __device__ default_random_engine();
    __host__ __device__ default_random_engine(unsigned int);
    __host__ __device__ default_random_engine(unsigned long);
    __host__ __device__ default_random_engine(int);
    __host__ __device__ unsigned int operator()();
    __host__ __device__ void seed(unsigned int);
    __host__ __device__ void discard(unsigned long long);
  };
  template <class T>
  struct uniform_real_distribution {
    uniform_real_distribution(T a = 0, T b = 1);
    template <class URNG> T operator()(URNG&);
  };
  template <class T = int>
  struct uniform_int_distribution {
    uniform_int_distribution(T a = 0, T b = 0);
    template <class URNG> T operator()(URNG&);
  };
}
