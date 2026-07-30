#include "restrict.cuh"

/* The launch site. Its referencedDecl points at this file's copy of the
 * prototype, never at the definition in restrict_def.cu. */
void run(int *o) { k<<<1, 32>>>(o); }
