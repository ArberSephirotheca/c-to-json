namespace cooperative_groups {
	struct thread_group {
	  __device__ size_t size() const;
	  __device__ size_t thread_rank() const;
	  __device__ void sync() const;
	};
	struct thread_block : thread_group {
		__device__ dim3 group_index() const;
		__device__ dim3 thread_index() const;
	};
	typedef struct thread_group thread_group;
	extern __device__ thread_block this_thread_block(void);
	extern __device__ void wait(thread_group &tb);
	extern __device__ void sync(thread_block &tb);

	// http://www.irisa.fr/alf/downloads/collange/talks/collange_warp_synchronous_19.pdf
	template <unsigned int Size>
	struct thread_block_tile : public thread_group
	{
		__device__ void sync() const;
		__device__ unsigned int thread_rank() const;
		__device__ unsigned int size() const;
		// Shuffle collectives
		__device__ int shfl(int var, int srcRank) const;
		__device__ int shfl_down(int var, unsigned int delta) const;
		__device__ int shfl_up(int var, unsigned int delta) const;
		__device__ int shfl_xor(int var, unsigned int laneMask);
		// Vote collectives
		__device__ int any(int predicate) const;
		__device__ int all(int predicate) const;
		__device__ unsigned int ballot(int predicate);
		// Match collectives
		__device__ unsigned int match_any(int val);
		__device__ unsigned int match_all(int val, int &pred);
	};

	template <unsigned int Size> 
	extern __device__ thread_block_tile<Size> tiled_partition(const thread_group&);

}