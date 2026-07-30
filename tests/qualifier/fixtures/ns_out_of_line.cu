#include "ns.cuh"

/* The definition, written out of line with a qualified name. Its node sits
 * at the top level of the dump -- lexically outside N -- while the entity it
 * defines belongs to N. Descending the dump and collecting NamespaceDecls
 * on the way therefore credits it with no namespace at all. */
__global__ void N::k(int *out) { out[threadIdx.x] = threadIdx.x; }
