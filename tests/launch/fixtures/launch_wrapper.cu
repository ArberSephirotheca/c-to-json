// Repro for the template launch-wrapper pattern (llama.cpp's
// ggml_cuda_kernel_launch). The only `<<<...>>>` lives in a function
// template whose callee is a function-pointer parameter and whose grid /
// block are member reads on a by-reference struct parameter — nothing is
// resolvable at the chevron. The launch must instead be recovered at each
// call site: kernel from the first argument, grid/block/shmem from the
// struct built one line up, forwarded args in order, and host_function set
// to the wrapper's caller (not the wrapper itself).

struct kernel_launch_params {
    dim3 block_nums;
    dim3 block_dims;
    size_t shmem;
    cudaStream_t stream;
    kernel_launch_params(const dim3 & block_nums_, const dim3 & block_dims_,
                         const int shmem_, const cudaStream_t stream_)
        : block_nums(block_nums_), block_dims(block_dims_),
          shmem((size_t)shmem_), stream(stream_) {}
};

template <typename Kernel, typename... Args>
static void kernel_launch(Kernel kernel, const kernel_launch_params & lp,
                          Args &&... args) {
    kernel<<<lp.block_nums, lp.block_dims, lp.shmem, lp.stream>>>(args...);
}

#define BLOCK_SIZE 256
#define MAX_GRID 0x7FFFFFFF
#define MIN(a, b) ((a) < (b) ? (a) : (b))

__global__ void my_kernel(const float * x, float * dst, int n) {
    (void) x; (void) dst; (void) n;
}

// const launch_params (scale.cu shape): resolves.
void my_kernel_cuda(const float * x, float * dst, int n, cudaStream_t stream) {
    const int num_blocks = (n + BLOCK_SIZE - 1) / BLOCK_SIZE;
    const kernel_launch_params lp =
        kernel_launch_params(MIN(MAX_GRID, num_blocks), BLOCK_SIZE, 0, stream);
    kernel_launch(my_kernel, lp, x, dst, n);
}

// non-const launch_params built immediately before the call (fattn shape):
// still resolves — the value provably can't have changed before the launch.
void my_kernel_cuda_nonconst(const float * x, float * dst, int n,
                             cudaStream_t stream) {
    const int num_blocks = (n + BLOCK_SIZE - 1) / BLOCK_SIZE;
    kernel_launch_params lp =
        kernel_launch_params(MIN(MAX_GRID, num_blocks), BLOCK_SIZE, 0, stream);
    kernel_launch(my_kernel, lp, x, dst, n);
}

// non-const launch_params whose geometry is mutated before the call: the
// initialiser no longer characterises the value, so this must NOT resolve
// (a warning is emitted instead of a launch with stale geometry).
void my_kernel_cuda_mutated(const float * x, float * dst, int n,
                            cudaStream_t stream) {
    const int num_blocks = (n + BLOCK_SIZE - 1) / BLOCK_SIZE;
    kernel_launch_params lp =
        kernel_launch_params(MIN(MAX_GRID, num_blocks), BLOCK_SIZE, 0, stream);
    lp.block_dims = dim3(1, 1, 1);
    kernel_launch(my_kernel, lp, x, dst, n);
}
