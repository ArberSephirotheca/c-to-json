#pragma once
// Minimal shadow for <signal.h>. The system header defines
// pthread_attr_t as `union pthread_attr_t pthread_attr_t;` via
// bits/types/sigevent_t.h, which conflicts with our shadow pthread.h's
// `typedef int pthread_attr_t`. Most CUDA benchmark code that includes
// signal.h does so to satisfy a pthread library dependency, not for
// the signal API itself; an empty stub plus a couple of common signal
// symbol declarations is enough.

typedef int sig_atomic_t;
typedef void (*sighandler_t)(int);
sighandler_t signal(int signum, sighandler_t handler);
int raise(int sig);

#define SIGINT  2
#define SIGABRT 6
#define SIGFPE  8
#define SIGSEGV 11
#define SIGTERM 15
#define SIG_DFL ((sighandler_t) 0)
#define SIG_IGN ((sighandler_t) 1)
#define SIG_ERR ((sighandler_t) -1)
