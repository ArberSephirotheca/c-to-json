#pragma once

typedef long ssize_t;
typedef int pid_t;
typedef long off_t;
typedef unsigned long ino_t;
typedef unsigned int mode_t;
typedef unsigned int uid_t;
typedef unsigned int gid_t;
typedef unsigned long dev_t;
typedef unsigned long nlink_t;
typedef long blksize_t;
typedef long blkcnt_t;
typedef long suseconds_t;
typedef long time_t;
typedef long useconds_t;
typedef int clockid_t;

/* On glibc these come from <bits/pthreadtypes.h> via <sys/types.h>
 * when _GNU_SOURCE / pthread are configured. Some HeCBench benchmarks
 * (e.g. streamcluster-cuda, mf-sgd-cuda) use pthread types and even
 * `pthread_create` without `#include <pthread.h>` and rely on the
 * transitive pull. */
#include <pthread.h>
