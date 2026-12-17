#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "engine.h"

int main(void) {
    HashTable *ht = hash_create(7, false);
    AttendanceRecord out;
    uint64_t probes = 0;

    assert(hash_find(ht, 100, &out, &probes) == HASH_NOT_FOUND);
    assert(hash_delete(ht, 100, &probes) == HASH_NOT_FOUND);

    for (int i = 1; i <= 7; ++i) {
        AttendanceRecord r = {20260000 + i, "Student", "ITE14", 20260105, 'P'};
        assert(hash_insert(ht, &r, &probes) == HASH_OK);
    }
    AttendanceRecord extra = {20269999, "Extra", "ITE14", 20260105, 'A'};
    assert(hash_insert(ht, &extra, &probes) == HASH_ERR_FULL);

    assert(hash_delete(ht, 20260002, &probes) == HASH_OK);
    assert(hash_delete(ht, 20260005, &probes) == HASH_OK);
    assert(hash_get_tombstone_count(ht) == 2);
    for (int i = 1; i <= 7; ++i) {
        if (i == 2 || i == 5) continue;
        assert(hash_find(ht, 20260000 + i, &out, &probes) == HASH_OK);
    }
    assert(hash_insert(ht, &extra, &probes) == HASH_OK);
    assert(hash_find(ht, 20269999, &out, &probes) == HASH_OK);
    hash_destroy(ht);

    AttendanceCatalog *cat = catalog_generate(1000, DATA_ORDER_RANDOM, DEFAULT_RNG_SEED);
    HashTable *auto_ht = hash_create(16, true);
    assert(catalog_populate_hash(cat, auto_ht) == HASH_OK);
    assert(hash_get_count(auto_ht) == 100);
    assert(hash_get_load_factor(auto_ht) <= 0.75);
    hash_destroy(auto_ht);
    catalog_destroy(cat);

    printf("All hash tests passed.\n");
    return 0;
}
