namespace cub {


struct Max {
    template <typename T>
    __host__ __device__ T operator()(const T &a, const T &b) const {
        return (a > b) ? a : b;
    }
};

struct Min {
    template <typename T>
    __host__ __device__ T operator()(const T &a, const T &b) const {
        return (a < b) ? a : b;
    }
};

struct BLOCK_REDUCE_RAKING;
struct BLOCK_REDUCE_WARP_REDUCTIONS;
struct BLOCK_REDUCE_RAKING_COMMUTATIVE_ONLY;
struct BLOCK_SCAN_RAKING;
struct BLOCK_SCAN_WARP_SCANS;
struct BLOCK_LOAD_DIRECT;
struct BLOCK_LOAD_VECTORIZE;
struct BLOCK_STORE_DIRECT;
struct BLOCK_STORE_VECTORIZE;

template <int LOGICAL_WARP_THREADS>
class WarpScan {
public:
    struct TempStorage {};
    __device__ WarpScan(TempStorage& temp_storage);
    template <typename T>
    __device__ void InclusiveSum(T input, T& output);
    template <typename T>
    __device__ void ExclusiveSum(T input, T& output);
    template <typename T, typename ReductionOp>
    __device__ void InclusiveScan(T input, T& output, ReductionOp op);
};

template <int LOGICAL_WARP_THREADS>
class WarpReduce {
public:
    struct TempStorage {};
    __device__ WarpReduce(TempStorage& temp_storage);
    template <typename T>
    __device__ T Sum(T input);
    template <typename T, typename ReductionOp>
    __device__ T Reduce(T input, ReductionOp op);
};

template <typename InputIteratorT, typename ConversionOp>
class TransformInputIterator {
public:
    TransformInputIterator(InputIteratorT input_itr, ConversionOp conv);
};

class CountingInputIterator {
public:
    CountingInputIterator(int);
};

namespace internal {
}

template <typename T, int BLOCK_DIM_X, int BLOCK_DIM_Y = 1, int BLOCK_DIM_Z = 1, typename BlockReduceAlgorithm = BLOCK_REDUCE_RAKING>
class BlockReduce {
public:
    // Nested TempStorage struct for temporary storage allocation
    struct TempStorage {
        // Implementation-defined
    };

    // Constructor
    __device__ BlockReduce(TempStorage& temp_storage);

    // Reduction methods
    template <typename ReductionOp>
    __device__ T Reduce(T input, ReductionOp reduction_op);

    __device__ T Sum(T input);
    __device__ T Reduce(T input, cub::Max max_op);
    __device__ T Reduce(T input, cub::Min min_op);
   // __device__ T Reduce(T input, cub::ArgMax arg_max_op);
   // __device__ T Reduce(T input, cub::ArgMin arg_min_op);

    // Other methods for customized reductions
};

} // namespace cub
