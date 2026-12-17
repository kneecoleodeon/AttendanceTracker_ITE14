#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "engine.h"

static volatile uint64_t g_bench_sink = 0;

typedef int (*SearchFn)(const AttendanceRecord *, size_t, int, size_t *, uint64_t *);

static uint64_t next_u64(uint64_t *rng) {
    uint64_t x = *rng;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    *rng = x;
    return x * 2685821657736338717ULL;
}

static double approx_log2(double x) {
    double lg = 0.0;
    while (x >= 2.0) {
        x *= 0.5;
        lg += 1.0;
    }
    return lg + (x - 1.0);
}

static clock_t min_bench_ticks(double ms) {
    clock_t t = (clock_t)((ms / 1000.0) * (double)CLOCKS_PER_SEC);
    return (t > 0) ? t : 1;
}

static AttendanceRecord *extract_records(const AttendanceCatalog *cat, size_t *out_n) {
    size_t n = catalog_get_count(cat);
    *out_n = n;
    if (n == 0) {
        return NULL;
    }
    AttendanceRecord *arr = (AttendanceRecord *)malloc(n * sizeof(AttendanceRecord));
    if (!arr) {
        return NULL;
    }
    for (size_t i = 0; i < n; ++i) {
        catalog_get_record(cat, i, &arr[i]);
    }
    return arr;
}

static int run_sort_dispatch(SortAlgo algo, AttendanceRecord *arr, size_t n, CmpCtx *ctx) {
    switch (algo) {
        case SORT_INSERTION:       return insertion_sort(arr, n, ctx);
        case SORT_MERGE_RECURSIVE: return merge_sort_recursive(arr, n, ctx);
        case SORT_MERGE_ITERATIVE: return merge_sort_iterative(arr, n, ctx);
        case SORT_HEAP:            return heap_sort(arr, n, ctx);
        case SORT_QUICK:           return quick_sort(arr, n, ctx);
        default:                   return -1;
    }
}

static double time_sort_us(SortAlgo algo, const AttendanceRecord *base, size_t n,
                           size_t batch, double min_ms, size_t *out_runs) {
    AttendanceRecord *bufs = (AttendanceRecord *)malloc(batch * n * sizeof(AttendanceRecord));
    if (!bufs) {
        *out_runs = 0;
        return 0.0;
    }

    clock_t target_ticks = min_bench_ticks(min_ms);
    clock_t total_ticks = 0;
    size_t total_runs = 0;
    CmpCtx tmp;

    while (total_ticks < target_ticks) {
        for (size_t b = 0; b < batch; ++b) {
            memcpy(bufs + b * n, base, n * sizeof(AttendanceRecord));
        }
        clock_t t0 = clock();
        for (size_t b = 0; b < batch; ++b) {
            run_sort_dispatch(algo, bufs + b * n, n, &tmp);
            g_bench_sink ^= (uint64_t)bufs[b * n].student_id;
        }
        total_ticks += clock() - t0;
        total_runs += batch;
        if (total_runs >= 100000 || (n >= 100000 && algo == SORT_INSERTION && total_ticks > 0)) {
            break;
        }
    }

    free(bufs);
    *out_runs = total_runs;
    return (1000000.0 * (double)total_ticks / (double)CLOCKS_PER_SEC) / (double)total_runs;
}

static double time_search_us(SearchFn fn, const AttendanceRecord *arr, size_t n,
                             const int *targets, size_t q_count, clock_t min_ticks) {
    clock_t t0 = clock();
    size_t rounds = 0;
    while ((clock() - t0) < min_ticks) {
        for (size_t q = 0; q < q_count; ++q) {
            size_t idx = 0;
            fn(arr, n, targets[q], &idx, NULL);
            g_bench_sink += idx;
        }
        rounds++;
        if (rounds >= 50000) {
            break;
        }
    }
    clock_t t1 = clock();
    return (1000000.0 * (double)(t1 - t0) / (double)CLOCKS_PER_SEC)
           / ((double)rounds * (double)q_count);
}

