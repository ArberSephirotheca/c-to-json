#pragma once
#include <gsl/gsl_rng.h>

double gsl_ran_gaussian(const gsl_rng *r, double sigma);
double gsl_ran_gaussian_ziggurat(const gsl_rng *r, double sigma);
double gsl_ran_exponential(const gsl_rng *r, double mu);
double gsl_ran_flat(const gsl_rng *r, double a, double b);
double gsl_ran_beta(const gsl_rng *r, double a, double b);
double gsl_ran_gamma(const gsl_rng *r, double a, double b);
unsigned int gsl_ran_poisson(const gsl_rng *r, double mu);
unsigned int gsl_ran_binomial(const gsl_rng *r, double p, unsigned int n);
double gsl_ran_chisq(const gsl_rng *r, double nu);
