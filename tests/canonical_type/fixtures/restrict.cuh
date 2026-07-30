#pragma once

/* The prototype, without __restrict__. Included by both sources below, so
 * each of their trees holds its own copy of this declaration. */
__global__ void k(int *out);
