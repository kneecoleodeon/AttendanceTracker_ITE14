#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "engine.h"

typedef struct TestStats {
    int passed;
    int failed;
} TestStats;

static void check_cond(TestStats *st, int cond, const char *label) {
    if (cond) {
        st->passed++;
        printf("[PASS] %s\n", label);
    } else {
        st->failed++;
        printf("[FAIL] %s\n", label);
    }
}

static uint64_t catalog_checksum(const AttendanceCatalog *cat) {
    uint64_t h = 0;
    size_t n = catalog_get_count(cat);
    for (size_t i = 0; i < n; ++i) {
        AttendanceRecord r;
        if (catalog_get_record(cat, i, &r) == 0) {
            uint64_t v = (uint64_t)(uint32_t)r.student_id * 1000003ULL
                       + (uint64_t)(uint32_t)r.date_yyyymmdd * 31ULL
                       + (uint64_t)(unsigned char)r.status;
            h ^= v + 0x9e3779b97f4a7c15ULL;
        }
    }
    return h;
}

static void test_catalog_and_generator(TestStats *st) {
    AttendanceCatalog *c = catalog_create(2);
    check_cond(st, c != NULL && catalog_get_count(c) == 0,
               "catalog_create produces empty opaque catalog");

    AttendanceRecord r1 = {20260001, "Alice Santos", "ITE14", 20260105, 'A'};
    AttendanceRecord r2 = {20260001, "Alice Santos", "ITE14", 20260107, 'A'};
    AttendanceRecord r3 = {20260001, "Alice Santos", "ITE14", 20260106, 'P'};
    check_cond(st, catalog_add(c, &r1) == 0 && catalog_add(c, &r2) == 0 && catalog_add(c, &r3) == 0,
               "catalog_add inserts records and resizes dynamically");
    check_cond(st, catalog_get_count(c) == 3 &&
                   catalog_get_student_id(c, 1) == 20260001 &&
                   catalog_get_date(c, 2) == 20260106 &&
                   catalog_get_status(c, 2) == 'P' &&
                   strcmp(catalog_get_name(c, 0), "Alice Santos") == 0 &&
                   strcmp(catalog_get_course(c, 0), "ITE14") == 0,
               "catalog accessor functions return expected field values");

    char seq[16];
    size_t seq_len = 0;
    int erc = catalog_extract_student_statuses(c, 20260001, seq, sizeof(seq), &seq_len);
    check_cond(st, erc == 0 && seq_len == 3 && strcmp(seq, "APA") == 0,
               "catalog_extract_student_statuses orders student sessions chronologically");
    catalog_destroy(c);

    AttendanceCatalog *g_rand1 = catalog_generate(1000, DATA_ORDER_RANDOM, DEFAULT_RNG_SEED);
    AttendanceCatalog *g_rand2 = catalog_generate(1000, DATA_ORDER_RANDOM, DEFAULT_RNG_SEED);
    AttendanceCatalog *g_sort  = catalog_generate(1000, DATA_ORDER_SORTED, DEFAULT_RNG_SEED);
    AttendanceCatalog *g_rev   = catalog_generate(1000, DATA_ORDER_REVERSE, DEFAULT_RNG_SEED);

    int same_seed_ok = (g_rand1 && g_rand2 &&
                        catalog_get_count(g_rand1) == 1000 &&
                        catalog_get_count(g_rand2) == 1000);
    for (size_t i = 0; same_seed_ok && i < 1000; ++i) {
        if (catalog_get_student_id(g_rand1, i) != catalog_get_student_id(g_rand2, i) ||
            catalog_get_date(g_rand1, i) != catalog_get_date(g_rand2, i) ||
            catalog_get_status(g_rand1, i) != catalog_get_status(g_rand2, i)) {
            same_seed_ok = 0;
        }
    }
    check_cond(st, same_seed_ok, "catalog_generate is reproducible with fixed seed");

    int rev_ok = (g_sort && g_rev && catalog_get_count(g_sort) == 1000);
    for (size_t i = 0; rev_ok && i < 1000; ++i) {
        if (catalog_get_student_id(g_sort, i) != catalog_get_student_id(g_rev, 999 - i) ||
            catalog_get_date(g_sort, i) != catalog_get_date(g_rev, 999 - i)) {
            rev_ok = 0;
        }
    }
    check_cond(st, rev_ok, "catalog_generate reverse order mirrors sorted order exactly");

    catalog_destroy(g_rand1);
    catalog_destroy(g_rand2);
    catalog_destroy(g_sort);
    catalog_destroy(g_rev);
}

