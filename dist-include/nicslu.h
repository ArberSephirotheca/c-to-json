#pragma once

/* Minimal stub for nicslu used by HeCBench's slu-cuda. */

typedef struct SNicsLU {
    int dummy;
} SNicsLU;

int NicsLU_Initialize(SNicsLU *nicslu);
int NicsLU_Free(SNicsLU *nicslu);
int NicsLU_CreateMatrix(SNicsLU *nicslu, unsigned int n, unsigned int nnz,
                        const double *ax, const unsigned int *ai, const unsigned int *ap);
int NicsLU_Analyze(SNicsLU *nicslu);
int NicsLU_Factorize(SNicsLU *nicslu);
int NicsLU_Solve(SNicsLU *nicslu, double *x);
