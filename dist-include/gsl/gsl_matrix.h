#pragma once
#include <stddef.h>

typedef struct gsl_matrix_struct gsl_matrix;
typedef struct gsl_vector_struct gsl_vector;

gsl_matrix *gsl_matrix_alloc(size_t n1, size_t n2);
gsl_matrix *gsl_matrix_calloc(size_t n1, size_t n2);
void gsl_matrix_free(gsl_matrix *m);
double gsl_matrix_get(const gsl_matrix *m, size_t i, size_t j);
void gsl_matrix_set(gsl_matrix *m, size_t i, size_t j, double x);
void gsl_matrix_set_zero(gsl_matrix *m);
void gsl_matrix_set_identity(gsl_matrix *m);
int gsl_matrix_memcpy(gsl_matrix *dest, const gsl_matrix *src);
double *gsl_matrix_ptr(gsl_matrix *m, size_t i, size_t j);
const double *gsl_matrix_const_ptr(const gsl_matrix *m, size_t i, size_t j);
int gsl_matrix_scale(gsl_matrix *a, double x);
int gsl_matrix_add(gsl_matrix *a, const gsl_matrix *b);
int gsl_matrix_sub(gsl_matrix *a, const gsl_matrix *b);
int gsl_matrix_mul_elements(gsl_matrix *a, const gsl_matrix *b);

gsl_vector *gsl_vector_alloc(size_t n);
gsl_vector *gsl_vector_calloc(size_t n);
void gsl_vector_free(gsl_vector *v);
double gsl_vector_get(const gsl_vector *v, size_t i);
void gsl_vector_set(gsl_vector *v, size_t i, double x);
void gsl_vector_set_zero(gsl_vector *v);
int gsl_vector_memcpy(gsl_vector *dest, const gsl_vector *src);
double *gsl_vector_ptr(gsl_vector *v, size_t i);
