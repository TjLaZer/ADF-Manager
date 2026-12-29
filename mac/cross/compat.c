// macOS 10.14 does not have aligned_alloc yet
#include <stdlib.h>
void *aligned_alloc(size_t a, size_t n) { void *p = 0; return posix_memalign(&p, a < sizeof(void *) ? sizeof(void *) : a, n) ? 0 : p; }
