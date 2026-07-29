#pragma once

#ifdef __cplusplus
extern "C" {
#endif

__device__ __host__ void* malloc( size_t size );
void* calloc( size_t nmemb, size_t size );
void* realloc( void* ptr, size_t new_size );
int posix_memalign( void** memptr, size_t alignment, size_t size );
void* aligned_alloc( size_t alignment, size_t size );
unsigned long strtoul(const char *nptr, char **endptr, int base);
unsigned long long strtoull(const char *nptr, char **endptr, int base);
long strtol(const char *nptr, char **endptr, int base);
long long strtoll(const char *nptr, char **endptr, int base);
double strtod(const char *nptr, char **endptr);
float strtof(const char *nptr, char **endptr);
long double strtold(const char *nptr, char **endptr);
/* Deallocation touches no cell an analysis of this AST models, so an
 * empty body is the whole of it. It carries a body rather than a bare
 * declaration so that a caller is not left with an unresolvable call. */
__device__ __host__ void free( void* ptr ) {}
void exit( int exit_code );
#define EXIT_SUCCESS 0
#define EXIT_FAILURE 255
int rand();
int rand_r(unsigned int *seed);
long random(void);
void srandom(unsigned int seed);
#define RAND_MAX 32767
double atof(const char *nptr);
int atoi(const char *nptr);
long atol(const char *nptr);
long long atoll(const char *nptr);
int abs( int n );
long labs( long n );
long long llabs( long long n );

void srand(unsigned int seed);
void qsort(void *base, size_t nmemb, size_t size, int (*compar)(const void*, const void*));
void abort(void);
char *getenv(const char *name);
int setenv(const char *name, const char *value, int overwrite);
int unsetenv(const char *name);
int system(const char *command);
int mkstemp(char *templ);
int atexit(void (*func)(void));
double drand48(void);
double erand48(unsigned short xsubi[3]);
long int lrand48(void);
long int nrand48(unsigned short xsubi[3]);
long int mrand48(void);
long int jrand48(unsigned short xsubi[3]);
void srand48(long int seedval);
unsigned short *seed48(unsigned short seed16v[3]);
void lcong48(unsigned short param[7]);

#ifdef __cplusplus
}
#endif
