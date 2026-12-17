#include <assert.h>
#include <stdio.h>
#include "engine.h"

int main(void) {
    size_t idx = 0, cnt = 0;
    uint64_t comps = 0;
    AttendanceRecord one = {1001, "Alpha One", "ITE14", 20260105, 'P'};

    assert(linear_search_id(&one, 0, 1001, &idx, &comps) == SEARCH_NOT_FOUND);
    assert(binary_search_id(&one, 0, 1001, &idx, &comps) == SEARCH_NOT_FOUND);
    assert(binary_search_id_recursive(&one, 0, 1001, &idx, &comps) == SEARCH_NOT_FOUND);

    assert(linear_search_id(&one, 1, 1001, &idx, &comps) == SEARCH_OK && idx == 0);
    assert(binary_search_id(&one, 1, 1001, &idx, &comps) == SEARCH_OK && idx == 0);
    assert(binary_search_id(&one, 1, 9999, &idx, &comps) == SEARCH_NOT_FOUND);

    AttendanceRecord arr[7] = {
        {10, "First Student", "ITE14", 20260105, 'P'},
        {20, "Dup Student",   "ITE14", 20260105, 'P'},
        {20, "Dup Student",   "ITE14", 20260106, 'A'},
        {20, "Dup Student",   "ITE14", 20260107, 'L'},
        {40, "Mid Student",   "ITE14", 20260105, 'P'},
        {40, "Mid Student",   "ITE14", 20260106, 'P'},
        {90, "Last Student",  "ITE14", 20260105, 'P'}
    };
    assert(binary_search_id(arr, 7, 10, &idx, &comps) == SEARCH_OK && idx == 0);
    assert(binary_search_id(arr, 7, 90, &idx, &comps) == SEARCH_OK && idx == 6);
    assert(binary_search_id(arr, 7, 20, &idx, &comps) == SEARCH_OK && idx == 1);
    assert(binary_search_id_recursive(arr, 7, 20, &idx, &comps) == SEARCH_OK && idx == 1);
    assert(binary_search_id_range(arr, 7, 20, &idx, &cnt, &comps) == SEARCH_OK && idx == 1 && cnt == 3);
    assert(binary_search_id(arr, 7, 30, &idx, &comps) == SEARCH_NOT_FOUND);
    assert(linear_search_name(arr, 7, "Last Student", &idx, &comps) == SEARCH_OK && idx == 6);

    AttendanceRecord uns[3] = {
        {30, "C", "ITE14", 20260105, 'P'},
        {10, "A", "ITE14", 20260105, 'P'},
        {20, "B", "ITE14", 20260105, 'P'}
    };
    assert(binary_search_id(uns, 3, 10, &idx, &comps) == SEARCH_ERR_UNSORTED);
    assert(binary_search_id_recursive(uns, 3, 10, &idx, &comps) == SEARCH_ERR_UNSORTED);

    assert(decide_search_strategy(10000, 1, 1, 0.0) == SEARCH_STRATEGY_BINARY);
    assert(decide_search_strategy(10000, 0, 1, 5000.0) == SEARCH_STRATEGY_LINEAR);
    assert(decide_search_strategy(10000, 0, 5000, 500.0) == SEARCH_STRATEGY_BINARY_AFTER_SORT);

    printf("All search tests passed.\n");
    return 0;
}
