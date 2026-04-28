#pragma once
#include <thrust/execution_policy.h>
#include <thrust/functional.h>
/* Real thrust pulls these in transitively. logic-rewrite-cuda/balance.cu
 * relies on `thrust::sort` and `thrust::sequence` being visible without
 * explicit includes. */
#include <thrust/sort.h>
#include <thrust/sequence.h>

namespace thrust {
  template <class It, class OutIt> __host__ __device__ OutIt inclusive_scan(It first, It last, OutIt result);
  template <class It, class OutIt, class Op> __host__ __device__ OutIt inclusive_scan(It first, It last, OutIt result, Op op);
  template <class It, class OutIt> __host__ __device__ OutIt exclusive_scan(It first, It last, OutIt result);
  template <class It, class OutIt, class T> __host__ __device__ OutIt exclusive_scan(It first, It last, OutIt result, T init);
  template <class It, class OutIt, class T, class Op> __host__ __device__ OutIt exclusive_scan(It first, It last, OutIt result, T init, Op op);
  template <class Policy, class It, class OutIt> __host__ __device__ OutIt inclusive_scan(const Policy&, It first, It last, OutIt result);
  template <class Policy, class It, class OutIt, class Op> __host__ __device__ OutIt inclusive_scan(const Policy&, It first, It last, OutIt result, Op op);
  template <class Policy, class It, class OutIt> __host__ __device__ OutIt exclusive_scan(const Policy&, It first, It last, OutIt result);
  template <class Policy, class It, class OutIt, class T> __host__ __device__ OutIt exclusive_scan(const Policy&, It first, It last, OutIt result, T init);
  template <class It1, class It2, class It3>
  __host__ __device__ It3 inclusive_scan_by_key(It1 keys_first, It1 keys_last, It2 values_first, It3 result);
  template <class It1, class It2, class It3, class Pred>
  __host__ __device__ It3 inclusive_scan_by_key(It1, It1, It2, It3, Pred);
  template <class It1, class It2, class It3>
  __host__ __device__ It3 exclusive_scan_by_key(It1 keys_first, It1 keys_last, It2 values_first, It3 result);
}
