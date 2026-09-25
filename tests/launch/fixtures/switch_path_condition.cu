// Launches under a switch: each carries the case labels that reach it.
template <int N> __global__ void k(float *p) { p[threadIdx.x] = N; }
int f(int n);
#define LAUNCH(n) k<n><<<1, 1 << l>>>(p)
void basic(float *p, int n) { int l = f(n); switch (l) { case 1: k<1><<<1, 1 << l>>>(p); break; case 2: k<2><<<1, 1 << l>>>(p); break; } }
void fall(float *p, int n) { int l = f(n); switch (l) { case 0: LAUNCH(0); case 1: LAUNCH(1); case 2: case 3: LAUNCH(3); break; default: LAUNCH(9); } }
void dflt(float *p, int n) { int l = f(n); switch (l) { case 1: LAUNCH(1); break; default: LAUNCH(8); case 5: LAUNCH(5); break; case 6: break; } }
void nested(float *p, int n, int m) { int l = f(n); if (m > 0) { switch (l) { case 4: if (m < 9) LAUNCH(4); break; } } }
void duff(float *p, int n) { int l = f(n); switch (l) { case 0: do { LAUNCH(0); case 1: LAUNCH(1); } while (0); } }
