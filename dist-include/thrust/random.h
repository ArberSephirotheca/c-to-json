#pragma once

namespace thrust {
  struct minstd_rand {
    minstd_rand();
    minstd_rand(int);
    unsigned int operator()();
    void seed(unsigned int);
  };
  struct default_random_engine {
    default_random_engine();
    default_random_engine(int);
    unsigned int operator()();
    void seed(unsigned int);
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
