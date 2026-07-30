#pragma once

/* The declaration, inside the namespace. Included by all three sources
 * below, so each of their trees holds its own copy. */
namespace N {
__global__ void k(int *out);
}
