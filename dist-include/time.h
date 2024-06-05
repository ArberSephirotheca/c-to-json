#pragma once
typedef long time_t;
typedef long suseconds_t;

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
clock_t clock(void);
void timeradd(struct timeval *a, struct timeval *b, struct timeval *res);
void timersub(struct timeval *a, struct timeval *b, struct timeval *res);
void timerclear(struct timeval *tvp);
int timerisset(struct timeval *tvp);
#define CLOCKS_PER_SEC ((clock_t)1000000)
