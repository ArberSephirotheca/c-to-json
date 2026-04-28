#pragma once

/* Minimal GSL stub. HeCBench's xlqc-cuda and sss-cuda include several
 * GSL headers but only use basic matrix/vector/RNG/integration types.
 * The kernels are pure CUDA; GSL is host-side only, so the stubs need
 * just enough to satisfy elaboration. */

#include <stddef.h>
