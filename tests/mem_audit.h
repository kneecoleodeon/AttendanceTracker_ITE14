#ifndef MEM_AUDIT_H
#define MEM_AUDIT_H

#include <stddef.h>

void *audit_malloc(size_t size, const char *file, int line);
void *audit_calloc(size_t nmemb, size_t size, const char *file, int line);
void *audit_realloc(void *ptr, size_t size, const char *file, int line);
void  audit_free(void *ptr, const char *file, int line);
int   mem_audit_report(void);

#define malloc(sz)       audit_malloc((sz), __FILE__, __LINE__)
#define calloc(n, sz)    audit_calloc((n), (sz), __FILE__, __LINE__)
#define realloc(p, sz)   audit_realloc((p), (sz), __FILE__, __LINE__)
#define free(p)          audit_free((p), __FILE__, __LINE__)

#endif /* MEM_AUDIT_H */
