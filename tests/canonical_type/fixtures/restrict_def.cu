#include "restrict.cuh"

/* The definition adds __restrict__ to the parameter. It is a top-level
 * qualifier, so this and the prototype declare one function and clang joins
 * them into a single redeclaration chain -- but they print differently. */
__global__ void k(int *__restrict__ out) { out[threadIdx.x] = threadIdx.x; }