static void test_search_module(TestStats *st) {
    size_t idx = 0, cnt = 0;
    uint64_t comps = 0;
    AttendanceRecord one = {1001, "Alpha One", "ITE14", 20260105, 'P'};

    check_cond(st, linear_search_id(&one, 0, 1001, &idx, &comps) == SEARCH_NOT_FOUND &&
                   binary_search_id(&one, 0, 1001, &idx, &comps) == SEARCH_NOT_FOUND &&
                   binary_search_id_recursive(&one, 0, 1001, &idx, &comps) == SEARCH_NOT_FOUND,
               "search edge case: empty array returns SEARCH_NOT_FOUND");

    check_cond(st, linear_search_id(&one, 1, 1001, &idx, &comps) == SEARCH_OK && idx == 0 &&
                   linear_search_id(&one, 1, 9999, &idx, &comps) == SEARCH_NOT_FOUND &&
                   binary_search_id(&one, 1, 1001, &idx, &comps) == SEARCH_OK && idx == 0 &&
                   binary_search_id(&one, 1, 9999, &idx, &comps) == SEARCH_NOT_FOUND &&
                   binary_search_id_recursive(&one, 1, 1001, &idx, &comps) == SEARCH_OK && idx == 0,
               "search edge case: single element hit and miss");

    AttendanceRecord arr[7] = {
        {10, "First Student", "ITE14", 20260105, 'P'},
        {20, "Dup Student",   "ITE14", 20260105, 'P'},
        {20, "Dup Student",   "ITE14", 20260106, 'A'},
        {20, "Dup Student",   "ITE14", 20260107, 'L'},
        {40, "Mid Student",   "ITE14", 20260105, 'P'},
        {40, "Mid Student",   "ITE14", 20260106, 'P'},
        {90, "Last Student",  "ITE14", 20260105, 'P'}
    };
    check_cond(st, binary_search_id(arr, 7, 10, &idx, &comps) == SEARCH_OK && idx == 0 &&
                   binary_search_id(arr, 7, 90, &idx, &comps) == SEARCH_OK && idx == 6 &&
                   linear_search_id(arr, 7, 10, &idx, &comps) == SEARCH_OK && idx == 0 &&
                   linear_search_id(arr, 7, 90, &idx, &comps) == SEARCH_OK && idx == 6,
               "search edge case: first and last elements found");

    check_cond(st, binary_search_id(arr, 7, 20, &idx, &comps) == SEARCH_OK && idx == 1 &&
                   binary_search_id_recursive(arr, 7, 20, &idx, &comps) == SEARCH_OK && idx == 1 &&
                   binary_search_id_range(arr, 7, 20, &idx, &cnt, &comps) == SEARCH_OK &&
                   idx == 1 && cnt == 3,
               "search edge case: duplicate student_ids return first index and full session count");

    check_cond(st, binary_search_id(arr, 7, 5, &idx, &comps) == SEARCH_NOT_FOUND &&
                   binary_search_id(arr, 7, 30, &idx, &comps) == SEARCH_NOT_FOUND &&
                   binary_search_id(arr, 7, 999, &idx, &comps) == SEARCH_NOT_FOUND &&
                   linear_search_id(arr, 7, 30, &idx, &comps) == SEARCH_NOT_FOUND,
               "search edge case: missing keys (low/mid/high) return SEARCH_NOT_FOUND");

    check_cond(st, linear_search_name(arr, 7, "Last Student", &idx, &comps) == SEARCH_OK && idx == 6 &&
                   linear_search_name(arr, 7, "Nobody", &idx, &comps) == SEARCH_NOT_FOUND,
               "linear_search_name locates matching name and reports missing name");

    AttendanceRecord uns[4] = {
        {30, "C", "ITE14", 20260105, 'P'},
        {10, "A", "ITE14", 20260105, 'P'},
        {20, "B", "ITE14", 20260105, 'P'},
        {40, "D", "ITE14", 20260105, 'P'}
    };
    check_cond(st, binary_search_id(uns, 4, 10, &idx, &comps) == SEARCH_ERR_UNSORTED &&
                   binary_search_id_recursive(uns, 4, 10, &idx, &comps) == SEARCH_ERR_UNSORTED &&
                   binary_search_id_range(uns, 4, 10, &idx, &cnt, &comps) == SEARCH_ERR_UNSORTED,
               "binary_search rejects unsorted raw array with SEARCH_ERR_UNSORTED");

    AttendanceCatalog *rnd = catalog_generate(200, DATA_ORDER_RANDOM, DEFAULT_RNG_SEED);
    check_cond(st, catalog_binary_search_id(rnd, 20260001, &idx, &comps) == SEARCH_ERR_UNSORTED,
               "catalog_binary_search_id rejects unsorted catalog with SEARCH_ERR_UNSORTED");
    check_cond(st, catalog_linear_search_id(rnd, 20260001, &idx, &comps) == SEARCH_OK,
               "catalog_linear_search_id succeeds on unsorted catalog");
    catalog_destroy(rnd);

    check_cond(st, decide_search_strategy(10000, 1, 1, 0.0) == SEARCH_STRATEGY_BINARY &&
                   decide_search_strategy(10000, 0, 1, 5000.0) == SEARCH_STRATEGY_LINEAR &&
                   decide_search_strategy(10000, 0, 5000, 500.0) == SEARCH_STRATEGY_BINARY_AFTER_SORT,
               "decide_search_strategy selects LINEAR, BINARY, and BINARY_AFTER_SORT appropriately");
}

