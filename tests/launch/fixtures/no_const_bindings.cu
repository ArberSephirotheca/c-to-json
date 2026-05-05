__global__ void K(int n) { (void)n; }

void host(int numk) {
  K<<<numk, 256>>>(numk);
}
