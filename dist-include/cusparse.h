#pragma once

#include <library_types.h>

typedef enum cusparseStatus_t {
  CUSPARSE_STATUS_SUCCESS                   = 0,
  CUSPARSE_STATUS_NOT_INITIALIZED           = 1,
  CUSPARSE_STATUS_ALLOC_FAILED              = 2,
  CUSPARSE_STATUS_INVALID_VALUE             = 3,
  CUSPARSE_STATUS_ARCH_MISMATCH             = 4,
  CUSPARSE_STATUS_MAPPING_ERROR             = 5,
  CUSPARSE_STATUS_EXECUTION_FAILED          = 6,
  CUSPARSE_STATUS_INTERNAL_ERROR            = 7,
  CUSPARSE_STATUS_MATRIX_TYPE_NOT_SUPPORTED = 8,
  CUSPARSE_STATUS_NOT_SUPPORTED             = 9,
  CUSPARSE_STATUS_INSUFFICIENT_RESOURCES    = 10,
} cusparseStatus_t;

typedef enum cusparseOperation_t {
  CUSPARSE_OPERATION_NON_TRANSPOSE       = 0,
  CUSPARSE_OPERATION_TRANSPOSE           = 1,
  CUSPARSE_OPERATION_CONJUGATE_TRANSPOSE = 2,
} cusparseOperation_t;

typedef enum cusparseIndexType_t {
  CUSPARSE_INDEX_16U = 1,
  CUSPARSE_INDEX_32I = 2,
  CUSPARSE_INDEX_64I = 3,
} cusparseIndexType_t;

typedef enum cusparseIndexBase_t {
  CUSPARSE_INDEX_BASE_ZERO = 0,
  CUSPARSE_INDEX_BASE_ONE  = 1,
} cusparseIndexBase_t;

typedef enum cusparseSpMVAlg_t {
  CUSPARSE_SPMV_ALG_DEFAULT = 0,
  CUSPARSE_SPMV_COO_ALG1    = 1,
  CUSPARSE_SPMV_CSR_ALG1    = 2,
  CUSPARSE_SPMV_CSR_ALG2    = 3,
  CUSPARSE_SPMV_COO_ALG2    = 4,
} cusparseSpMVAlg_t;

typedef enum cusparseSpMMAlg_t {
  CUSPARSE_SPMM_ALG_DEFAULT = 0,
} cusparseSpMMAlg_t;

typedef enum cusparseOrder_t {
  CUSPARSE_ORDER_COL = 1,
  CUSPARSE_ORDER_ROW = 2,
} cusparseOrder_t;

struct cusparseContext;
typedef struct cusparseContext* cusparseHandle_t;
struct cusparseSpMatDescr;
typedef struct cusparseSpMatDescr* cusparseSpMatDescr_t;
struct cusparseDnVecDescr;
typedef struct cusparseDnVecDescr* cusparseDnVecDescr_t;
struct cusparseDnMatDescr;
typedef struct cusparseDnMatDescr* cusparseDnMatDescr_t;

cusparseStatus_t cusparseCreate(cusparseHandle_t* handle);
cusparseStatus_t cusparseDestroy(cusparseHandle_t handle);
const char* cusparseGetErrorString(cusparseStatus_t status);
cusparseStatus_t cusparseSetStream(cusparseHandle_t handle, void* streamId);

cusparseStatus_t cusparseCreateCoo(cusparseSpMatDescr_t* spMatDescr,
                                    long rows, long cols, long nnz,
                                    void* cooRowInd, void* cooColInd,
                                    void* cooValues, cusparseIndexType_t cooIdxType,
                                    cusparseIndexBase_t idxBase, int valueType);
cusparseStatus_t cusparseCreateCsr(cusparseSpMatDescr_t* spMatDescr,
                                    long rows, long cols, long nnz,
                                    void* csrRowOffsets, void* csrColInd,
                                    void* csrValues,
                                    cusparseIndexType_t csrRowOffsetsType,
                                    cusparseIndexType_t csrColIndType,
                                    cusparseIndexBase_t idxBase, int valueType);
cusparseStatus_t cusparseDestroySpMat(cusparseSpMatDescr_t spMatDescr);

cusparseStatus_t cusparseCreateDnVec(cusparseDnVecDescr_t* dnVecDescr,
                                      long size, void* values, int valueType);
cusparseStatus_t cusparseDestroyDnVec(cusparseDnVecDescr_t dnVecDescr);

cusparseStatus_t cusparseSpMV(cusparseHandle_t handle,
                               cusparseOperation_t opA,
                               const void* alpha,
                               cusparseSpMatDescr_t matA,
                               cusparseDnVecDescr_t vecX,
                               const void* beta,
                               cusparseDnVecDescr_t vecY,
                               int computeType,
                               cusparseSpMVAlg_t alg,
                               void* externalBuffer);
cusparseStatus_t cusparseSpMV_bufferSize(cusparseHandle_t handle,
                                          cusparseOperation_t opA,
                                          const void* alpha,
                                          cusparseSpMatDescr_t matA,
                                          cusparseDnVecDescr_t vecX,
                                          const void* beta,
                                          cusparseDnVecDescr_t vecY,
                                          int computeType,
                                          cusparseSpMVAlg_t alg,
                                          size_t* bufferSize);
