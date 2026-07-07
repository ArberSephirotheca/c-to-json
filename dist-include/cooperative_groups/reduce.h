#pragma once
// Stub: ggml-cuda includes <cooperative_groups/reduce.h> but the kernels that do
// (e.g. softmax.cu) use only cg::grid_group / cg::this_grid, which live in the parent
// <cooperative_groups.h>. Grow reactively if a cg::reduce/cg::plus symbol is needed.
#include <cooperative_groups.h>
