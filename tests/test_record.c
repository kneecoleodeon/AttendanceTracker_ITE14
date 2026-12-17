#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "engine.h"

int main(void) {
    AttendanceCatalog *cat = catalog_create(2);
    assert(cat != NULL && catalog_get_count(cat) == 0);

    AttendanceRecord r1 = {20260001, "Alice Santos", "ITE14", 20260105, 'A'};
    AttendanceRecord r2 = {20260001, "Alice Santos", "ITE14", 20260107, 'A'};
    AttendanceRecord r3 = {20260001, "Alice Santos", "ITE14", 20260106, 'P'};
    assert(catalog_add(cat, &r1) == 0);
    assert(catalog_add(cat, &r2) == 0);
    assert(catalog_add(cat, &r3) == 0);
    assert(catalog_get_count(cat) == 3);
    assert(catalog_get_student_id(cat, 1) == 20260001);
    assert(catalog_get_date(cat, 2) == 20260106);
    assert(catalog_get_status(cat, 2) == 'P');
    assert(strcmp(catalog_get_name(cat, 0), "Alice Santos") == 0);
    assert(strcmp(catalog_get_course(cat, 0), "ITE14") == 0);

    AttendanceRecord upd = {20260001, "Alice Santos", "ITE14", 20260106, 'L'};
    assert(catalog_update(cat, 20260001, 20260106, &upd) == 0);
    assert(catalog_get_status(cat, 2) == 'L');
    assert(catalog_delete(cat, 20260001, 20260106) == 0);
    assert(catalog_get_count(cat) == 2);

    char seq[16];
    size_t seq_len = 0;
    assert(catalog_extract_student_statuses(cat, 20260001, seq, sizeof(seq), &seq_len) == 0);
    assert(seq_len == 2 && strcmp(seq, "AA") == 0);

    assert(catalog_save_file(cat, "test_record_tmp.txt") == 0);
    AttendanceCatalog *loaded = catalog_create(4);
    assert(catalog_load_file(loaded, "test_record_tmp.txt") == 2);
    assert(catalog_get_count(loaded) == 2);
    remove("test_record_tmp.txt");
    catalog_destroy(loaded);
    catalog_destroy(cat);

    AttendanceCatalog *g1 = catalog_generate(1000, DATA_ORDER_RANDOM, DEFAULT_RNG_SEED);
    AttendanceCatalog *g2 = catalog_generate(1000, DATA_ORDER_RANDOM, DEFAULT_RNG_SEED);
    AttendanceCatalog *gs = catalog_generate(1000, DATA_ORDER_SORTED, DEFAULT_RNG_SEED);
    AttendanceCatalog *gr = catalog_generate(1000, DATA_ORDER_REVERSE, DEFAULT_RNG_SEED);
    for (size_t i = 0; i < 1000; ++i) {
        assert(catalog_get_student_id(g1, i) == catalog_get_student_id(g2, i));
        assert(catalog_get_student_id(gs, i) == catalog_get_student_id(gr, 999 - i));
    }
    catalog_destroy(g1);
    catalog_destroy(g2);
    catalog_destroy(gs);
    catalog_destroy(gr);

    printf("All record tests passed.\n");
    return 0;
}
