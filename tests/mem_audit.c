#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CANARY_MAGIC 0xDEADBEEFCAFEBABEULL

typedef struct AllocEntry {
    void              *user_ptr;
    void              *raw_ptr;
    size_t             user_size;
    const char        *file;
    int                line;
    struct AllocEntry *next;
} AllocEntry;

static AllocEntry *g_head = NULL;
static size_t      g_total_allocs = 0;
static size_t      g_total_frees = 0;
static size_t      g_peak_bytes = 0;
static size_t      g_live_bytes = 0;
static size_t      g_bad_frees = 0;
static size_t      g_canary_errors = 0;

static void write_canary(unsigned char *base, size_t user_size) {
    uint64_t magic = CANARY_MAGIC;
    memcpy(base + user_size, &magic, sizeof(magic));
}

static int check_canary(const unsigned char *base, size_t user_size) {
    uint64_t magic = 0;
    memcpy(&magic, base + user_size, sizeof(magic));
    return magic == CANARY_MAGIC;
}

void *audit_malloc(size_t size, const char *file, int line) {
    size_t req = (size == 0) ? 1 : size;
    unsigned char *raw = (unsigned char *)malloc(req + sizeof(uint64_t));
    if (!raw) {
        return NULL;
    }
    write_canary(raw, req);

    AllocEntry *entry = (AllocEntry *)malloc(sizeof(AllocEntry));
    if (!entry) {
        free(raw);
        return NULL;
    }
    entry->user_ptr = raw;
    entry->raw_ptr = raw;
    entry->user_size = req;
    entry->file = file;
    entry->line = line;
    entry->next = g_head;
    g_head = entry;

    g_total_allocs++;
    g_live_bytes += req;
    if (g_live_bytes > g_peak_bytes) {
        g_peak_bytes = g_live_bytes;
    }
    return raw;
}

void *audit_calloc(size_t nmemb, size_t size, const char *file, int line) {
    if (nmemb != 0 && size > SIZE_MAX / nmemb) {
        return NULL;
    }
    size_t total = nmemb * size;
    void *ptr = audit_malloc(total, file, line);
    if (ptr && total > 0) {
        memset(ptr, 0, total);
    }
    return ptr;
}

void *audit_realloc(void *ptr, size_t size, const char *file, int line) {
    if (!ptr) {
        return audit_malloc(size, file, line);
    }
    if (size == 0) {
        AllocEntry **pp = &g_head;
        while (*pp && (*pp)->user_ptr != ptr) {
            pp = &(*pp)->next;
        }
        if (*pp) {
            AllocEntry *victim = *pp;
            *pp = victim->next;
            if (!check_canary((unsigned char *)victim->raw_ptr, victim->user_size)) {
                fprintf(stderr, "[MEM_AUDIT] Canary corruption on realloc-free (%s:%d)\n", file, line);
                g_canary_errors++;
            }
            g_live_bytes -= victim->user_size;
            g_total_frees++;
            free(victim->raw_ptr);
            free(victim);
        } else {
            g_bad_frees++;
        }
        return NULL;
    }

    AllocEntry *entry = g_head;
    while (entry && entry->user_ptr != ptr) {
        entry = entry->next;
    }
    if (!entry) {
        fprintf(stderr, "[MEM_AUDIT] Invalid realloc(%p) at %s:%d\n", ptr, file, line);
        g_bad_frees++;
        return NULL;
    }
    if (!check_canary((unsigned char *)entry->raw_ptr, entry->user_size)) {
        fprintf(stderr, "[MEM_AUDIT] Canary corruption before realloc (%s:%d, alloc %s:%d)\n",
                file, line, entry->file, entry->line);
        g_canary_errors++;
    }

    unsigned char *new_raw = (unsigned char *)realloc(entry->raw_ptr, size + sizeof(uint64_t));
    if (!new_raw) {
        return NULL;
    }
    write_canary(new_raw, size);

    g_live_bytes -= entry->user_size;
    g_live_bytes += size;
    if (g_live_bytes > g_peak_bytes) {
        g_peak_bytes = g_live_bytes;
    }

    entry->raw_ptr = new_raw;
    entry->user_ptr = new_raw;
    entry->user_size = size;
    entry->file = file;
    entry->line = line;
    return new_raw;
}

void audit_free(void *ptr, const char *file, int line) {
    if (!ptr) {
        return;
    }
    AllocEntry **pp = &g_head;
    while (*pp && (*pp)->user_ptr != ptr) {
        pp = &(*pp)->next;
    }
    if (!*pp) {
        fprintf(stderr, "[MEM_AUDIT] Double or invalid free(%p) at %s:%d\n", ptr, file, line);
        g_bad_frees++;
        return;
    }
    AllocEntry *victim = *pp;
    *pp = victim->next;

    if (!check_canary((unsigned char *)victim->raw_ptr, victim->user_size)) {
        fprintf(stderr, "[MEM_AUDIT] Buffer overrun canary failed at free (%s:%d, alloc %s:%d)\n",
                file, line, victim->file, victim->line);
        g_canary_errors++;
    }

    g_live_bytes -= victim->user_size;
    g_total_frees++;
    free(victim->raw_ptr);
    free(victim);
}

int mem_audit_report(void) {
    size_t leaked_blocks = 0;
    size_t leaked_bytes = 0;
    for (AllocEntry *e = g_head; e != NULL; e = e->next) {
        leaked_blocks++;
        leaked_bytes += e->user_size;
        fprintf(stderr, "[MEM_AUDIT] LEAK: %zu bytes allocated at %s:%d\n",
                e->user_size, e->file, e->line);
    }
    printf("[MEM_AUDIT] allocs=%zu frees=%zu peak_bytes=%zu leaked_blocks=%zu leaked_bytes=%zu bad_frees=%zu canary_errors=%zu\n",
           g_total_allocs, g_total_frees, g_peak_bytes,
           leaked_blocks, leaked_bytes, g_bad_frees, g_canary_errors);
    return (leaked_blocks == 0 && leaked_bytes == 0 &&
            g_bad_frees == 0 && g_canary_errors == 0) ? 0 : 1;
}
