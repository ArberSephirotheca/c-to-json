// Repro for the assign-as-init pattern (grrt / tridiagonal):
// a launch dim is built from non-const ints declared without an
// initialiser and assigned exactly once before the launch.
__global__ void K(int n) { (void)n; }

void host() {
  int BlockDimX, BlockDimY;
  BlockDimX = 100;
  BlockDimY = 1;
  dim3 BlockDim(BlockDimX, BlockDimY);
  K<<<1, BlockDim>>>(0);
}
