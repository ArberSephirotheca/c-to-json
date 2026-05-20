// Repro for the file-scope const dim3 / const int pattern (tpacf,
// miniWeather's `const int hs`). Both kinds should surface as
// const_bindings and the dim3 should resolve to its literal axes.
__global__ void K(int hs) { (void)hs; }

const dim3 grid(128, 128, 1);
const dim3 threads(128, 1, 1);
const int hs = 2;

void host() {
  K<<<grid, threads>>>(hs);
}