static void test_sort_module(TestStats *st) {
    const SortAlgo algos[5] = {
        SORT_INSERTION, SORT_MERGE_RECURSIVE, SORT_MERGE_ITERATIVE, SORT_HEAP, SORT_QUICK
    };
    const DataOrder orders[3] = {DATA_ORDER_RANDOM, DATA_ORDER_SORTED, DATA_ORDER_REVERSE};

    int all_edge_ok = 1;
    int all_1k_ok = 1;
    for (int a = 0; a < 5; ++a) {
        CmpCtx ctx;
        AttendanceCatalog *empty = catalog_create(4);
        if (catalog_sort(empty, algos[a], &ctx) != 0) all_edge_ok = 0;
        catalog_destroy(empty);

        AttendanceCatalog *c1 = catalog_create(4);
        AttendanceRecord one = {42, "Solo", "ITE14", 20260105, 'P'};
        catalog_add(c1, &one);
        if (catalog_sort(c1, algos[a], &ctx) != 0 || catalog_get_student_id(c1, 0) != 42) {
            all_edge_ok = 0;
        }
        catalog_destroy(c1);

        AttendanceCatalog *cd = catalog_create(4);
        AttendanceRecord d[4] = {
            {10, "A", "ITE14", 20260109, 'P'},
            {10, "A", "ITE14", 20260105, 'A'},
            {10, "A", "ITE14", 20260107, 'L'},
            {10, "A", "ITE14", 20260106, 'P'}
        };
        for (int i = 0; i < 4; ++i) catalog_add(cd, &d[i]);
        if (catalog_sort(cd, algos[a], &ctx) != 0 ||
            catalog_get_date(cd, 0) != 20260105 ||
            catalog_get_date(cd, 1) != 20260106 ||
            catalog_get_date(cd, 2) != 20260107 ||
            catalog_get_date(cd, 3) != 20260109) {
            all_edge_ok = 0;
        }
        catalog_destroy(cd);

        for (int o = 0; o < 3; ++o) {
            AttendanceCatalog *cat = catalog_generate(1000, orders[o], DEFAULT_RNG_SEED);
            uint64_t before = catalog_checksum(cat);
            if (catalog_sort(cat, algos[a], &ctx) != 0 || catalog_checksum(cat) != before) {
                all_1k_ok = 0;
            }
            for (size_t i = 1; i < 1000; ++i) {
                int id0 = catalog_get_student_id(cat, i - 1);
                int id1 = catalog_get_student_id(cat, i);
                int dt0 = catalog_get_date(cat, i - 1);
                int dt1 = catalog_get_date(cat, i);
                if (id0 > id1 || (id0 == id1 && dt0 > dt1)) {
                    all_1k_ok = 0;
                    break;
                }
            }
            size_t found_idx = 0;
            uint64_t scomps = 0;
            if (catalog_binary_search_id(cat, 20260050, &found_idx, &scomps) != SEARCH_OK) {
                all_1k_ok = 0;
            }
            catalog_destroy(cat);
        }
    }
    check_cond(st, all_edge_ok, "all 5 sorts pass empty, 1-element, and secondary-date edge cases");
    check_cond(st, all_1k_ok, "all 5 sorts pass n=1000 across random/sorted/reverse with multiset preservation");
}

