#pragma once
#include <stddef.h>

#define GSL_INTEGRATION_GRIDSIZE 1000

typedef struct gsl_integration_workspace_struct gsl_integration_workspace;
typedef struct {
  double (*function)(double x, void *params);
  void *params;
} gsl_function;

gsl_integration_workspace *gsl_integration_workspace_alloc(size_t n);
void gsl_integration_workspace_free(gsl_integration_workspace *w);
int gsl_integration_qag(const gsl_function *f, double a, double b,
                        double epsabs, double epsrel, size_t limit, int key,
                        gsl_integration_workspace *workspace,
                        double *result, double *abserr);
int gsl_integration_qags(const gsl_function *f, double a, double b,
                         double epsabs, double epsrel, size_t limit,
                         gsl_integration_workspace *workspace,
                         double *result, double *abserr);
int gsl_integration_qagi(const gsl_function *f,
                         double epsabs, double epsrel, size_t limit,
                         gsl_integration_workspace *workspace,
                         double *result, double *abserr);
int gsl_integration_qagiu(const gsl_function *f, double a,
                          double epsabs, double epsrel, size_t limit,
                          gsl_integration_workspace *workspace,
                          double *result, double *abserr);
int gsl_integration_qagil(const gsl_function *f, double b,
                          double epsabs, double epsrel, size_t limit,
                          gsl_integration_workspace *workspace,
                          double *result, double *abserr);
