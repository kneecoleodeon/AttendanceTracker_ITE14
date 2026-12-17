#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "engine.h"

void cmp_ctx_reset(CmpCtx *ctx) {
    if (ctx) {
        ctx->comparisons = 0;
        ctx->moves = 0;
        ctx->swaps = 0;
        ctx->elapsed_ms = 0.0;
    }
}

const char *sort_algo_name(SortAlgo algo) {
    switch (algo) {
        case SORT_INSERTION:       return "insertion_sort";
        case SORT_MERGE_RECURSIVE: return "merge_sort_recursive";
        case SORT_MERGE_ITERATIVE: return "merge_sort_iterative";
        case SORT_HEAP:            return "heap_sort";
        case SORT_QUICK:           return "quick_sort";
        default:                   return "unknown";
    }
}

int record_compare(const AttendanceRecord *a, const AttendanceRecord *b, CmpCtx *ctx) {
    if (ctx) {
        ctx->comparisons++;
    }
    if (a->student_id != b->student_id) {
        return (a->student_id < b->student_id) ? -1 : 1;
    }
    if (a->date_yyyymmdd != b->date_yyyymmdd) {
        return (a->date_yyyymmdd < b->date_yyyymmdd) ? -1 : 1;
    }
    return 0;
}

static double elapsed_ms_since(clock_t t0) {
    return 1000.0 * (double)(clock() - t0) / (double)CLOCKS_PER_SEC;
}

static void swap_records(AttendanceRecord *a, AttendanceRecord *b, CmpCtx *ctx) {
    AttendanceRecord tmp = *a;
    *a = *b;
    *b = tmp;
    if (ctx) {
        ctx->swaps++;
        ctx->moves += 3;
    }
}

int insertion_sort(AttendanceRecord *arr, size_t n, CmpCtx *ctx) {
    if (!arr && n > 0) {
        return -1;
    }
    CmpCtx local;
    CmpCtx *c = ctx ? ctx : &local;
    cmp_ctx_reset(c);

    clock_t t0 = clock();
    for (size_t i = 1; i < n; ++i) {
        if (record_compare(&arr[i - 1], &arr[i], c) <= 0) {
            continue;
        }
        AttendanceRecord key = arr[i];
        arr[i] = arr[i - 1];
        c->moves += 2;
        size_t j = i - 1;
        while (j > 0 && record_compare(&arr[j - 1], &key, c) > 0) {
            arr[j] = arr[j - 1];
            c->moves++;
            j--;
        }
        arr[j] = key;
        c->moves++;
    }
    c->elapsed_ms = elapsed_ms_since(t0);
    return 0;
}

static void merge_runs(AttendanceRecord *arr, AttendanceRecord *tmp,
                       size_t left, size_t mid, size_t right, CmpCtx *c) {
    size_t i = left;
    size_t j = mid;
    size_t k = left;

    while (i < mid && j < right) {
        if (record_compare(&arr[i], &arr[j], c) <= 0) {
            tmp[k++] = arr[i++];
        } else {
            tmp[k++] = arr[j++];
        }
        c->moves++;
    }
    while (i < mid) {
        tmp[k++] = arr[i++];
        c->moves++;
    }
    while (j < right) {
        tmp[k++] = arr[j++];
        c->moves++;
    }

    size_t len = right - left;
    memcpy(arr + left, tmp + left, len * sizeof(AttendanceRecord));
    c->moves += len;
}

static void merge_sort_rec_impl(AttendanceRecord *arr, AttendanceRecord *tmp,
                                size_t left, size_t right, CmpCtx *c) {
    if (right - left <= 1) {
        return;
    }
    size_t mid = left + (right - left) / 2;
    merge_sort_rec_impl(arr, tmp, left, mid, c);
    merge_sort_rec_impl(arr, tmp, mid, right, c);
    merge_runs(arr, tmp, left, mid, right, c);
}

int merge_sort_recursive(AttendanceRecord *arr, size_t n, CmpCtx *ctx) {
    if (!arr && n > 0) {
        return -1;
    }
    CmpCtx local;
    CmpCtx *c = ctx ? ctx : &local;
    cmp_ctx_reset(c);
    if (n <= 1) {
        return 0;
    }

    AttendanceRecord *tmp = (AttendanceRecord *)malloc(n * sizeof(AttendanceRecord));
    if (!tmp) {
        return -1;
    }
    clock_t t0 = clock();
    merge_sort_rec_impl(arr, tmp, 0, n, c);
    c->elapsed_ms = elapsed_ms_since(t0);
    free(tmp);
    return 0;
}

