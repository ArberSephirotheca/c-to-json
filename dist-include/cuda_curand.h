#ifndef CUDA_CURAND_H
#define CUDA_CURAND_H

struct curandStateXORWOW {
  volatile unsigned int fake_state;
};
typedef struct curandStateXORWOW curandStateXORWOW_t;
typedef struct curandStateXORWOW curandState_t;
typedef struct curandStateXORWOW curandState;

struct curandStateMRG32k3a {
  volatile unsigned int fake_state;
};
typedef struct curandStateMRG32k3a curandStateMRG32k3a_t;

struct curandStateMtgp32 {
  volatile unsigned int fake_state[256];
};
typedef struct curandStateMtgp32 curandStateMtgp32_t;

struct curandStatePhilox4_32_10 {
  volatile unsigned int fake_state;
};
typedef struct curandStatePhilox4_32_10 curandStatePhilox4_32_10_t;

struct curandDiscreteDistribution_st {
  volatile unsigned int fake_state;
};
typedef struct curandDiscreteDistribution_st *curandDiscreteDistribution_t;

struct curandStateSobol32 {
  volatile unsigned int fake_state;
};
typedef struct curandStateSobol32 curandStateSobol32_t;

struct curandStateScrambledSobol32 {
  volatile unsigned int fake_state;
};
typedef struct curandStateScrambledSobol32 curandStateScrambledSobol32_t;

struct curandStateSobol64 {
  volatile unsigned long long fake_state;
};
typedef struct curandStateSobol64 curandStateSobol64_t;

struct curandStateScrambledSobol64 {
  volatile unsigned long long fake_state;
};
typedef struct curandStateScrambledSobol64 curandStateScrambledSobol64_t;


/* The generator functions carry bodies rather than bare declarations so
 * that their effect on the state is visible to an analysis walking this
 * AST. Every one of them advances the state, which is a read and a write
 * of the object [state] points at; the returned value is left as an
 * uninitialised local because it is the state access being modelled, not
 * the arithmetic of the generator. */
template <class T>
__device__ static void
curand_init (
    unsigned long long seed, unsigned long long sequence,
    unsigned long long offset, T *state) {
  unsigned int *s = (unsigned int *)state;
  s[0] = (unsigned int)seed;
}

template <class T>
__device__ static unsigned int
curand (T *state) {
  unsigned int *s = (unsigned int *)state;
  unsigned int r;
  s[0] = s[0] + 1;
  return r;
}

// Block specific restrictions are not checked
__device__ static unsigned int
curand (curandStateMtgp32_t *state) {
  unsigned int *s = (unsigned int *)state;
  unsigned int r;
  s[0] = s[0] + 1;
  return r;
}

// Block specific restrictions are not checked
// Restrictions on indexes are not checked
__device__ static unsigned int
curandmtgp32specific (curandStateMtgp32_t *state, unsigned char index,
                      unsigned char n) {
  unsigned int *s = (unsigned int *)state;
  unsigned int r;
  s[0] = s[0] + 1;
  return r;
}

/* Distributions */

template <class T>
__device__ static float
curand_uniform (T *state) {
  unsigned int *s = (unsigned int *)state;
  float r;
  s[0] = s[0] + 1;
  return r;
}

template <class T>
__device__ static float
curand_normal (T *state) {
  unsigned int *s = (unsigned int *)state;
  float r;
  s[0] = s[0] + 1;
  return r;
}

template <class T>
__device__ static float
curand_log_normal (T *state, float mean, float stddev) {
  unsigned int *s = (unsigned int *)state;
  float r;
  s[0] = s[0] + 1;
  return r;
}

template <class T>
__device__ static double
curand_uniform_double (T *state) {
  unsigned int *s = (unsigned int *)state;
  double r;
  s[0] = s[0] + 1;
  return r;
}

template <class T>
__device__ static double
curand_normal_double (T *state) {
  unsigned int *s = (unsigned int *)state;
  double r;
  s[0] = s[0] + 1;
  return r;
}

template <class T>
__device__ static double
curand_log_normal_double (T *state, double mean, double stddev) {
  unsigned int *s = (unsigned int *)state;
  double r;
  s[0] = s[0] + 1;
  return r;
}

template <class T>
__device__ static unsigned int
curand_poisson (T *state, double lambda) {
  unsigned int *s = (unsigned int *)state;
  unsigned int r;
  s[0] = s[0] + 1;
  return r;
}

template <class T>
__device__ static unsigned int
curand_discrete (T * state, curandDiscreteDistribution_t discrete_distribution) {
  unsigned int *s = (unsigned int *)state;
  unsigned int r;
  s[0] = s[0] + 1;
  return r;
}

