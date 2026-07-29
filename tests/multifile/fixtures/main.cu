#include "kernels.cuh"

/* The launch site. Its callee is declared here and defined in worker.cu, so
 * this file alone carries no body for `scale`. */
void run(float *out, const float *in, int n) {
  scale<<<(n + 255) / 256, 256>>>(out, in, n);
}