int merge_sort_iterative(AttendanceRecord *arr, size_t n, CmpCtx *ctx) {
    if (!arr && n > 0) {
        return -1;
    }
    CmpCtx local;
    CmpCtx *c = ctx ? ctx : &local;
    cmp_ctx_reset(c);
    if (n <= 1) {
        return 0;
    }

    AttendanceRecord *tmp = (AttendanceRecord *)malloc(n * sizeof(AttendanceRecord));
    if (!tmp) {
        return -1;
    }
    clock_t t0 = clock();
    for (size_t width = 1; width < n; width *= 2) {
        for (size_t left = 0; left < n; left += 2 * width) {
            size_t mid = left + width;
            if (mid >= n) {
                continue;
            }
            size_t right = (left + 2 * width < n) ? (left + 2 * width) : n;
            merge_runs(arr, tmp, left, mid, right, c);
        }
        if (width > n / 2) {
            break;
        }
    }
    c->elapsed_ms = elapsed_ms_since(t0);
    free(tmp);
    return 0;
}

static void sift_down(AttendanceRecord *arr, size_t heap_size, size_t root, CmpCtx *c) {
    size_t idx = root;
    for (;;) {
        size_t left = 2 * idx + 1;
        if (left >= heap_size) {
            break;
        }
        size_t largest = idx;
        if (record_compare(&arr[left], &arr[largest], c) > 0) {
            largest = left;
        }
        size_t right = left + 1;
        if (right < heap_size && record_compare(&arr[right], &arr[largest], c) > 0) {
            largest = right;
        }
        if (largest == idx) {
            break;
        }
        swap_records(&arr[idx], &arr[largest], c);
        idx = largest;
    }
}

int heap_sort(AttendanceRecord *arr, size_t n, CmpCtx *ctx) {
    if (!arr && n > 0) {
        return -1;
    }
    CmpCtx local;
    CmpCtx *c = ctx ? ctx : &local;
    cmp_ctx_reset(c);
    if (n <= 1) {
        return 0;
    }

    clock_t t0 = clock();
    for (size_t idx = n / 2; idx > 0; --idx) {
        sift_down(arr, n, idx - 1, c);
    }
    for (size_t end = n; end > 1; --end) {
        swap_records(&arr[0], &arr[end - 1], c);
        sift_down(arr, end - 1, 0, c);
    }
    c->elapsed_ms = elapsed_ms_since(t0);
    return 0;
}

static size_t partition_median3(AttendanceRecord *arr, size_t lo, size_t hi, CmpCtx *c) {
    size_t mid = lo + (hi - lo) / 2;
    size_t last = hi - 1;

    if (record_compare(&arr[lo], &arr[mid], c) > 0) {
        swap_records(&arr[lo], &arr[mid], c);
    }
    if (record_compare(&arr[mid], &arr[last], c) > 0) {
        swap_records(&arr[mid], &arr[last], c);
        if (record_compare(&arr[lo], &arr[mid], c) > 0) {
            swap_records(&arr[lo], &arr[mid], c);
        }
    }

    AttendanceRecord pivot = arr[mid];
    c->moves++;

    size_t i = lo;
    size_t j = last;
    for (;;) {
        do {
            i++;
        } while (i < last && record_compare(&arr[i], &pivot, c) < 0);
        do {
            j--;
        } while (j > lo && record_compare(&arr[j], &pivot, c) > 0);
        if (i >= j) {
            return j + 1;
        }
        swap_records(&arr[i], &arr[j], c);
    }
}

static void quick_sort_impl(AttendanceRecord *arr, size_t lo, size_t hi, CmpCtx *c) {
    while (hi - lo > 1) {
        if (hi - lo == 2) {
            if (record_compare(&arr[lo], &arr[lo + 1], c) > 0) {
                swap_records(&arr[lo], &arr[lo + 1], c);
            }
            return;
        }
        size_t split = partition_median3(arr, lo, hi, c);
        if (split - lo < hi - split) {
            quick_sort_impl(arr, lo, split, c);
            lo = split;
        } else {
            quick_sort_impl(arr, split, hi, c);
            hi = split;
        }
    }
}

int quick_sort(AttendanceRecord *arr, size_t n, CmpCtx *ctx) {
    if (!arr && n > 0) {
        return -1;
    }
    CmpCtx local;
    CmpCtx *c = ctx ? ctx : &local;
    cmp_ctx_reset(c);
    if (n <= 1) {
        return 0;
    }

    clock_t t0 = clock();
    quick_sort_impl(arr, 0, n, c);
    c->elapsed_ms = elapsed_ms_since(t0);
    return 0;
}
