#include "ns.cuh"

/* The same entity, written inside the namespace braces instead. nvcc
 * compiles this and ns_out_of_line.cu interchangeably, so the dump must not
 * tell a consumer they are different functions. */
namespace N {
__global__ void k(int *out) { out[threadIdx.x] = threadIdx.x; }
}