static void test_hash_module(TestStats *st) {
    HashTable *ht = hash_create(7, false);
    AttendanceRecord out;
    uint64_t probes = 0;

    check_cond(st, ht != NULL &&
                   hash_find(ht, 100, &out, &probes) == HASH_NOT_FOUND &&
                   hash_delete(ht, 100, &probes) == HASH_NOT_FOUND,
               "hash empty-table find and delete return HASH_NOT_FOUND");

    int fill_ok = 1;
    for (int i = 1; i <= 7; ++i) {
        AttendanceRecord r = {20260000 + i, "Student", "ITE14", 20260105, 'P'};
        if (hash_insert(ht, &r, &probes) != HASH_OK) fill_ok = 0;
    }
    AttendanceRecord extra = {20269999, "Extra", "ITE14", 20260105, 'A'};
    check_cond(st, fill_ok && hash_get_count(ht) == 7 &&
                   hash_insert(ht, &extra, &probes) == HASH_ERR_FULL,
               "fixed-capacity hash table inserts 7 keys and reports HASH_ERR_FULL when full");

    AttendanceRecord upd = {20260004, "Updated Student", "ITE14", 20260106, 'L'};
    check_cond(st, hash_insert(ht, &upd, &probes) == HASH_OK &&
                   hash_find(ht, 20260004, &out, &probes) == HASH_OK &&
                   strcmp(out.name, "Updated Student") == 0 && out.status == 'L',
               "hash_insert updates existing student_id in place even when table is full");

    int del_ok = (hash_delete(ht, 20260002, &probes) == HASH_OK &&
                  hash_delete(ht, 20260005, &probes) == HASH_OK &&
                  hash_get_tombstone_count(ht) == 2 &&
                  hash_find(ht, 20260002, &out, &probes) == HASH_NOT_FOUND &&
                  hash_find(ht, 20260005, &out, &probes) == HASH_NOT_FOUND);
    for (int i = 1; del_ok && i <= 7; ++i) {
        if (i == 2 || i == 5) continue;
        if (hash_find(ht, 20260000 + i, &out, &probes) != HASH_OK) {
            del_ok = 0;
        }
    }
    check_cond(st, del_ok, "hash_delete tombstones preserve probe chains for remaining keys");

    check_cond(st, hash_insert(ht, &extra, &probes) == HASH_OK &&
                   hash_get_tombstone_count(ht) == 1 &&
                   hash_find(ht, 20269999, &out, &probes) == HASH_OK,
               "hash_insert reclaims tombstones cleanly");
    hash_destroy(ht);

    AttendanceCatalog *cat = catalog_generate(1000, DATA_ORDER_RANDOM, DEFAULT_RNG_SEED);
    HashTable *auto_ht = hash_create(16, true);
    check_cond(st, catalog_populate_hash(cat, auto_ht) == HASH_OK &&
                   hash_get_count(auto_ht) == 100 &&
                   hash_get_load_factor(auto_ht) <= 0.75 &&
                   hash_find(auto_ht, 20260077, &out, &probes) == HASH_OK,
               "auto-resizing hash table populates 100 unique students from 1000-record catalog");
    hash_destroy(auto_ht);
    catalog_destroy(cat);
}

static void test_dc_greedy_module(TestStats *st) {
    const char *fixed_cases[7] = {"", "P", "A", "PPPLPP", "AAAAAA", "AAPAAAPAA", "PAAAPAAAP"};
    int fixed_ok = 1;
    for (int i = 0; i < 7; ++i) {
        size_t len = strlen(fixed_cases[i]);
        AbsenceRunResult bf = longest_absence_bruteforce(fixed_cases[i], len);
        AbsenceRunResult dc = longest_absence_dc(fixed_cases[i], len);
        AbsenceRunResult gr = longest_absence_greedy(fixed_cases[i], len);
        if (dc.max_len != bf.max_len || dc.start_index != bf.start_index || dc.end_index != bf.end_index ||
            gr.max_len != bf.max_len || gr.start_index != bf.start_index || gr.end_index != bf.end_index) {
            fixed_ok = 0;
        }
    }
    check_cond(st, fixed_ok, "D&C and Greedy match brute-force on empty/single/tie/crossing cases");

    uint64_t rng = 987654321ULL;
    const char chars[3] = {'P', 'A', 'L'};
    char buf[24];
    int rand_ok = 1;
    for (int t = 0; t < 2000; ++t) {
        rng ^= rng >> 12; rng ^= rng << 25; rng ^= rng >> 27;
        size_t n = (size_t)((rng * 2685821657736338717ULL) % 20ULL) + 1;
        for (size_t i = 0; i < n; ++i) {
            rng ^= rng >> 12; rng ^= rng << 25; rng ^= rng >> 27;
            uint64_t c = (rng * 2685821657736338717ULL) % 10ULL;
            buf[i] = (c < 5) ? chars[1] : (c < 8 ? chars[0] : chars[2]);
        }
        buf[n] = '\0';
        AbsenceRunResult bf = longest_absence_bruteforce(buf, n);
        AbsenceRunResult dc = longest_absence_dc(buf, n);
        AbsenceRunResult gr = longest_absence_greedy(buf, n);
        if (dc.max_len != bf.max_len || dc.start_index != bf.start_index || dc.end_index != bf.end_index ||
            gr.max_len != bf.max_len || gr.start_index != bf.start_index || gr.end_index != bf.end_index) {
            rand_ok = 0;
            break;
        }
    }
    check_cond(st, rand_ok, "D&C and Greedy match brute-force across 2,000 random sequences (n <= 20)");
}

