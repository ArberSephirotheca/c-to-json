#pragma once

//extern __device__ int printf(const char *format, const char *arg1);
#define EOF -1
typedef int FILE;
int printf( const char* format, ... );
int fprintf( FILE* stream, const char* format, ... );
int sprintf ( char * str, const char * format, ... );
FILE * fopen ( const char * filename, const char * mode );
int fputc(int c, FILE *stream);
int putc(int c, FILE *stream);
int putchar(int c);
int fclose(FILE *stream);
FILE * stderr;
FILE * stdout;
FILE * stdin;
size_t getline(char ** lineptr, size_t * n, FILE * stream);
size_t fread(void * ptr, size_t size, size_t nmemb, FILE * stream);
size_t fwrite(const void * ptr, size_t size, size_t nmemb, FILE * stream);

int scanf(const char *format, ...);
int fscanf(FILE *stream, const char *format, ...);
int sscanf(const char *str, const char *format, ...);
int fseek(FILE *stream, long offset, int whence);
char *fgets(char *, int, FILE *);
int fflush(FILE *stream);
int getchar(void);
int feof(FILE *stream);
int ferror(FILE *stream);
void clearerr(FILE *stream);
int fgetc(FILE *stream);
int getc(FILE *stream);
int puts(const char *s);
int snprintf(char *str, size_t size, const char *format, ...);
void perror(const char *s);
FILE *freopen(const char *filename, const char *mode, FILE *stream);
int remove(const char *pathname);
int rename(const char *oldname, const char *newname);
FILE *tmpfile(void);
char *tmpnam(char *s);
long ftell(FILE *stream);
void rewind(FILE *stream);
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2