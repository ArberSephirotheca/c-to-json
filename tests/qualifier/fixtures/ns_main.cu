#include "ns.cuh"

/* The launch site. Its referencedDecl points at this file's copy of the
 * declaration, never at either definition. */
void run(int *o) { N::k<<<1, 32>>>(o); }
