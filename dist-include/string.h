#pragma once

/* Some HeCBench files use BSD `rindex`/`index`/`bzero` without a direct
 * `#include <strings.h>` (e.g. ising-cuda/main.cu). glibc historically
 * pulled <strings.h> through <string.h> under _BSD_SOURCE — mirror that
 * here so those projects parse. */
#include <strings.h>

char* strchr(const char*, int);
char *strcpy(char * dest, const char *src);
char *strncpy(char * dest, const char * src, size_t n);
char *strcat(char * dest, const char * src);
char *strncat(char * dest, const char * src, size_t n);
/* memcpy and memset carry bodies so their stores and loads are visible
 * to an analysis walking this AST. The loop is over bytes, as C defines
 * it, but the cast to char* is erased downstream, so a consumer that
 * models arrays by element reads the count as an element count and
 * over-covers the true range by sizeof(element). That over-covers rather
 * than under-covers, so no access is missed. */
__host__ __device__ void *memset(void *s, int c, size_t n) {
  char *d = (char *)s;
  for (size_t i = 0; i < n; i++) d[i] = (char)c;
  return s;
}
int strcmp(const char *s1, const char *s2);
int strncmp(const char *s1, const char *s2, size_t n);
char *strstr(const char *haystack, const char *needle);
size_t strlen(const char *s);
char *strtok(char * str, const char * delim);
char *strtok_r(char * str, const char * delim, char ** saveptr);
__host__ __device__ void *memcpy(void * dest, const void * src, size_t n) {
  char *d = (char *)dest;
  const char *s = (const char *)src;
  for (size_t i = 0; i < n; i++) d[i] = s[i];
  return dest;
}
int memcmp(const void *s1, const void *s2, size_t n);
char *strrchr(const char *s, int c);
char *strdup(const char *s);
__host__ __device__ void *memmove(void *dest, const void *src, size_t n);
void *memchr(const void *s, int c, size_t n);
size_t strspn(const char *s, const char *accept);
size_t strcspn(const char *s, const char *reject);
char *strpbrk(const char *s, const char *accept);
char *strerror(int errnum);