static int run_tests(void) {
    TestStats st = {0, 0};
    printf("=== Running Attendance Tracker Verification Suite ===\n");
    test_catalog_and_generator(&st);
    test_search_module(&st);
    test_sort_module(&st);
    test_hash_module(&st);
    test_dc_greedy_module(&st);
    printf("=== Test Summary: %d passed, %d failed ===\n", st.passed, st.failed);
    return (st.failed == 0) ? 0 : 1;
}

static int run_demo(void) {
    printf("=== Student Attendance Tracker End-to-End Demo ===\n");
    AttendanceCatalog *cat = catalog_generate(1000, DATA_ORDER_RANDOM, DEFAULT_RNG_SEED);
    if (!cat) {
        fprintf(stderr, "Failed to allocate demo catalog.\n");
        return 1;
    }

    size_t n = catalog_get_count(cat);
    int target_id = 20260042;
    size_t idx = 0, span = 0;
    uint64_t comps = 0;

    printf("1. Generated %zu random attendance records (seed=%llu).\n",
           n, (unsigned long long)DEFAULT_RNG_SEED);

    int rc_unsorted = catalog_binary_search_id(cat, target_id, &idx, &comps);
    printf("2. Binary search on unsorted catalog -> %s (code=%d).\n",
           search_error_string(rc_unsorted), rc_unsorted);

    SearchStrategy strat_1 = decide_search_strategy(n, 0, 1, 0.0);
    SearchStrategy strat_500 = decide_search_strategy(n, 0, 500, 0.0);
    printf("3. Decision framework (n=%zu, unsorted): q=1 -> %s | q=500 -> %s.\n",
           n, search_strategy_name(strat_1), search_strategy_name(strat_500));

    CmpCtx sctx;
    catalog_sort(cat, SORT_QUICK, &sctx);
    printf("4. Sorted via quick_sort: comps=%llu, moves=%llu, swaps=%llu, time=%.3f ms.\n",
           (unsigned long long)sctx.comparisons,
           (unsigned long long)sctx.moves,
           (unsigned long long)sctx.swaps,
           sctx.elapsed_ms);

    int rc_bin = catalog_find_all_by_id(cat, target_id, &idx, &span, &comps);
    printf("5. Binary search range for student %d -> %s (first_idx=%zu, sessions=%zu, comps=%llu).\n",
           target_id, search_error_string(rc_bin), idx, span, (unsigned long long)comps);

    HashTable *ht = hash_create(128, true);
    catalog_populate_hash(cat, ht);
    AttendanceRecord found_rec;
    uint64_t probes = 0;
    int rc_ht = hash_find(ht, target_id, &found_rec, &probes);
    printf("6. Hash lookup for student %d -> %s (name=\"%s\", course=%s, probes=%llu, load=%.3f).\n",
           target_id, (rc_ht == HASH_OK) ? "FOUND" : "MISS",
           found_rec.name, found_rec.course_code,
           (unsigned long long)probes, hash_get_load_factor(ht));

    hash_delete(ht, target_id, &probes);
    int rc_after_del = hash_find(ht, target_id, &found_rec, &probes);
    printf("7. After hash_delete(%d): lookup -> %s (tombstones=%zu).\n",
           target_id, (rc_after_del == HASH_NOT_FOUND) ? "NOT_FOUND" : "ERROR",
           hash_get_tombstone_count(ht));

    char statuses[64];
    size_t st_len = 0;
    catalog_extract_student_statuses(cat, target_id, statuses, sizeof(statuses), &st_len);
    AbsenceRunResult dc_r = longest_absence_dc(statuses, st_len);
    AbsenceRunResult gr_r = longest_absence_greedy(statuses, st_len);
    printf("8. Student %d status timeline (%zu sessions): \"%s\"\n"
           "   Longest consecutive absences: D&C=%zu [%zu..%zu], Greedy=%zu [%zu..%zu].\n",
           target_id, st_len, statuses,
           dc_r.max_len, dc_r.start_index, dc_r.end_index,
           gr_r.max_len, gr_r.start_index, gr_r.end_index);

    hash_destroy(ht);
    catalog_destroy(cat);
    printf("=== Demo complete ===\n");
    return 0;
}

static int read_line(const char *prompt, char *buf, size_t size) {
    printf("%s", prompt);
    if (fgets(buf, (int)size, stdin) == NULL) {
        buf[0] = '\0';
        return 0;
    }
    buf[strcspn(buf, "\r\n")] = '\0';
    return 1;
}

