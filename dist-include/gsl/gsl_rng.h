#pragma once
#include <stddef.h>

typedef struct gsl_rng_type_struct gsl_rng_type;
typedef struct gsl_rng_struct gsl_rng;

extern const gsl_rng_type *gsl_rng_default;
extern const gsl_rng_type *gsl_rng_mt19937;
extern const gsl_rng_type *gsl_rng_taus;

void gsl_rng_env_setup();
gsl_rng *gsl_rng_alloc(const gsl_rng_type *T);
void gsl_rng_free(gsl_rng *rnd);
void gsl_rng_set(gsl_rng *rnd, unsigned long seed);
unsigned long gsl_rng_get(const gsl_rng *rnd);
double gsl_rng_uniform(const gsl_rng *rnd);
double gsl_rng_uniform_pos(const gsl_rng *rnd);
unsigned long gsl_rng_uniform_int(const gsl_rng *rnd, unsigned long n);
