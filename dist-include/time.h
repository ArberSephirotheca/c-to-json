#pragma once
typedef long time_t;
typedef long suseconds_t;

/* Some HeCBench projects (e.g. diamond-cuda) transitively pull system
 * signal.h, which includes bits/types/struct_timespec.h. Use the same
 * guard macro so our definition does not collide. */
#ifndef __struct_timespec_defined
#define __struct_timespec_defined 1
#define _STRUCT_TIMESPEC 1
struct timespec {
  time_t tv_sec;
  long tv_nsec;
};
#endif

struct tm {
  int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday, tm_isdst;
};

struct timeval {
  time_t tv_sec;
  suseconds_t tv_usec;
};
struct timezone {
  int tz_minuteswest;
  int tz_dsttime;
};
__device__ __host__ long long int clock64();
int gettimeofday(struct timeval * tv, struct timezone * tz);
time_t time( time_t *destTime );
typedef double clock_t;
__host__ __device__ clock_t clock(void);
void timeradd(struct timeval *a, struct timeval *b, struct timeval *res);
void timersub(struct timeval *a, struct timeval *b, struct timeval *res);
void timerclear(struct timeval *tvp);
int timerisset(struct timeval *tvp);
#define CLOCKS_PER_SEC ((clock_t)1000000)

typedef int clockid_t;
#define CLOCK_REALTIME             0
#define CLOCK_MONOTONIC            1
#define CLOCK_MONOTONIC_RAW        4
#define CLOCK_PROCESS_CPUTIME_ID   2
#define CLOCK_THREAD_CPUTIME_ID    3
int clock_gettime(clockid_t clk_id, struct timespec *tp);
char *ctime(const time_t *timep);
char *ctime_r(const time_t *timep, char *buf);
struct tm *localtime(const time_t *timep);
struct tm *gmtime(const time_t *timep);
size_t strftime(char *s, size_t max, const char *format, const struct tm *tm);
