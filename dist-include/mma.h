#pragma once

namespace nvcuda {
namespace wmma {

struct matrix_a {};
struct matrix_b {};
struct accumulator {};
struct row_major {};
struct col_major {};

enum layout_t {
  mem_row_major,
  mem_col_major
};

template <typename Use, int M, int N, int K, typename T,
          typename Layout = void>
struct fragment {
  T x[16];
  enum { num_elements = 16 };
  typedef T element_type;
  __device__ fragment();
};

/* Deliberately left as declarations. Both move a tile between memory and
 * the fragments, and the warp does it collectively: which cells a single
 * lane touches follows a distribution that is not part of the documented
 * interface. Any body would name the wrong cells, and naming the wrong
 * cells on a load can miss a real read-write race, so a caller is better
 * left visibly unresolvable than quietly modelled. */
template <typename Use, int M, int N, int K, typename T, typename Layout>
__device__ void load_matrix_sync(fragment<Use, M, N, K, T, Layout>& a,
                                  const T* mptr, unsigned ldm);

template <int M, int N, int K, typename T>
__device__ void load_matrix_sync(fragment<accumulator, M, N, K, T>& a,
                                  const T* mptr, unsigned ldm,
                                  layout_t layout);

template <int M, int N, int K, typename T>
__device__ void store_matrix_sync(T* mptr,
                                   const fragment<accumulator, M, N, K, T>& a,
                                   unsigned ldm,
                                   layout_t layout);

/* Carries a body so the stores into the fragment are visible to an
 * analysis walking this AST. A consumer that does not model a mutable
 * reference parameter cannot use it yet and will read it as it read the
 * bare declaration; one that does gains the whole fragment being
 * written. */
template <typename Use, int M, int N, int K, typename T, typename Layout, typename V>
__device__ void fill_fragment(fragment<Use, M, N, K, T, Layout>& a, const V& v) {
  for (int i = 0; i < a.num_elements; i++) a.x[i] = v;
}

template <int M, int N, int K, typename A, typename B, typename C,
          typename ALay, typename BLay>
/* Touches only fragments, so there is no cell outside them to record and
 * the body exists to stop the call being unresolvable. */
__device__ void mma_sync(fragment<accumulator, M, N, K, C>& d,
                          const fragment<matrix_a, M, N, K, A, ALay>& a,
                          const fragment<matrix_b, M, N, K, B, BLay>& b,
                          const fragment<accumulator, M, N, K, C>& c) {
  for (int i = 0; i < d.num_elements; i++) d.x[i] = c.x[i];
}

}  // namespace wmma
}  // namespace nvcuda
