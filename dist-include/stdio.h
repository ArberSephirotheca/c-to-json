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
int fputs(const char *s, FILE *stream);
int snprintf(char *str, size_t size, const char *format, ...);
int vfprintf(FILE *stream, const char *format, void* ap);
int vprintf(const char *format, void* ap);
int vsprintf(char *str, const char *format, void* ap);
int vsnprintf(char *str, size_t size, const char *format, void* ap);
int ungetc(int c, FILE *stream);
void setbuf(FILE *stream, char *buf);
int setvbuf(FILE *stream, char *buf, int mode, size_t size);
int fileno(FILE *stream);
#define BUFSIZ 8192
#define _IOFBF 0
#define _IOLBF 1
#define _IONBF 2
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

#ifdef __cplusplus
/* glibc's <stdio.h> exposes its declarations both in the global scope
 * AND in std:: when included from C++ (via _GLIBCXX_USE_C99_STDIO).
 * Some HeCBench code (streamcluster, etc.) calls `std::fread` etc.
 * after only `#include <stdio.h>`. Provide the same. */
namespace std {
  using ::FILE;
  using ::fopen;
  using ::fclose;
  using ::fread;
  using ::fwrite;
  using ::fprintf;
  using ::sprintf;
  using ::snprintf;
  using ::fscanf;
  using ::sscanf;
  using ::fseek;
  using ::ftell;
  using ::rewind;
  using ::fgetc;
  using ::fputc;
  using ::getc;
  using ::putc;
  using ::fgets;
  using ::fputs;
  using ::feof;
  using ::ferror;
  using ::clearerr;
  using ::printf;
  using ::scanf;
  using ::puts;
  using ::putchar;
  using ::getchar;
  using ::fflush;
  using ::perror;
  using ::tmpfile;
  using ::tmpnam;
  using ::ungetc;
  using ::setbuf;
  using ::setvbuf;
}
#endif