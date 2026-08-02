// A __device__ lambda passed to a kernel, reaching the launch record by
// each of the two routes that splice an expression into it.
template <typename F>
__global__ void apply(F f) { f(threadIdx.x); }

// Bound to a local first, so the lambda arrives via the const_bindings slot:
// the launch argument itself is only a DeclRefExpr to `store`.
void run_bound(int *out) {
  auto store = [=] __device__(int i) { out[0] = i; };
  apply<<<1, 32>>>(store);
}

// Written at the call site, so the lambda arrives via the args slot.
void run_inline(int *out) {
  apply<<<1, 32>>>([=] __device__(int i) { out[1] = i; });
}