static int bench_sort_metrics(const char *csv_path) {
    FILE *fp = fopen(csv_path, "w");
    if (!fp) {
        return -1;
    }
    fprintf(fp, "algorithm,order,n,elapsed_ms,comparisons,moves,swaps,verified_sorted,runs_averaged\n");

    const size_t sizes[3] = {1000, 10000, 100000};
    const DataOrder orders[3] = {DATA_ORDER_RANDOM, DATA_ORDER_SORTED, DATA_ORDER_REVERSE};
    const SortAlgo algos[5] = {
        SORT_INSERTION, SORT_MERGE_RECURSIVE, SORT_MERGE_ITERATIVE, SORT_HEAP, SORT_QUICK
    };

    for (size_t si = 0; si < 3; ++si) {
        size_t n = sizes[si];
        for (size_t oi = 0; oi < 3; ++oi) {
            DataOrder ord = orders[oi];
            AttendanceCatalog *cat = catalog_generate(n, ord, DEFAULT_RNG_SEED);
            size_t cnt = 0;
            AttendanceRecord *base = extract_records(cat, &cnt);
            catalog_destroy(cat);
            AttendanceRecord *work = (AttendanceRecord *)malloc(n * sizeof(AttendanceRecord));
            if (!base || !work) {
                free(base);
                free(work);
                fclose(fp);
                return -1;
            }

            for (size_t ai = 0; ai < 5; ++ai) {
                SortAlgo algo = algos[ai];
                memcpy(work, base, n * sizeof(AttendanceRecord));
                CmpCtx ctx;
                run_sort_dispatch(algo, work, n, &ctx);
                int ok = is_sorted_by_id_date(work, n) ? 1 : 0;

                size_t batch = 4;
                if (n <= 1000) {
                    batch = 64;
                } else if (n <= 10000) {
                    batch = (algo == SORT_INSERTION && ord != DATA_ORDER_SORTED) ? 2 : 16;
                } else if (algo == SORT_INSERTION && ord != DATA_ORDER_SORTED) {
                    batch = 1;
                }

                size_t runs = 0;
                double ms = time_sort_us(algo, base, n, batch, 120.0, &runs) / 1000.0;

                fprintf(fp, "%s,%s,%zu,%.6f,%llu,%llu,%llu,%d,%zu\n",
                        sort_algo_name(algo), data_order_name(ord), n, ms,
                        (unsigned long long)ctx.comparisons,
                        (unsigned long long)ctx.moves,
                        (unsigned long long)ctx.swaps, ok, runs);
                printf("  [sort] %-20s %-7s n=%-6zu %9.4f ms (comps=%llu, ok=%d, runs=%zu)\n",
                       sort_algo_name(algo), data_order_name(ord), n, ms,
                       (unsigned long long)ctx.comparisons, ok, runs);
                fflush(stdout);
            }
            free(work);
            free(base);
        }
    }

    fclose(fp);
    return 0;
}

typedef struct SearchRow {
    size_t n;
    double linear_us;
    double binary_iter_us;
    double binary_rec_us;
    double sort_us;
    size_t breakeven_q;
    double linear_avg_comps;
    double binary_avg_comps;
} SearchRow;

