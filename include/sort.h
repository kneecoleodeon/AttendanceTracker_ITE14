#ifndef SORT_H
#define SORT_H

#include "record.h"

typedef struct CmpCtx {
    uint64_t comparisons;
    uint64_t moves;
    uint64_t swaps;
    double   elapsed_ms;
} CmpCtx;

typedef enum SortAlgo {
    SORT_INSERTION       = 0,
    SORT_MERGE_RECURSIVE = 1,
    SORT_MERGE_ITERATIVE = 2,
    SORT_HEAP            = 3,
    SORT_QUICK           = 4
} SortAlgo;

void        cmp_ctx_reset(CmpCtx *ctx);
const char *sort_algo_name(SortAlgo algo);
int         record_compare(const AttendanceRecord *a, const AttendanceRecord *b, CmpCtx *ctx);

int         insertion_sort(AttendanceRecord *arr, size_t n, CmpCtx *ctx);
int         merge_sort_recursive(AttendanceRecord *arr, size_t n, CmpCtx *ctx);
int         merge_sort_iterative(AttendanceRecord *arr, size_t n, CmpCtx *ctx);
int         heap_sort(AttendanceRecord *arr, size_t n, CmpCtx *ctx);
int         quick_sort(AttendanceRecord *arr, size_t n, CmpCtx *ctx);
int         catalog_sort(AttendanceCatalog *cat, SortAlgo algo, CmpCtx *ctx);

#endif
