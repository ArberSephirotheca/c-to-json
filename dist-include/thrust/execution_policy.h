#pragma once

namespace thrust {
  struct device_execution_policy {};
  struct host_execution_policy {};
  /* Use constexpr globals so referencing thrust::device / thrust::seq /
   * etc. inside a __global__ kernel does not trip clang's "reference to
   * __host__ variable in __global__ function" check
   * (logic-rewrite-cuda/balance.cu:387). */
  constexpr device_execution_policy device{};
  constexpr host_execution_policy host{};
  constexpr device_execution_policy seq{};
  constexpr host_execution_policy par{};
}
