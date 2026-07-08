#pragma once

#include <cuda_fp16.h>

typedef enum cublasStatus_t{
    CUBLAS_STATUS_SUCCESS         =0,
    CUBLAS_STATUS_NOT_INITIALIZED =1,
    CUBLAS_STATUS_ALLOC_FAILED    =3,
    CUBLAS_STATUS_INVALID_VALUE   =7,
    CUBLAS_STATUS_ARCH_MISMATCH   =8,
    CUBLAS_STATUS_MAPPING_ERROR   =11,
    CUBLAS_STATUS_EXECUTION_FAILED=13,
    CUBLAS_STATUS_INTERNAL_ERROR  =14,
    CUBLAS_STATUS_NOT_SUPPORTED   =15,
    CUBLAS_STATUS_LICENSE_ERROR   =16
} cublasStatus_t;

typedef enum cublasMath_t {
  CUBLAS_DEFAULT_MATH = 0,
  CUBLAS_TENSOR_OP_MATH = 1,
  CUBLAS_PEDANTIC_MATH = 2,
  CUBLAS_TF32_TENSOR_OP_MATH = 3,
  CUBLAS_MATH_DISALLOW_REDUCED_PRECISION_REDUCTION = 16,
} cublasMath_t;

typedef enum cublasComputeType_t {
  CUBLAS_COMPUTE_16F = 64,           /* half - default */
  CUBLAS_COMPUTE_16F_PEDANTIC = 65,  /* half - pedantic */
  CUBLAS_COMPUTE_32F = 68,           /* float - default */
  CUBLAS_COMPUTE_32F_PEDANTIC = 69,  /* float - pedantic */
  CUBLAS_COMPUTE_32F_FAST_16F = 74,  /* float - fast, allows down-converting inputs to half or TF32 */
  CUBLAS_COMPUTE_32F_FAST_16BF = 75, /* float - fast, allows down-converting inputs to bfloat16 or TF32 */
  CUBLAS_COMPUTE_32F_FAST_TF32 = 77, /* float - fast, allows down-converting inputs to TF32 */
  CUBLAS_COMPUTE_64F = 70,           /* double - default */
  CUBLAS_COMPUTE_64F_PEDANTIC = 71,  /* double - pedantic */
  CUBLAS_COMPUTE_32I = 72,           /* signed 32-bit int - default */
  CUBLAS_COMPUTE_32I_PEDANTIC = 73,  /* signed 32-bit int - pedantic */
} cublasComputeType_t;

typedef enum cublasOperation_t {
    CUBLAS_OP_N = 0,
    CUBLAS_OP_T = 1,
    CUBLAS_OP_C = 2,
    CUBLAS_OP_HERMITAN = 2,
    CUBLAS_OP_CONJG = 3,
} cublasOperation_t;

typedef enum cublasFillMode_t {
    CUBLAS_FILL_MODE_LOWER = 0,
    CUBLAS_FILL_MODE_UPPER = 1,
    CUBLAS_FILL_MODE_FULL = 2,
} cublasFillMode_t;

typedef enum cublasDiagType_t {
    CUBLAS_DIAG_NON_UNIT = 0,
    CUBLAS_DIAG_UNIT = 1,
} cublasDiagType_t;

typedef enum cublasSideMode_t {
    CUBLAS_SIDE_LEFT = 0,
    CUBLAS_SIDE_RIGHT = 1,
} cublasSideMode_t;

typedef enum cublasPointerMode_t {
    CUBLAS_POINTER_MODE_HOST = 0,
    CUBLAS_POINTER_MODE_DEVICE = 1,
} cublasPointerMode_t;

typedef enum cublasAtomicsMode_t {
    CUBLAS_ATOMICS_NOT_ALLOWED = 0,
    CUBLAS_ATOMICS_ALLOWED = 1,
} cublasAtomicsMode_t;

typedef enum cublasGemmAlgo_t {
    CUBLAS_GEMM_DEFAULT = -1,
    CUBLAS_GEMM_DFALT = -1,
    CUBLAS_GEMM_DEFAULT_TENSOR_OP = 99,
} cublasGemmAlgo_t;

/* cudaDataType_t and the CUDA_R_/CUDA_C_ enumerators come from
 * <library_types.h> (kept in a shared header so cusparse, cusolver,
 * etc. can also use them). */
#include <library_types.h>

struct cublasContext;

typedef struct cublasContext* cublasHandle_t;

