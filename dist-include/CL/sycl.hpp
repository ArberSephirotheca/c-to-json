#pragma once

/* Minimal SYCL stub. Some HeCBench CUDA projects (e.g. lud-cuda)
 * accidentally include the shared `include/common.h` which pulls
 * `<CL/sycl.hpp>`. Provide just the access::mode / access::target
 * enums those headers reference. The kernels themselves are pure
 * CUDA; the SYCL types are only used in host-side typedefs that get
 * elaborated but never invoked. */

namespace cl {
namespace sycl {

namespace access {
  enum class mode {
    read = 1,
    write = 2,
    read_write = 3,
    discard_read_write = 4,
    discard_write = 5,
    atomic = 6,
  };
  enum class target {
    constant_buffer = 1,
    global_buffer = 2,
    local = 3,
    image = 4,
    host_buffer = 5,
    host_image = 6,
    image_array = 7,
  };
}

} // namespace sycl
} // namespace cl
