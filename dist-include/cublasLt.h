#pragma once

#ifndef CUBLASAPI
#define CUBLASAPI
#endif

#include "cublas_api.h"

typedef struct cublasLtContext* cublasLtHandle_t;

cublasStatus_t cublasLtCreate(cublasLtHandle_t* lightHandle);

cublasStatus_t cublasSetMathMode(cublasHandle_t handle, cublasMath_t mode);