static int bench_search_breakeven(const char *csv_path) {
    static const size_t sizes[10] = {16, 32, 64, 128, 500, 1000, 5000, 10000, 50000, 100000};
    enum { Q_SET = 1024 };
    SearchRow rows[10];
    int targets[Q_SET];
    clock_t min_ticks = min_bench_ticks(120.0);

    for (size_t si = 0; si < 10; ++si) {
        size_t n = sizes[si];
        AttendanceCatalog *cat_s = catalog_generate(n, DATA_ORDER_SORTED, DEFAULT_RNG_SEED);
        AttendanceCatalog *cat_r = catalog_generate(n, DATA_ORDER_RANDOM, DEFAULT_RNG_SEED);
        size_t n_s = 0, n_r = 0;
        AttendanceRecord *arr_s = extract_records(cat_s, &n_s);
        AttendanceRecord *arr_r = extract_records(cat_r, &n_r);
        catalog_destroy(cat_s);
        catalog_destroy(cat_r);
        if (!arr_s || !arr_r) {
            free(arr_s);
            free(arr_r);
            return -1;
        }

        uint64_t rng = DEFAULT_RNG_SEED + (uint64_t)n;
        for (size_t q = 0; q < Q_SET; ++q) {
            targets[q] = arr_s[(size_t)(next_u64(&rng) % (uint64_t)n)].student_id;
        }

        uint64_t lin_comps_sum = 0;
        uint64_t bin_comps_sum = 0;
        for (size_t q = 0; q < Q_SET; ++q) {
            size_t idx = 0;
            uint64_t c = 0;
            linear_search_id(arr_s, n, targets[q], &idx, &c);
            lin_comps_sum += c;
            binary_search_id_presorted(arr_s, n, targets[q], &idx, &c);
            bin_comps_sum += c;
        }

        double lin_us = time_search_us(linear_search_id, arr_s, n, targets, Q_SET, min_ticks);
        double bin_iter_us = time_search_us(binary_search_id_presorted, arr_s, n, targets, Q_SET, min_ticks);
        double bin_rec_us = time_search_us(binary_search_id_recursive_presorted, arr_s, n, targets, Q_SET, min_ticks);

        size_t sort_batch = (n <= 128) ? 256 : ((n <= 1000) ? 64 : ((n <= 10000) ? 16 : 4));
        size_t sort_runs = 0;
        double sort_us = time_sort_us(SORT_QUICK, arr_r, n, sort_batch, 120.0, &sort_runs);

        size_t q_star = 0;
        if (lin_us > bin_iter_us) {
            double raw_q = sort_us / (lin_us - bin_iter_us);
            q_star = (size_t)raw_q;
            if ((double)q_star < raw_q) {
                q_star++;
            }
            if (q_star == 0) {
                q_star = 1;
            }
        }

        rows[si].n = n;
        rows[si].linear_us = lin_us;
        rows[si].binary_iter_us = bin_iter_us;
        rows[si].binary_rec_us = bin_rec_us;
        rows[si].sort_us = sort_us;
        rows[si].breakeven_q = q_star;
        rows[si].linear_avg_comps = (double)lin_comps_sum / (double)Q_SET;
        rows[si].binary_avg_comps = (double)bin_comps_sum / (double)Q_SET;

        free(arr_s);
        free(arr_r);
    }

    SearchCalibration cal;
    memset(&cal, 0, sizeof(cal));
    double sum_lin_slope = 0.0;
    for (size_t i = 7; i < 10; ++i) {
        sum_lin_slope += rows[i].linear_us / (0.5 * (double)rows[i].n);
    }
    cal.linear_us_per_elem = sum_lin_slope / 3.0;
    cal.linear_overhead_us = rows[0].linear_us;

    double sum_bin_step = 0.0;
    for (size_t i = 5; i < 10; ++i) {
        sum_bin_step += rows[i].binary_iter_us / approx_log2((double)rows[i].n);
    }
    cal.binary_us_per_step = sum_bin_step / 5.0;
    cal.binary_overhead_us = rows[0].binary_iter_us * 0.5;

    double sum_sort_k = 0.0;
    for (size_t i = 6; i < 10; ++i) {
        sum_sort_k += rows[i].sort_us / ((double)rows[i].n * approx_log2((double)rows[i].n));
    }
    cal.sort_us_per_nlogn = sum_sort_k / 4.0;

    cal.sorted_min_n = 32;
    for (size_t i = 0; i < 10; ++i) {
        if (rows[i].binary_iter_us < rows[i].linear_us) {
            cal.sorted_min_n = rows[i].n;
            break;
        }
    }
    cal.n_points = 10;
    for (size_t i = 0; i < 10; ++i) {
        cal.pt_n[i] = rows[i].n;
        cal.pt_lin_us[i] = rows[i].linear_us;
        cal.pt_bin_us[i] = rows[i].binary_iter_us;
        cal.pt_sort_us[i] = rows[i].sort_us;
    }
    cal.is_calibrated = 1;
    search_set_calibration(&cal);

    FILE *fp = fopen(csv_path, "w");
    if (!fp) {
        return -1;
    }
    fprintf(fp, "n,linear_us,binary_iter_us,binary_rec_us,sort_us,breakeven_q,"
                "linear_avg_comps,binary_avg_comps,strategy_q1,strategy_q_half,strategy_q_double\n");

    for (size_t i = 0; i < 10; ++i) {
        size_t qh = (rows[i].breakeven_q > 1) ? (rows[i].breakeven_q / 2) : 1;
        size_t qd = (rows[i].breakeven_q > 0) ? (rows[i].breakeven_q * 2) : 1;
        SearchStrategy s1 = decide_search_strategy(rows[i].n, 0, 1, rows[i].sort_us);
        SearchStrategy sh = decide_search_strategy(rows[i].n, 0, qh, rows[i].sort_us);
        SearchStrategy sd = decide_search_strategy(rows[i].n, 0, qd, rows[i].sort_us);

        fprintf(fp, "%zu,%.6f,%.6f,%.6f,%.3f,%zu,%.2f,%.2f,%s,%s,%s\n",
                rows[i].n, rows[i].linear_us, rows[i].binary_iter_us,
                rows[i].binary_rec_us, rows[i].sort_us, rows[i].breakeven_q,
                rows[i].linear_avg_comps, rows[i].binary_avg_comps,
                search_strategy_name(s1), search_strategy_name(sh), search_strategy_name(sd));
        printf("  [search] n=%-6zu lin=%8.4f us  bin_i=%7.4f us  bin_r=%7.4f us  sort=%9.2f us  q*=%zu\n",
               rows[i].n, rows[i].linear_us, rows[i].binary_iter_us,
               rows[i].binary_rec_us, rows[i].sort_us, rows[i].breakeven_q);
    }

    fclose(fp);
    return 0;
}

