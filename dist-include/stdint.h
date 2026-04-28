#pragma once

typedef long intmax_t;
typedef unsigned long uintmax_t;
typedef unsigned long uintptr_t;
typedef long intptr_t;

#define INT8_C(x)   x
#define INT16_C(x)  x
#define INT32_C(x)  x
#define INT64_C(x)  x ## L
#define UINT8_C(x)  x
#define UINT16_C(x) x
#define UINT32_C(x) x ## U
#define UINT64_C(x) x ## UL
