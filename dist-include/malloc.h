#pragma once
#include <stdlib.h>

/* malloc/free/realloc/calloc are declared in <stdlib.h>. The system
 * <malloc.h> redeclares them with `__THROW` (extern "C" + noexcept)
 * which conflicts with our __device__ __host__ overload. Provide
 * our own to shadow it. */

void *memalign(size_t alignment, size_t size);
void *valloc(size_t size);
void *pvalloc(size_t size);

struct mallinfo {
  int arena, ordblks, smblks, hblks, hblkhd, usmblks, fsmblks, uordblks, fordblks, keepcost;
};
struct mallinfo mallinfo(void);
int mallopt(int param, int value);
int malloc_trim(size_t pad);
size_t malloc_usable_size(void *ptr);
void malloc_stats(void);
