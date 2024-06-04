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
