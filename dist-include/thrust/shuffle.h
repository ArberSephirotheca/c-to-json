#pragma once
#include <thrust/execution_policy.h>

namespace thrust {
  template <class It, class URBG>
  __host__ __device__ void shuffle(It first, It last, URBG&& g);
  template <class Pol, class It, class URBG>
  __host__ __device__ void shuffle(const Pol&, It first, It last, URBG&& g);
}