static int read_int(const char *prompt, int *out) {
    char buf[64];
    char *end = NULL;
    for (;;) {
        if (!read_line(prompt, buf, sizeof(buf))) {
            return 0;
        }
        long v = strtol(buf, &end, 10);
        if (end != buf && *end == '\0') {
            *out = (int)v;
            return 1;
        }
        printf("  Invalid number, try again.\n");
    }
}

static int read_choice(const char *prompt, int min, int max) {
    int v = max;
    for (;;) {
        if (!read_int(prompt, &v)) {
            return max;
        }
        if (v >= min && v <= max) {
            return v;
        }
        printf("  Please enter a number from %d to %d.\n", min, max);
    }
}

static void read_new_record(AttendanceRecord *r) {
    memset(r, 0, sizeof(*r));
    read_int("  Student ID       : ", &r->student_id);
    read_line("  Name             : ", r->name, sizeof(r->name));
    read_line("  Course Code      : ", r->course_code, sizeof(r->course_code));
    read_int("  Date (YYYYMMDD)  : ", &r->date_yyyymmdd);
    char sbuf[8];
    read_line("  Status (P/A/L)   : ", sbuf, sizeof(sbuf));
    r->status = (sbuf[0] == 'P' || sbuf[0] == 'A' || sbuf[0] == 'L') ? sbuf[0] : 'P';
}

static void attendance_menu(AttendanceCatalog **cat_ptr) {
    int choice;
    do {
        printf("\n=== ATTENDANCE MANAGEMENT (%zu records) ===\n",
               catalog_get_count(*cat_ptr));
        printf("1. View records (first 25)\n");
        printf("2. Add attendance record\n");
        printf("3. Update attendance record\n");
        printf("4. Delete attendance record\n");
        printf("5. Generate new random dataset (1,000 records)\n");
        printf("6. Back to main menu\n");
        choice = read_choice("Select an option: ", 1, 6);

        if (choice == 1) {
            catalog_display_all(*cat_ptr, 25);
        } else if (choice == 2) {
            AttendanceRecord r;
            read_new_record(&r);
            printf(catalog_add(*cat_ptr, &r) == 0 ? "Record added.\n" : "Failed to add record.\n");
        } else if (choice == 3) {
            int sid = 0, dt = 0;
            read_int("  Target Student ID    : ", &sid);
            read_int("  Target Date YYYYMMDD : ", &dt);
            AttendanceRecord r;
            read_new_record(&r);
            printf(catalog_update(*cat_ptr, sid, dt, &r) == 0
                   ? "Record updated.\n" : "Record not found.\n");
        } else if (choice == 4) {
            int sid = 0, dt = 0;
            read_int("  Target Student ID    : ", &sid);
            read_int("  Target Date YYYYMMDD : ", &dt);
            printf(catalog_delete(*cat_ptr, sid, dt) == 0
                   ? "Record deleted.\n" : "Record not found.\n");
        } else if (choice == 5) {
            AttendanceCatalog *gen = catalog_generate(1000, DATA_ORDER_RANDOM, DEFAULT_RNG_SEED);
            if (gen) {
                catalog_destroy(*cat_ptr);
                *cat_ptr = gen;
                printf("Generated 1,000 random attendance records.\n");
            }
        }
    } while (choice != 6);
}

