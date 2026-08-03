/* Two declarations that share a name and an arity and differ only in the
 * trailing const. The const is not written at the call site and is not
 * derivable from the receiver, so a consumer holding the name and the
 * receiver's type is left with an overload set of two and no way to choose
 * -- and a class offering a const and a non-const accessor produces one
 * such set per accessor. */
struct Acc {
  float *data_;
  __device__ float get(long i) { return data_[i]; }
  __device__ float get(long i) const { return data_[i]; }

  /* The same call written as an operator, which has always carried its
   * declaration: the two spellings should not be two different problems. */
  __device__ float operator[](long i) { return data_[i]; }

  /* A method under no overload set, and a field, both of which the name and
   * the receiver's type do settle between them. */
  __device__ float only(long i) { return data_[i]; }
};

/* The const overload, reached through a const receiver. */
__device__ float use_const(const Acc &a) { return a.get(0); }

__global__ void k(Acc r, float *out) {
  out[0] = r.get(0) + r[1] + r.only(2) + r.data_[3] + use_const(r);
}