cublasStatus_t cublasCreate_v2(cublasHandle_t* handle);
cublasStatus_t cublasDestroy_v2(cublasHandle_t handle);
cublasStatus_t cublasSetMathMode(cublasHandle_t handle, cublasMath_t mode);
cublasStatus_t cublasSgemmStridedBatched(cublasHandle_t handle, cublasOperation_t transa,
    cublasOperation_t transb, int m, int n, int k, const float* alpha,
    const float* A, int lda, long long strideA, const float* B, int ldb, long long strideB,
    const float* beta, float* C, int ldc, long long strideC, int batchCount);
cublasStatus_t cublasStrsmBatched(cublasHandle_t handle, cublasSideMode_t side,
    cublasFillMode_t uplo, cublasOperation_t trans, cublasDiagType_t diag, int m, int n,
    const float* alpha, const float* const A[], int lda, float* const B[], int ldb, int batchCount);
cublasStatus_t cublasSgemmBatched(cublasHandle_t handle, cublasOperation_t transa,
    cublasOperation_t transb, int m, int n, int k, const float* alpha,
    const float* const Aarray[], int lda, const float* const Barray[], int ldb,
    const float* beta, float* const Carray[], int ldc, int batchCount);
cublasStatus_t cublasSetMatrix(int rows, int cols, int elemSize,
                               const void* A, int lda, void* B, int ldb);
cublasStatus_t cublasGetMatrix(int rows, int cols, int elemSize,
                               const void* A, int lda, void* B, int ldb);
cublasStatus_t cublasSetVector(int n, int elemSize, const void* x, int incx,
                               void* y, int incy);
cublasStatus_t cublasGetVector(int n, int elemSize, const void* x, int incx,
                               void* y, int incy);
cublasStatus_t cublasSetStream_v2(cublasHandle_t handle, void* streamId);
cublasStatus_t cublasGetStream_v2(cublasHandle_t handle, void* streamId);
cublasStatus_t cublasSetPointerMode_v2(cublasHandle_t, cublasPointerMode_t);
cublasStatus_t cublasGetPointerMode_v2(cublasHandle_t, cublasPointerMode_t*);

cublasStatus_t cublasSgemm(cublasHandle_t, cublasOperation_t, cublasOperation_t,
                           int, int, int, const float*, const float*, int,
                           const float*, int, const float*, float*, int);
cublasStatus_t cublasDgemm(cublasHandle_t, cublasOperation_t, cublasOperation_t,
                           int, int, int, const double*, const double*, int,
                           const double*, int, const double*, double*, int);
cublasStatus_t cublasSaxpy(cublasHandle_t, int, const float*,
                           const float*, int, float*, int);
cublasStatus_t cublasDaxpy(cublasHandle_t, int, const double*,
                           const double*, int, double*, int);
cublasStatus_t cublasScopy(cublasHandle_t, int, const float*, int, float*, int);
cublasStatus_t cublasDcopy(cublasHandle_t, int, const double*, int, double*, int);
cublasStatus_t cublasSscal(cublasHandle_t, int, const float*, float*, int);
cublasStatus_t cublasDscal(cublasHandle_t, int, const double*, double*, int);
cublasStatus_t cublasIsamax(cublasHandle_t, int, const float*, int, int*);
cublasStatus_t cublasIdamax(cublasHandle_t, int, const double*, int, int*);
cublasStatus_t cublasSdot(cublasHandle_t, int, const float*, int,
                          const float*, int, float*);
cublasStatus_t cublasDdot(cublasHandle_t, int, const double*, int,
                          const double*, int, double*);
cublasStatus_t cublasSnrm2(cublasHandle_t, int, const float*, int, float*);
cublasStatus_t cublasDnrm2(cublasHandle_t, int, const double*, int, double*);
cublasStatus_t cublasSgemv(cublasHandle_t, cublasOperation_t, int, int,
                           const float*, const float*, int, const float*, int,
                           const float*, float*, int);
cublasStatus_t cublasDgemv(cublasHandle_t, cublasOperation_t, int, int,
                           const double*, const double*, int, const double*, int,
                           const double*, double*, int);
cublasStatus_t cublasSgemmEx(cublasHandle_t, cublasOperation_t, cublasOperation_t,
                             int, int, int, const float*, const void*, int, int,
                             const void*, int, int, const float*,
                             void*, int, int);
// Variadic stubs: the Ex/BatchedEx gemms have many overloads/arg forms across cuBLAS
// versions; faial does not analyze these host calls, so accept any argument list.
cublasStatus_t cublasGemmEx(cublasHandle_t, ...);
cublasStatus_t cublasGemmBatchedEx(cublasHandle_t, ...);
cublasStatus_t cublasGemmStridedBatchedEx(cublasHandle_t, ...);

