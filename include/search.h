#ifndef SEARCH_H
#define SEARCH_H

#include "record.h"

#define SEARCH_OK           0
#define SEARCH_NOT_FOUND   -1
#define SEARCH_ERR_UNSORTED -2
#define SEARCH_ERR_INVALID -3

typedef enum SearchStrategy {
    SEARCH_STRATEGY_LINEAR            = 0,
    SEARCH_STRATEGY_BINARY            = 1,
    SEARCH_STRATEGY_BINARY_AFTER_SORT = 2
} SearchStrategy;

#define SEARCH_CAL_MAX_POINTS 12

typedef struct SearchCalibration {
    double linear_us_per_elem;
    double linear_overhead_us;
    double binary_us_per_step;
    double binary_overhead_us;
    double sort_us_per_nlogn;
    size_t sorted_min_n;
    int    is_calibrated;
    size_t n_points;
    size_t pt_n[SEARCH_CAL_MAX_POINTS];
    double pt_lin_us[SEARCH_CAL_MAX_POINTS];
    double pt_bin_us[SEARCH_CAL_MAX_POINTS];
    double pt_sort_us[SEARCH_CAL_MAX_POINTS];
} SearchCalibration;

const char    *search_error_string(int code);
const char    *search_strategy_name(SearchStrategy s);

bool           is_sorted_by_id(const AttendanceRecord *arr, size_t n);
bool           is_sorted_by_id_date(const AttendanceRecord *arr, size_t n);

int            linear_search_id(const AttendanceRecord *arr, size_t n, int student_id,
                                size_t *out_index, uint64_t *out_comparisons);
int            linear_search_name(const AttendanceRecord *arr, size_t n, const char *name,
                                  size_t *out_index, uint64_t *out_comparisons);

int            binary_search_id(const AttendanceRecord *arr, size_t n, int student_id,
                                size_t *out_index, uint64_t *out_comparisons);
int            binary_search_id_recursive(const AttendanceRecord *arr, size_t n, int student_id,
                                          size_t *out_index, uint64_t *out_comparisons);
int            binary_search_id_presorted(const AttendanceRecord *arr, size_t n, int student_id,
                                          size_t *out_index, uint64_t *out_comparisons);
int            binary_search_id_recursive_presorted(const AttendanceRecord *arr, size_t n, int student_id,
                                                    size_t *out_index, uint64_t *out_comparisons);
int            binary_search_id_range(const AttendanceRecord *arr, size_t n, int student_id,
                                      size_t *out_first, size_t *out_count, uint64_t *out_comparisons);

void           search_set_calibration(const SearchCalibration *cal);
SearchStrategy decide_search_strategy(size_t n, int is_sorted, size_t expected_queries, double cost_of_sort);

int            catalog_linear_search_id(const AttendanceCatalog *cat, int student_id,
                                        size_t *out_index, uint64_t *out_comparisons);
int            catalog_linear_search_name(const AttendanceCatalog *cat, const char *name,
                                          size_t *out_index, uint64_t *out_comparisons);
int            catalog_binary_search_id(const AttendanceCatalog *cat, int student_id,
                                        size_t *out_index, uint64_t *out_comparisons);
int            catalog_binary_search_id_recursive(const AttendanceCatalog *cat, int student_id,
                                                  size_t *out_index, uint64_t *out_comparisons);
int            catalog_find_all_by_id(const AttendanceCatalog *cat, int student_id,
                                      size_t *out_first, size_t *out_count, uint64_t *out_comparisons);

#endif
