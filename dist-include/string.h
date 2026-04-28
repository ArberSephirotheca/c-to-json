#pragma once

char* strchr(const char*, int);
char *strcpy(char * dest, const char *src);
char *strncpy(char * dest, const char * src, size_t n);
char *strcat(char * dest, const char * src);
char *strncat(char * dest, const char * src, size_t n);
__host__ __device__ void *memset(void *s, int c, size_t n);
int strcmp(const char *s1, const char *s2);
int strncmp(const char *s1, const char *s2, size_t n);
char *strstr(const char *haystack, const char *needle);
size_t strlen(const char *s);
char *strtok(char * str, const char * delim);
char *strtok_r(char * str, const char * delim, char ** saveptr);
__host__ __device__ void *memcpy(void * dest, const void * src, size_t n);
int memcmp(const void *s1, const void *s2, size_t n);
void bzero(void *s, size_t n);
char *rindex(const char *s, int c);
char *index(const char *s, int c);
char *strrchr(const char *s, int c);
char *strdup(const char *s);
