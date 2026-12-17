#include <assert.h>
#include <stdio.h>
#include "engine.h"

static uint64_t checksum(const AttendanceCatalog *cat) {
    uint64_t h = 0;
    size_t n = catalog_get_count(cat);
    for (size_t i = 0; i < n; ++i) {
        AttendanceRecord r;
        catalog_get_record(cat, i, &r);
        uint64_t v = (uint64_t)(uint32_t)r.student_id * 1000003ULL
                   + (uint64_t)(uint32_t)r.date_yyyymmdd * 31ULL
                   + (uint64_t)(unsigned char)r.status;
        h ^= v + 0x9e3779b97f4a7c15ULL;
    }
    return h;
}

int main(void) {
    const SortAlgo algos[5] = {
        SORT_INSERTION, SORT_MERGE_RECURSIVE, SORT_MERGE_ITERATIVE, SORT_HEAP, SORT_QUICK
    };
    const DataOrder orders[3] = {DATA_ORDER_RANDOM, DATA_ORDER_SORTED, DATA_ORDER_REVERSE};

    for (int a = 0; a < 5; ++a) {
        CmpCtx ctx;
        AttendanceCatalog *cd = catalog_create(4);
        AttendanceRecord d[4] = {
            {10, "A", "ITE14", 20260109, 'P'},
            {10, "A", "ITE14", 20260105, 'A'},
            {10, "A", "ITE14", 20260107, 'L'},
            {10, "A", "ITE14", 20260106, 'P'}
        };
        for (int i = 0; i < 4; ++i) catalog_add(cd, &d[i]);
        assert(catalog_sort(cd, algos[a], &ctx) == 0);
        assert(catalog_get_date(cd, 0) == 20260105 && catalog_get_date(cd, 3) == 20260109);
        catalog_destroy(cd);

        for (int o = 0; o < 3; ++o) {
            AttendanceCatalog *cat = catalog_generate(1000, orders[o], DEFAULT_RNG_SEED);
            uint64_t before = checksum(cat);
            assert(catalog_sort(cat, algos[a], &ctx) == 0);
            assert(checksum(cat) == before);
            for (size_t i = 1; i < 1000; ++i) {
                int id0 = catalog_get_student_id(cat, i - 1);
                int id1 = catalog_get_student_id(cat, i);
                int dt0 = catalog_get_date(cat, i - 1);
                int dt1 = catalog_get_date(cat, i);
                assert(id0 < id1 || (id0 == id1 && dt0 <= dt1));
            }
            catalog_destroy(cat);
        }
    }

    printf("All sort tests passed.\n");
    return 0;
}