static void search_menu(AttendanceCatalog *cat) {
    int choice;
    do {
        printf("\n=== SEARCH RECORDS ===\n");
        printf("Catalog sorted by ID: %s\n", catalog_get_sorted_hint(cat) ? "yes" : "no");
        printf("1. Auto strategy decision (decide_search_strategy)\n");
        printf("2. Linear search by Student ID\n");
        printf("3. Binary search by Student ID (requires sorted)\n");
        printf("4. Linear search by Student Name\n");
        printf("5. Sort catalog by ID (Quick Sort)\n");
        printf("6. Back to main menu\n");
        choice = read_choice("Select an option: ", 1, 6);

        if (choice == 1) {
            int q = 1;
            read_int("  Expected number of queries: ", &q);
            size_t n = catalog_get_count(cat);
            int sorted = catalog_get_sorted_hint(cat) ? 1 : 0;
            SearchStrategy s = decide_search_strategy(n, sorted, (size_t)(q > 0 ? q : 1), 0.0);
            printf("Recommended strategy for n=%zu, sorted=%s, q=%d -> %s\n",
                   n, sorted ? "yes" : "no", q, search_strategy_name(s));
        } else if (choice == 2 || choice == 3) {
            int sid = 0;
            size_t idx = 0;
            uint64_t comps = 0;
            read_int("  Enter Student ID: ", &sid);
            int rc = (choice == 2)
                ? catalog_linear_search_id(cat, sid, &idx, &comps)
                : catalog_binary_search_id(cat, sid, &idx, &comps);
            if (rc == SEARCH_OK) {
                AttendanceRecord r;
                catalog_get_record(cat, idx, &r);
                printf("Found at index %zu (comparisons=%llu):\n",
                       idx, (unsigned long long)comps);
                catalog_display_record(&r);
            } else {
                printf("Search result: %s (comparisons=%llu)\n",
                       search_error_string(rc), (unsigned long long)comps);
            }
        } else if (choice == 4) {
            char name[64];
            size_t idx = 0;
            uint64_t comps = 0;
            read_line("  Enter exact student name: ", name, sizeof(name));
            int rc = catalog_linear_search_name(cat, name, &idx, &comps);
            if (rc == SEARCH_OK) {
                AttendanceRecord r;
                catalog_get_record(cat, idx, &r);
                printf("Found at index %zu (comparisons=%llu):\n",
                       idx, (unsigned long long)comps);
                catalog_display_record(&r);
            } else {
                printf("Search result: %s (comparisons=%llu)\n",
                       search_error_string(rc), (unsigned long long)comps);
            }
        } else if (choice == 5) {
            CmpCtx ctx;
            catalog_sort(cat, SORT_QUICK, &ctx);
            printf("Sorted %zu records (comps=%llu, time=%.3f ms).\n",
                   catalog_get_count(cat), (unsigned long long)ctx.comparisons, ctx.elapsed_ms);
        }
    } while (choice != 6);
}

static void sort_menu(AttendanceCatalog *cat) {
    int choice;
    do {
        printf("\n=== SORT RECORDS ===\n");
        printf("1. Insertion Sort\n");
        printf("2. Merge Sort (Recursive)\n");
        printf("3. Merge Sort (Iterative)\n");
        printf("4. Heap Sort\n");
        printf("5. Quick Sort (Median-of-Three)\n");
        printf("6. Back to main menu\n");
        choice = read_choice("Select an option: ", 1, 6);

        if (choice >= 1 && choice <= 5) {
            SortAlgo algos[5] = {
                SORT_INSERTION, SORT_MERGE_RECURSIVE, SORT_MERGE_ITERATIVE,
                SORT_HEAP, SORT_QUICK
            };
            CmpCtx ctx;
            catalog_sort(cat, algos[choice - 1], &ctx);
            printf("%s completed: comps=%llu, moves=%llu, swaps=%llu, time=%.3f ms\n",
                   sort_algo_name(algos[choice - 1]),
                   (unsigned long long)ctx.comparisons,
                   (unsigned long long)ctx.moves,
                   (unsigned long long)ctx.swaps,
                   ctx.elapsed_ms);
        }
    } while (choice != 6);
}

static void hash_menu(const AttendanceCatalog *cat) {
    HashTable *ht = hash_create(128, true);
    if (!ht) {
        return;
    }
    catalog_populate_hash(cat, ht);

    int choice;
    do {
        printf("\n=== HASH TABLE DIRECTORY ===\n");
        hash_print_stats(ht);
        printf("1. Lookup student by ID\n");
        printf("2. Delete student by ID (tombstone test)\n");
        printf("3. Rebuild hash table from catalog\n");
        printf("4. Back to main menu\n");
        choice = read_choice("Select an option: ", 1, 4);

        if (choice == 1) {
            int sid = 0;
            AttendanceRecord out;
            uint64_t probes = 0;
            read_int("  Enter Student ID: ", &sid);
            if (hash_find(ht, sid, &out, &probes) == HASH_OK) {
                printf("Found in %llu probe(s):\n", (unsigned long long)probes);
                catalog_display_record(&out);
            } else {
                printf("Not found (%llu probes).\n", (unsigned long long)probes);
            }
        } else if (choice == 2) {
            int sid = 0;
            uint64_t probes = 0;
            read_int("  Enter Student ID to delete: ", &sid);
            int rc = hash_delete(ht, sid, &probes);
            printf(rc == HASH_OK ? "Deleted (%llu probes).\n" : "Not found (%llu probes).\n",
                   (unsigned long long)probes);
        } else if (choice == 3) {
            hash_destroy(ht);
            ht = hash_create(128, true);
            if (ht) {
                catalog_populate_hash(cat, ht);
                printf("Rebuilt hash table.\n");
            }
        }
    } while (choice != 4);

    hash_destroy(ht);
}

