// Minimal reproducer for the const-local propagation bug.
__global__ void K(int n) { (void)n; }

#define BLOCK_SIZE 256

void host(int numk) {
  const int dnum = numk * 1024;
  const int inum = dnum;
  const int iterations = numk + 1;

  dim3 threadsPerBlock(BLOCK_SIZE);
  dim3 blocksPerGrid((inum + BLOCK_SIZE - 1) / BLOCK_SIZE);

  for (int i = 0; i < iterations; i++)
    K<<<blocksPerGrid, threadsPerBlock>>>(dnum);
}
