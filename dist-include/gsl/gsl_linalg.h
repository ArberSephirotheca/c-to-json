#pragma once
#include <gsl/gsl_matrix.h>

int gsl_linalg_LU_decomp(gsl_matrix *A, void *p, int *signum);
int gsl_linalg_LU_solve(const gsl_matrix *LU, const void *p, const gsl_vector *b, gsl_vector *x);
int gsl_linalg_LU_invert(const gsl_matrix *LU, const void *p, gsl_matrix *inverse);
int gsl_linalg_cholesky_decomp(gsl_matrix *A);
int gsl_linalg_cholesky_solve(const gsl_matrix *cholesky, const gsl_vector *b, gsl_vector *x);