static void absence_menu(const AttendanceCatalog *cat) {
    int sid = 0;
    read_int("\nEnter Student ID to inspect consecutive absences: ", &sid);

    char seq[256];
    size_t len = 0;
    catalog_extract_student_statuses(cat, sid, seq, sizeof(seq), &len);
    if (len == 0) {
        printf("No attendance sessions found for student %d.\n", sid);
        return;
    }

    AbsenceRunResult dc = longest_absence_dc(seq, len);
    AbsenceRunResult gr = longest_absence_greedy(seq, len);
    printf("Student %d timeline (%zu sessions): \"%s\"\n", sid, len, seq);
    printf("  Divide & Conquer : max_len=%zu [%zu..%zu]\n", dc.max_len, dc.start_index, dc.end_index);
    printf("  Greedy           : max_len=%zu [%zu..%zu]\n", gr.max_len, gr.start_index, gr.end_index);
}

static void print_main_menu(void) {
    printf("\n==================================================\n");
    printf("               ATTENDANCE TRACKER\n");
    printf("     DATA STRUCTURES & ALGORITHMIC ANALYSIS\n");
    printf("==================================================\n");
    printf(" MAIN MENU\n");
    printf(" 01  Attendance Records    View, add, update, delete\n");
    printf(" 02  Search Records        Linear, Binary & strategy\n");
    printf(" 03  Sort Records          Five sorting algorithms\n");
    printf(" 04  Hash Directory        Insert, lookup, tombstone\n");
    printf(" 05  Absence Streaks       D&C vs. Greedy analysis\n");
    printf(" 06  Algorithm Benchmarks  Export results/*.csv\n");
    printf(" 07  Verification Suite    Run 26 automated tests\n");
    printf(" 08  Exit                  Close application\n");
    printf("--------------------------------------------------\n");
}

static int run_interactive_menu(void) {
    AttendanceCatalog *cat = catalog_create(64);
    if (!cat) {
        fprintf(stderr, "Failed to allocate catalog.\n");
        return 1;
    }

    int loaded = catalog_load_file(cat, ATTENDANCE_FILE);
    if (loaded > 0) {
        printf("Loaded %d attendance record(s) from %s\n", loaded, ATTENDANCE_FILE);
    } else {
        printf("Could not load %s. Generating 100 sample records.\n", ATTENDANCE_FILE);
        catalog_destroy(cat);
        cat = catalog_generate(100, DATA_ORDER_RANDOM, DEFAULT_RNG_SEED);
        if (!cat) {
            return 1;
        }
    }

    int choice;
    do {
        print_main_menu();
        choice = read_choice("Select an option: ", 1, 8);
        switch (choice) {
            case 1: attendance_menu(&cat); break;
            case 2: search_menu(cat);      break;
            case 3: sort_menu(cat);        break;
            case 4: hash_menu(cat);        break;
            case 5: absence_menu(cat);     break;
            case 6: bench_run_all("results"); break;
            case 7: run_tests();           break;
            default: break;
        }
    } while (choice != 8);

    char ans[16];
    if (read_line("Save attendance changes to file? (y/n): ", ans, sizeof(ans)) &&
        (ans[0] == 'y' || ans[0] == 'Y')) {
        printf(catalog_save_file(cat, ATTENDANCE_FILE) == 0
               ? "Saved to %s\n" : "Could not save to %s\n", ATTENDANCE_FILE);
    }

    catalog_destroy(cat);
    printf("Goodbye!\n");
    return 0;
}

static void print_usage(const char *prog) {
    printf("Usage: %s [--menu | --demo | --test | --bench | --bench-search | --all | --help]\n"
           "  (default with no flags runs --menu)\n", prog);
}

int main(int argc, char **argv) {
    int rc = 0;

    if (argc <= 1 || strcmp(argv[1], "--menu") == 0) {
        rc = run_interactive_menu();
    } else if (strcmp(argv[1], "--test") == 0) {
        rc = run_tests();
    } else if (strcmp(argv[1], "--demo") == 0) {
        rc = run_demo();
    } else if (strcmp(argv[1], "--bench") == 0) {
        rc = (bench_run_all("results") == 0) ? 0 : 1;
    } else if (strcmp(argv[1], "--bench-search") == 0) {
        rc = (bench_run_search_only("results/search_breakeven.csv") == 0) ? 0 : 1;
    } else if (strcmp(argv[1], "--all") == 0) {
        rc = run_tests();
        if (rc == 0) {
            rc = run_demo();
        }
        if (rc == 0) {
            rc = (bench_run_all("results") == 0) ? 0 : 1;
        }
    } else if (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0) {
        print_usage(argv[0]);
    } else {
        fprintf(stderr, "Unknown option: %s\n", argv[1]);
        print_usage(argv[0]);
        rc = 1;
    }

#ifdef USE_MEM_AUDIT
    if (mem_audit_report() != 0) {
        rc = 1;
    }
#endif
    return rc;
}