static double measure_hash_queries(const HashTable *ht, int base_id, size_t count,
                                   clock_t min_ticks, double *out_avg_probes, uint64_t *out_max_probes) {
    uint64_t sum = 0;
    uint64_t max_p = 0;
    for (size_t i = 0; i < count; ++i) {
        uint64_t p = 0;
        AttendanceRecord out;
        hash_find(ht, base_id + (int)i, &out, &p);
        sum += p;
        if (p > max_p) {
            max_p = p;
        }
    }
    *out_avg_probes = (double)sum / (double)count;
    *out_max_probes = max_p;

    clock_t t0 = clock();
    size_t rounds = 0;
    while ((clock() - t0) < min_ticks) {
        for (size_t i = 0; i < count; ++i) {
            AttendanceRecord out;
            int rc = hash_find(ht, base_id + (int)i, &out, NULL);
            g_bench_sink += (uint64_t)(rc == HASH_OK ? out.student_id : 1);
        }
        rounds++;
        if (rounds >= 50000) {
            break;
        }
    }
    clock_t t1 = clock();
    return (1000000.0 * (double)(t1 - t0) / (double)CLOCKS_PER_SEC)
           / ((double)rounds * (double)count);
}

static int bench_hash_load(const char *csv_path) {
    FILE *fp = fopen(csv_path, "w");
    if (!fp) {
        return -1;
    }
    fprintf(fp, "capacity,inserted,load_factor,avg_probes_hit,max_probes_hit,theo_probes_hit,"
                "avg_probes_miss,max_probes_miss,theo_probes_miss,hit_time_us,miss_time_us\n");

    const size_t capacity = 16381;
    const double alphas[4] = {0.25, 0.50, 0.75, 0.90};
    clock_t min_ticks = min_bench_ticks(120.0);

    for (size_t ai = 0; ai < 4; ++ai) {
        size_t n_ins = (size_t)(alphas[ai] * (double)capacity + 0.5);
        HashTable *ht = hash_create(capacity, false);
        if (!ht) {
            fclose(fp);
            return -1;
        }

        for (size_t i = 0; i < n_ins; ++i) {
            AttendanceRecord r;
            memset(&r, 0, sizeof(r));
            r.student_id = 20260001 + (int)i;
            snprintf(r.name, sizeof(r.name), "Student_%zu", i);
            snprintf(r.course_code, sizeof(r.course_code), "ITE14");
            r.date_yyyymmdd = 20260105;
            r.status = 'P';
            if (hash_insert(ht, &r, NULL) != HASH_OK) {
                hash_destroy(ht);
                fclose(fp);
                return -1;
            }
        }

        double avg_hit = 0.0, avg_miss = 0.0;
        uint64_t max_hit = 0, max_miss = 0;
        double hit_us = measure_hash_queries(ht, 20260001, n_ins, min_ticks, &avg_hit, &max_hit);
        double miss_us = measure_hash_queries(ht, 50000001, 10000, min_ticks, &avg_miss, &max_miss);

        double a = hash_get_load_factor(ht);
        double theo_hit = 0.5 * (1.0 + 1.0 / (1.0 - a));
        double theo_miss = 0.5 * (1.0 + 1.0 / ((1.0 - a) * (1.0 - a)));

        fprintf(fp, "%zu,%zu,%.4f,%.4f,%llu,%.4f,%.4f,%llu,%.4f,%.6f,%.6f\n",
                capacity, n_ins, a, avg_hit, (unsigned long long)max_hit, theo_hit,
                avg_miss, (unsigned long long)max_miss, theo_miss, hit_us, miss_us);
        printf("  [hash] alpha=%.2f hit_probes=%.3f (theo=%.3f, max=%llu)  miss_probes=%.3f (theo=%.3f, max=%llu)\n",
               a, avg_hit, theo_hit, (unsigned long long)max_hit,
               avg_miss, theo_miss, (unsigned long long)max_miss);

        hash_destroy(ht);
    }

    fclose(fp);
    return 0;
}

typedef AbsenceRunResult (*AbsenceFn)(const char *, size_t);

static double time_absence_us(AbsenceFn fn, const char *seq, size_t n,
                              clock_t min_ticks, size_t *out_runs) {
    clock_t t0 = clock();
    size_t runs = 0;
    while ((clock() - t0) < min_ticks) {
        AbsenceRunResult res = fn(seq, n);
        g_bench_sink += res.max_len + res.start_index;
        runs++;
        if (runs >= 500000) {
            break;
        }
    }
    clock_t t1 = clock();
    *out_runs = runs;
    return (1000000.0 * (double)(t1 - t0) / (double)CLOCKS_PER_SEC) / (double)runs;
}

