#ifndef __CUDA_COOPERATIVE_GROOPS_H__
#define __CUDA_COOPERATIVE_GROOPS_H__
// https://github.com/ROCm-Developer-Tools/hipamd/blob/develop/include/hip/amd_detail/amd_hip_cooperative_groups.h
// http://www.irisa.fr/alf/downloads/collange/talks/collange_warp_synchronous_19.pdf
namespace cooperative_groups {

  struct thread_group {
    __device__ size_t size() const;
    __device__ unsigned int cg_type() const;
    __device__ size_t thread_rank() const;
    __device__ bool is_valid() const;
    __device__ void sync() const;
  };

  struct multi_grid_group : public thread_group {
    __device__ size_t thread_rank() const;
    __device__ bool is_valid() const;
    __device__ void sync() const;
    __device__ size_t num_grids();
    __device__ size_t grid_rank();
  };

  struct grid_group : public thread_group {
    __device__ size_t thread_rank() const;
    __device__ bool is_valid() const;
    __device__ void sync() const;
  };

  struct thread_block : public thread_group {
    __device__ dim3 group_index();
    __device__ dim3 thread_index();
    __device__ uint32_t thread_rank() const;
    __device__ bool is_valid() const;
    __device__ void sync() const;
  };

  struct tiled_group : public thread_group {
    __device__ unsigned int size() const;
    __device__ unsigned int thread_rank() const;
    __device__ void sync() const;
  };

  struct coalesced_group : public thread_group {
    __device__ unsigned int size() const;
    __device__ unsigned int thread_rank() const;
    __device__ void sync() const;
    template <class T> __device__ T shfl(T var, int srcRank) const;
    template <class T> __device__ T shfl_down(T var, unsigned int lane_delta) const;
    template <class T> __device__ T shfl_up(T var, unsigned int lane_delta) const;
  };

  template <unsigned int Size>
  struct thread_block_tile : public thread_group {
    __device__ void sync() const;
    __device__ unsigned int thread_rank() const;
    __device__ unsigned int size() const;
    // Shuffle collectives
    template <class T> __device__ T shfl(T var, int srcRank) const;
    template <class T> __device__ T shfl_down(T var, unsigned int lane_delta) const;
    template <class T> __device__ T shfl_up(T var, unsigned int lane_delta) const;
    template <class T> __device__ T shfl_xor(T var, unsigned int laneMask) const;
    // Vote collectives
    __device__ int any(int predicate) const;
    __device__ int all(int predicate) const;
    __device__ unsigned int ballot(int predicate);
    // Match collectives
    __device__ unsigned int match_any(int val);
    __device__ unsigned int match_all(int val, int &pred);
  };

  __device__ multi_grid_group this_multi_grid();
  __device__ grid_group this_grid();
  __device__ thread_group tiled_partition(const thread_block& parent, unsigned int tile_size);
  __device__ tiled_group tiled_partition(const tiled_group& parent, unsigned int tile_size);
  __device__ thread_block this_thread_block(void);
  __device__ thread_block_tile<1> this_thread();
  __device__ coalesced_group coalesced_threads();
  __device__ coalesced_group tiled_partition(const coalesced_group& parent, unsigned int tile_size);
  __device__ void wait(thread_group &tb);
  __device__ void sync(thread_group &tb);
  __device__ void sync(thread_block &tb);
  __device__ bool is_valid(thread_block &tb);
  __device__ size_t group_size(thread_block const& g);
  __device__ size_t thread_rank(thread_block const& g);
  template <unsigned int Size> __device__ thread_block_tile<Size> tiled_partition(const thread_group&);
}
#endif /* __CUDA_COOPERATIVE_GROOPS_H__*/