template <class T>
__device__ static float2
curand_normal2 (T *state) {
  unsigned int *s = (unsigned int *)state;
  float2 r;
  s[0] = s[0] + 1;
  return r;
}

template <class T>
__device__ static float2
curand_log_normal2 (T *state) {
  unsigned int *s = (unsigned int *)state;
  float2 r;
  s[0] = s[0] + 1;
  return r;
}

template <class T>
__device__ static double2
curand_normal2_double (T *state) {
  unsigned int *s = (unsigned int *)state;
  double2 r;
  s[0] = s[0] + 1;
  return r;
}

template <class T>
__device__ static double2
curand_log_normal2_double (T *state) {
  unsigned int *s = (unsigned int *)state;
  double2 r;
  s[0] = s[0] + 1;
  return r;
}

/* CUDA 5.5 */

__device__ static uint4
curand4 (curandStatePhilox4_32_10_t *state) {
  unsigned int *s = (unsigned int *)state;
  uint4 r;
  s[0] = s[0] + 1;
  return r;
}

__device__ static float4
curand_uniform4 (curandStatePhilox4_32_10_t *state) {
  unsigned int *s = (unsigned int *)state;
  float4 r;
  s[0] = s[0] + 1;
  return r;
}

__device__ static float4
curand_normal4 (curandStatePhilox4_32_10_t *state) {
  unsigned int *s = (unsigned int *)state;
  float4 r;
  s[0] = s[0] + 1;
  return r;
}

__device__ static float4
curand_log_normal4 (curandStatePhilox4_32_10_t *state, float mean,
                    float stddev) {
  unsigned int *s = (unsigned int *)state;
  float4 r;
  s[0] = s[0] + 1;
  return r;
}

__device__ static uint4
curand_poisson4 (curandStatePhilox4_32_10_t *state, double lambda) {
  unsigned int *s = (unsigned int *)state;
  uint4 r;
  s[0] = s[0] + 1;
  return r;
}

__device__ static uint4
curand_discrete4 (curandStatePhilox4_32_10_t *state,
                  curandDiscreteDistribution_t discrete_distribution) {
  unsigned int *s = (unsigned int *)state;
  uint4 r;
  s[0] = s[0] + 1;
  return r;
}

__device__ static double2
curand_uniform2_double (curandStatePhilox4_32_10_t *state) {
  unsigned int *s = (unsigned int *)state;
  double2 r;
  s[0] = s[0] + 1;
  return r;
}

__device__ static double2
curand_normal2_double (curandStatePhilox4_32_10_t *state) {
  unsigned int *s = (unsigned int *)state;
  double2 r;
  s[0] = s[0] + 1;
  return r;
}

__device__ static double2
curand_log_normal2_double (curandStatePhilox4_32_10_t *state, double mean,
                           double stddev) {
  unsigned int *s = (unsigned int *)state;
  double2 r;
  s[0] = s[0] + 1;
  return r;
}

/* Quasirandom Sequence Sobol */

template <class T>
__device__ static void
curand_init (unsigned int *direction_vectors, unsigned int offset, T *state) {
  unsigned int *s = (unsigned int *)state;
  s[0] = s[0] + 1;
}

__device__ static void
curand_init (unsigned int *direction_vectors, unsigned int scramble_c,
             unsigned int offset, curandStateScrambledSobol32_t *state) {
  unsigned int *s = (unsigned int *)state;
  s[0] = s[0] + 1;
}

__device__ static void
curand_init (unsigned int *direction_vectors, unsigned int scramble_c,
             unsigned int offset, curandStateScrambledSobol64_t *state) {
  unsigned int *s = (unsigned int *)state;
  s[0] = s[0] + 1;
}

__device__ static unsigned long long
curand (curandStateSobol64_t *state) {
  unsigned int *s = (unsigned int *)state;
  unsigned long long r;
  s[0] = s[0] + 1;
  return r;
}

__device__ static unsigned long long
curand (curandStateScrambledSobol64_t *state) {
  unsigned int *s = (unsigned int *)state;
  unsigned long long r;
  s[0] = s[0] + 1;
  return r;
}

/* Skip ahead */

template <class T>
__device__ static void
skipahead (unsigned long long n, T *state) {
  unsigned int *s = (unsigned int *)state;
  s[0] = s[0] + 1;
}

__device__ static void
skipahead (unsigned int n, curandStateSobol32_t *state) {
  unsigned int *s = (unsigned int *)state;
  s[0] = s[0] + 1;
}

__device__ static void
skipahead (unsigned int n, curandStateScrambledSobol32_t *state) {
  unsigned int *s = (unsigned int *)state;
  s[0] = s[0] + 1;
}

template <class T>
__device__ static void
skipaheadsequence (unsigned long long n, T *state) {
  unsigned int *s = (unsigned int *)state;
  s[0] = s[0] + 1;
}

#endif