static int bench_dc_vs_greedy(const char *csv_path) {
    FILE *fp = fopen(csv_path, "w");
    if (!fp) {
        return -1;
    }
    fprintf(fp, "pattern,n,dc_max_len,greedy_max_len,match,dc_time_us,greedy_time_us,speedup_greedy_vs_dc,runs_averaged\n");

    const size_t sizes[5] = {1000, 10000, 50000, 100000, 500000};
    const char *patterns[2] = {"realistic_20pct_A", "all_absent_100pct_A"};
    clock_t min_ticks = min_bench_ticks(120.0);

    for (size_t pi = 0; pi < 2; ++pi) {
        for (size_t si = 0; si < 5; ++si) {
            size_t n = sizes[si];
            char *seq = (char *)malloc(n + 1);
            if (!seq) {
                fclose(fp);
                return -1;
            }
            if (pi == 1) {
                memset(seq, 'A', n);
            } else {
                uint64_t rng = DEFAULT_RNG_SEED + (uint64_t)n;
                for (size_t i = 0; i < n; ++i) {
                    uint64_t r = next_u64(&rng) % 100ULL;
                    seq[i] = (r < 20ULL) ? 'A' : (r < 85ULL ? 'P' : 'L');
                }
            }
            seq[n] = '\0';

            AbsenceRunResult r_dc = longest_absence_dc(seq, n);
            AbsenceRunResult r_gr = longest_absence_greedy(seq, n);
            int match = (r_dc.max_len == r_gr.max_len &&
                         r_dc.start_index == r_gr.start_index &&
                         r_dc.end_index == r_gr.end_index) ? 1 : 0;

            size_t runs_dc = 0, runs_gr = 0;
            double dc_us = time_absence_us(longest_absence_dc, seq, n, min_ticks, &runs_dc);
            double gr_us = time_absence_us(longest_absence_greedy, seq, n, min_ticks, &runs_gr);
            double speedup = (gr_us > 0.0) ? (dc_us / gr_us) : 0.0;
            size_t min_runs = (runs_dc < runs_gr) ? runs_dc : runs_gr;

            fprintf(fp, "%s,%zu,%zu,%zu,%d,%.4f,%.4f,%.3f,%zu\n",
                    patterns[pi], n, r_dc.max_len, r_gr.max_len, match,
                    dc_us, gr_us, speedup, min_runs);
            printf("  [dc_greedy] %-19s n=%-6zu len=%-6zu match=%d dc=%.3f us greedy=%.3f us (%.2fx)\n",
                   patterns[pi], n, r_dc.max_len, match, dc_us, gr_us, speedup);

            free(seq);
        }
    }

    fclose(fp);
    return 0;
}

int bench_run_all(const char *results_dir) {
    const char *dir = (results_dir && results_dir[0] != '\0') ? results_dir : "results";
    char path[512];

    printf("=== Running Full Benchmark Suite (output -> %s/) ===\n", dir);

    printf("\n[1/4] Sorting benchmarks (results/sort_metrics.csv)...\n");
    snprintf(path, sizeof(path), "%s/sort_metrics.csv", dir);
    if (bench_sort_metrics(path) != 0) {
        return -1;
    }

    printf("\n[2/4] Search break-even & calibration benchmarks (results/search_breakeven.csv)...\n");
    snprintf(path, sizeof(path), "%s/search_breakeven.csv", dir);
    if (bench_search_breakeven(path) != 0) {
        return -1;
    }

    printf("\n[3/4] Hash load-factor benchmarks (results/hash_load.csv)...\n");
    snprintf(path, sizeof(path), "%s/hash_load.csv", dir);
    if (bench_hash_load(path) != 0) {
        return -1;
    }

    printf("\n[4/4] D&C vs. Greedy absence-run benchmarks (results/dc_vs_greedy.csv)...\n");
    snprintf(path, sizeof(path), "%s/dc_vs_greedy.csv", dir);
    if (bench_dc_vs_greedy(path) != 0) {
        return -1;
    }

    printf("\n=== Benchmarks complete ===\n");
    return 0;
}

int bench_run_search_only(const char *csv_path) {
    const char *path = (csv_path && csv_path[0] != '\0')
        ? csv_path : "results/search_breakeven.csv";
    printf("=== Running Search Break-Even & Calibration Benchmark (%s) ===\n", path);
    return bench_search_breakeven(path);
}
