/* Two lambdas written in one function. Their closures share a kind, a
 * scope, and -- at one signature -- everything their operator()
 * declarations carry: the same qualifier and the same canonical type. Only
 * where each was written separates them, which is what the type of a value
 * of the closure has always said and what its declaration did not. */
template <typename F> __global__ void run(F f) { f(threadIdx.x); }

void host(int *a, int *b) {
  auto first  = [=] __device__ (int i) { a[i] = i; };
  auto second = [=] __device__ (int i) { b[i] = i; };
  run<<<1, 32>>>(first);
  run<<<1, 32>>>(second);
}

/* A named class needs nothing here: its qualifier was already precise, and
 * carries template arguments where they apply. */
struct Named {
  __device__ void m(int i) { (void)i; }
};

template <class T> struct Tpl {
  __device__ void m(T i) { (void)i; }
};

__device__ void use(Named *n, Tpl<int> *t) {
  n->m(1);
  t->m(2);
}
