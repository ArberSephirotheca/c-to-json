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

template <typename T, int LOGICAL_WARP_THREADS = 32>
class WarpScan {
public:
    struct TempStorage {};
    __device__ WarpScan(TempStorage& temp_storage);
    __device__ void InclusiveSum(T input, T& output);
    __device__ void InclusiveSum(T input, T& output, T& warp_aggregate);
    __device__ void ExclusiveSum(T input, T& output);
    __device__ void ExclusiveSum(T input, T& output, T& warp_aggregate);
    template <typename ScanOp>
    __device__ void InclusiveScan(T input, T& output, ScanOp scan_op);
    template <typename ScanOp>
    __device__ void ExclusiveScan(T input, T& output, T initial_value, ScanOp scan_op);
    __device__ void Broadcast(T input, T& output, int src_lane);
};

template <typename T, int LOGICAL_WARP_THREADS = 32>
class WarpReduce {
public:
    struct TempStorage {};
    __device__ WarpReduce(TempStorage& temp_storage);
    __device__ T Sum(T input);
    template <typename ReductionOp>
    __device__ T Reduce(T input, ReductionOp op);
    __device__ T HeadSegmentedSum(T input, int head_flag);
    __device__ T TailSegmentedSum(T input, int tail_flag);
};

template <typename ValueType, typename ConversionOp, typename InputIteratorT,
          typename OffsetT = ptrdiff_t>
class TransformInputIterator {
public:
    __host__ __device__ TransformInputIterator(InputIteratorT input_itr, ConversionOp conv);
    __host__ __device__ ValueType operator[](OffsetT) const;
    __host__ __device__ ValueType operator*() const;
    __host__ __device__ TransformInputIterator& operator++();
    __host__ __device__ TransformInputIterator operator+(OffsetT) const;
    __host__ __device__ TransformInputIterator operator-(OffsetT) const;
};

template <typename ValueType, typename OffsetT = ptrdiff_t>
class CountingInputIterator {
public:
    /* Defined, with the counter as a member: the value it yields is what
     * ends up in an index, and a consumer that models these as calls gets
     * it only from a body. */
    ValueType val;
    __host__ __device__ CountingInputIterator(ValueType v) : val(v) {}
    __host__ __device__ ValueType operator[](OffsetT o) const { return val + o; }
    __host__ __device__ ValueType operator*() const { return val; }
    __host__ __device__ CountingInputIterator& operator++() { ++val; return *this; }
    __host__ __device__ CountingInputIterator operator+(OffsetT o) const { return CountingInputIterator(val + o); }
};

template <typename InputIteratorT, typename OffsetT = ptrdiff_t>
class ConstantInputIterator {
public:
    typedef typename InputIteratorT::value_type ValueType;
    ValueType val;
    __host__ __device__ ConstantInputIterator(ValueType v) : val(v) {}
};

namespace internal {
}

class DeviceScan {
public:
    template <typename It1, typename It2>
    static __host__ cudaError_t ExclusiveSum(void* d_temp_storage, size_t& temp_storage_bytes, It1 d_in, It2 d_out, int num_items);
    template <typename It1, typename It2>
    static __host__ cudaError_t InclusiveSum(void* d_temp_storage, size_t& temp_storage_bytes, It1 d_in, It2 d_out, int num_items);
    template <typename It1, typename It2, typename Op, typename T>
    static __host__ cudaError_t ExclusiveScan(void* d_temp_storage, size_t& temp_storage_bytes, It1 d_in, It2 d_out, Op op, T init, int num_items);
};

class DeviceReduce {
public:
    template <typename It1, typename It2, typename Op, typename T>
    static __host__ cudaError_t Reduce(void* d_temp_storage, size_t& temp_storage_bytes, It1 d_in, It2 d_out, int num_items, Op op, T init);
    template <typename It1, typename It2>
    static __host__ cudaError_t Sum(void* d_temp_storage, size_t& temp_storage_bytes, It1 d_in, It2 d_out, int num_items);
    template <typename It1, typename It2>
    static __host__ cudaError_t Min(void* d_temp_storage, size_t& temp_storage_bytes, It1 d_in, It2 d_out, int num_items);
    template <typename It1, typename It2>
    static __host__ cudaError_t Max(void* d_temp_storage, size_t& temp_storage_bytes, It1 d_in, It2 d_out, int num_items);
};

class DeviceRadixSort {
public:
    template <typename Key, typename Val>
    static __host__ cudaError_t SortPairs(void* d_temp_storage, size_t& temp_storage_bytes, const Key* d_keys_in, Key* d_keys_out, const Val* d_values_in, Val* d_values_out, int num_items);
    template <typename Key>
    static __host__ cudaError_t SortKeys(void* d_temp_storage, size_t& temp_storage_bytes, const Key* d_keys_in, Key* d_keys_out, int num_items);
};

class DeviceSelect {
public:
    template <typename It1, typename It2, typename It3, typename NumSelectedT>
    static __host__ cudaError_t Flagged(void* d_temp_storage, size_t& temp_storage_bytes, It1 d_in, It2 d_flags, It3 d_out, NumSelectedT* d_num_selected_out, int num_items);
    template <typename It1, typename It2, typename Pred, typename NumSelectedT>
    static __host__ cudaError_t If(void* d_temp_storage, size_t& temp_storage_bytes, It1 d_in, It2 d_out, NumSelectedT* d_num_selected_out, int num_items, Pred select_op);
    template <typename It1, typename It2, typename NumSelectedT>
    static __host__ cudaError_t Unique(void* d_temp_storage, size_t& temp_storage_bytes, It1 d_in, It2 d_out, NumSelectedT* d_num_selected_out, int num_items);
};

template <typename T, int BLOCK_DIM_X, typename BlockReduceAlgorithm = BLOCK_REDUCE_RAKING, int BLOCK_DIM_Y = 1, int BLOCK_DIM_Z = 1>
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
