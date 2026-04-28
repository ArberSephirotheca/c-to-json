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

template <typename Use, int M, int N, int K, typename T, typename Layout, typename V>
__device__ void fill_fragment(fragment<Use, M, N, K, T, Layout>& a, const V& v);

template <int M, int N, int K, typename A, typename B, typename C,
          typename ALay, typename BLay>
__device__ void mma_sync(fragment<accumulator, M, N, K, C>& d,
                          const fragment<matrix_a, M, N, K, A, ALay>& a,
                          const fragment<matrix_b, M, N, K, B, BLay>& b,
                          const fragment<accumulator, M, N, K, C>& c);

}  // namespace wmma
}  // namespace nvcuda
