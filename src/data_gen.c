#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "engine.h"

struct AttendanceCatalog {
    AttendanceRecord *records;
    size_t            count;
    size_t            capacity;
    bool              sorted_hint;
};

static uint64_t xorshift64star(uint64_t *state) {
    uint64_t x = (*state != 0ULL) ? *state : DEFAULT_RNG_SEED;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    *state = x;
    return x * 2685821657736338717ULL;
}

static size_t build_2026_weekdays(int *out_dates, size_t max_dates) {
    static const int mdays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int dow = 4; /* 2026-01-01 is Thursday */
    size_t n = 0;

    for (int m = 1; m <= 12 && n < max_dates; ++m) {
        for (int d = 1; d <= mdays[m - 1] && n < max_dates; ++d) {
            if (dow >= 1 && dow <= 5) {
                out_dates[n++] = 20260000 + m * 100 + d;
            }
            dow = (dow + 1) % 7;
        }
    }
    return n;
}

static const char *const FIRST_NAMES[32] = {
    "Aiden", "Bella", "Caleb", "Diana", "Ethan", "Fiona", "Gabriel", "Hannah",
    "Isaac", "Julia", "Kevin", "Layla", "Mason", "Nadia", "Owen", "Paige",
    "Quinn", "Rachel", "Samuel", "Tessa", "Uriel", "Valerie", "Wyatt", "Ximena",
    "Yusuf", "Zoe", "Adrian", "Bianca", "Carlos", "Daphne", "Elias", "Freya"
};

static const char *const LAST_NAMES[32] = {
    "Alvarez", "Bautista", "Castro", "Delgado", "Evangelista", "Fernandez",
    "Gonzales", "Hernandez", "Ignacio", "Jimenez", "Keller", "Lim",
    "Mendoza", "Navarro", "Ocampo", "Pascual", "Quintero", "Reyes",
    "Santos", "Torres", "Urbano", "Villanueva", "Wang", "Xavier",
    "Ybanez", "Zamora", "Aquino", "Borja", "Cruz", "Dizon", "Espinoza", "Flores"
};

static const char *const COURSE_CODES[6] = {
    "ITE14", "CS101", "CS201", "IT102", "MATH14", "DSA202"
};

AttendanceCatalog *catalog_create(size_t initial_capacity) {
    AttendanceCatalog *cat = (AttendanceCatalog *)malloc(sizeof(AttendanceCatalog));
    if (!cat) {
        return NULL;
    }
    size_t cap = (initial_capacity > 0) ? initial_capacity : 16;
    cat->records = (AttendanceRecord *)malloc(cap * sizeof(AttendanceRecord));
    if (!cat->records) {
        free(cat);
        return NULL;
    }
    cat->count = 0;
    cat->capacity = cap;
    cat->sorted_hint = true;
    return cat;
}

void catalog_destroy(AttendanceCatalog *cat) {
    if (!cat) {
        return;
    }
    free(cat->records);
    free(cat);
}

int catalog_add(AttendanceCatalog *cat, const AttendanceRecord *rec) {
    if (!cat || !rec) {
        return -1;
    }
    if (cat->count == cat->capacity) {
        size_t new_cap = (cat->capacity < 16) ? 16 : cat->capacity * 2;
        if (new_cap < cat->capacity) {
            return -1;
        }
        AttendanceRecord *grown = (AttendanceRecord *)realloc(
            cat->records, new_cap * sizeof(AttendanceRecord));
        if (!grown) {
            return -1;
        }
        cat->records = grown;
        cat->capacity = new_cap;
    }
    cat->records[cat->count++] = *rec;
    cat->sorted_hint = false;
    return 0;
}

int catalog_update(AttendanceCatalog *cat, int student_id, int date_yyyymmdd,
                   const AttendanceRecord *new_data) {
    if (!cat || !new_data) {
        return -1;
    }
    for (size_t i = 0; i < cat->count; ++i) {
        if (cat->records[i].student_id == student_id &&
            cat->records[i].date_yyyymmdd == date_yyyymmdd) {
            cat->records[i] = *new_data;
            cat->sorted_hint = false;
            return 0;
        }
    }
    return -1;
}

int catalog_delete(AttendanceCatalog *cat, int student_id, int date_yyyymmdd) {
    if (!cat) {
        return -1;
    }
    for (size_t i = 0; i < cat->count; ++i) {
        if (cat->records[i].student_id == student_id &&
            cat->records[i].date_yyyymmdd == date_yyyymmdd) {
            for (size_t j = i; j + 1 < cat->count; ++j) {
                cat->records[j] = cat->records[j + 1];
            }
            cat->count--;
            return 0;
        }
    }
    return -1;
}

size_t catalog_get_count(const AttendanceCatalog *cat) {
    return cat ? cat->count : 0;
}

int catalog_get_record(const AttendanceCatalog *cat, size_t index, AttendanceRecord *out) {
    if (!cat || !out || index >= cat->count) {
        return -1;
    }
    *out = cat->records[index];
    return 0;
}

int catalog_get_student_id(const AttendanceCatalog *cat, size_t index) {
    return (cat && index < cat->count) ? cat->records[index].student_id : -1;
}

int catalog_get_date(const AttendanceCatalog *cat, size_t index) {
    return (cat && index < cat->count) ? cat->records[index].date_yyyymmdd : -1;
}

char catalog_get_status(const AttendanceCatalog *cat, size_t index) {
    return (cat && index < cat->count) ? cat->records[index].status : '\0';
}

const char *catalog_get_name(const AttendanceCatalog *cat, size_t index) {
    return (cat && index < cat->count) ? cat->records[index].name : NULL;
}

const char *catalog_get_course(const AttendanceCatalog *cat, size_t index) {
    return (cat && index < cat->count) ? cat->records[index].course_code : NULL;
}

bool catalog_get_sorted_hint(const AttendanceCatalog *cat) {
    return cat ? cat->sorted_hint : false;
}

void catalog_display_record(const AttendanceRecord *rec) {
    if (!rec) {
        return;
    }
    printf("%-10d %-24s %-10s %-10d %c\n",
           rec->student_id, rec->name, rec->course_code,
           rec->date_yyyymmdd, rec->status);
}

void catalog_display_all(const AttendanceCatalog *cat, size_t max_rows) {
    if (!cat || cat->count == 0) {
        printf("Catalog is empty.\n");
        return;
    }
    size_t limit = (max_rows == 0 || max_rows > cat->count) ? cat->count : max_rows;
    printf("%-10s %-24s %-10s %-10s %s\n",
           "StudentID", "Name", "Course", "Date", "Status");
    printf("------------------------------------------------------------------\n");
    for (size_t i = 0; i < limit; ++i) {
        catalog_display_record(&cat->records[i]);
    }
    if (limit < cat->count) {
        printf("... (%zu more record(s) not shown; total %zu)\n",
               cat->count - limit, cat->count);
    }
}

int catalog_load_file(AttendanceCatalog *cat, const char *path) {
    if (!cat || !path) {
        return -1;
    }
    FILE *fp = fopen(path, "r");
    if (!fp) {
        return -1;
    }

    char line[256];
    int loaded = 0;
    while (fgets(line, (int)sizeof(line), fp) != NULL) {
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] == '\0' || line[0] == '#') {
            continue;
        }
        AttendanceRecord rec;
        memset(&rec, 0, sizeof(rec));
        char status = '\0';
        if (sscanf(line, "%d|%63[^|]|%11[^|]|%d|%c",
                   &rec.student_id, rec.name, rec.course_code,
                   &rec.date_yyyymmdd, &status) == 5) {
            rec.status = status;
            if (catalog_add(cat, &rec) == 0) {
                loaded++;
            }
        }
    }
    fclose(fp);
    cat->sorted_hint = is_sorted_by_id(cat->records, cat->count);
    return loaded;
}

int catalog_save_file(const AttendanceCatalog *cat, const char *path) {
    if (!cat || !path) {
        return -1;
    }
    FILE *fp = fopen(path, "w");
    if (!fp) {
        return -1;
    }
    fprintf(fp, "# student_id|name|course_code|date_yyyymmdd|status\n");
    for (size_t i = 0; i < cat->count; ++i) {
        const AttendanceRecord *r = &cat->records[i];
        fprintf(fp, "%d|%s|%s|%d|%c\n",
                r->student_id, r->name, r->course_code, r->date_yyyymmdd, r->status);
    }
    fclose(fp);
    return 0;
}

const char *data_order_name(DataOrder order) {
    switch (order) {
        case DATA_ORDER_RANDOM:  return "random";
        case DATA_ORDER_SORTED:  return "sorted";
        case DATA_ORDER_REVERSE: return "reverse";
        default:                 return "unknown";
    }
}

AttendanceCatalog *catalog_generate(size_t n, DataOrder order, uint64_t seed) {
    int weekdays[270];
    size_t num_weekdays = build_2026_weekdays(weekdays, sizeof(weekdays) / sizeof(weekdays[0]));

    AttendanceCatalog *cat = catalog_create(n > 0 ? n : 16);
    if (!cat) {
        return NULL;
    }
    if (n == 0) {
        cat->sorted_hint = true;
        return cat;
    }

    uint64_t rng = (seed != 0ULL) ? seed : DEFAULT_RNG_SEED;
    size_t num_students = (n >= 100) ? (n / 10) : ((n >= 2) ? (n / 2) : n);
    if (num_students == 0) {
        num_students = 1;
    }

    size_t idx = 0;
    for (size_t s = 0; s < num_students && idx < n; ++s) {
        size_t rem_records = n - idx;
        size_t rem_students = num_students - s;
        size_t sessions = rem_records / rem_students + (rem_records % rem_students != 0);
        if (sessions > num_weekdays) {
            sessions = num_weekdays;
        }

        uint64_t r1 = xorshift64star(&rng);
        uint64_t r2 = xorshift64star(&rng);
        const char *fn = FIRST_NAMES[(size_t)(r1 & 31ULL)];
        const char *ln = LAST_NAMES[(size_t)(r2 & 31ULL)];
        const char *course = COURSE_CODES[(size_t)((r1 >> 8) % 6ULL)];
        size_t max_start = (num_weekdays > sessions) ? (num_weekdays - sessions) : 0;
        size_t start_day = (max_start > 0) ? (size_t)((r2 >> 8) % (uint64_t)(max_start + 1)) : 0;

        for (size_t k = 0; k < sessions && idx < n; ++k) {
            AttendanceRecord rec;
            memset(&rec, 0, sizeof(rec));
            rec.student_id = 20260001 + (int)s;
            snprintf(rec.name, sizeof(rec.name), "%s %s #%04zu", fn, ln, s);
            snprintf(rec.course_code, sizeof(rec.course_code), "%s", course);
            rec.date_yyyymmdd = weekdays[start_day + k];

            uint64_t sr = xorshift64star(&rng) % 100ULL;
            rec.status = (sr < 75ULL) ? 'P' : ((sr < 90ULL) ? 'A' : 'L');
            cat->records[idx++] = rec;
        }
    }
    cat->count = idx;

    if (order == DATA_ORDER_SORTED) {
        cat->sorted_hint = true;
    } else if (order == DATA_ORDER_REVERSE) {
        for (size_t i = 0; i < cat->count / 2; ++i) {
            AttendanceRecord tmp = cat->records[i];
            cat->records[i] = cat->records[cat->count - 1 - i];
            cat->records[cat->count - 1 - i] = tmp;
        }
        cat->sorted_hint = false;
    } else {
        for (size_t i = cat->count - 1; i > 0; --i) {
            size_t j = (size_t)(xorshift64star(&rng) % (uint64_t)(i + 1));
            AttendanceRecord tmp = cat->records[i];
            cat->records[i] = cat->records[j];
            cat->records[j] = tmp;
        }
        cat->sorted_hint = false;
    }
    return cat;
}

typedef struct DateStatusPair {
    int  date;
    char status;
} DateStatusPair;

int catalog_extract_student_statuses(const AttendanceCatalog *cat,
                                     int student_id,
                                     char *out_buf,
                                     size_t max_len,
                                     size_t *out_len) {
    if (!cat || !out_buf || max_len == 0) {
        return -1;
    }
    size_t cap = 16;
    size_t n = 0;
    DateStatusPair *pairs = (DateStatusPair *)malloc(cap * sizeof(DateStatusPair));
    if (!pairs) {
        return -1;
    }

    for (size_t i = 0; i < cat->count; ++i) {
        if (cat->records[i].student_id == student_id) {
            if (n == cap) {
                cap *= 2;
                DateStatusPair *grown = (DateStatusPair *)realloc(
                    pairs, cap * sizeof(DateStatusPair));
                if (!grown) {
                    free(pairs);
                    return -1;
                }
                pairs = grown;
            }
            pairs[n].date = cat->records[i].date_yyyymmdd;
            pairs[n].status = cat->records[i].status;
            n++;
        }
    }

    for (size_t i = 1; i < n; ++i) {
        DateStatusPair key = pairs[i];
        size_t j = i;
        while (j > 0 && pairs[j - 1].date > key.date) {
            pairs[j] = pairs[j - 1];
            j--;
        }
        pairs[j] = key;
    }

    size_t copy_n = (n < max_len - 1) ? n : (max_len - 1);
    for (size_t i = 0; i < copy_n; ++i) {
        out_buf[i] = pairs[i].status;
    }
    out_buf[copy_n] = '\0';
    if (out_len) {
        *out_len = copy_n;
    }
    free(pairs);
    return 0;
}

int catalog_linear_search_id(const AttendanceCatalog *cat, int student_id,
                             size_t *out_index, uint64_t *out_comparisons) {
    if (!cat) {
        return SEARCH_ERR_INVALID;
    }
    return linear_search_id(cat->records, cat->count, student_id, out_index, out_comparisons);
}

int catalog_linear_search_name(const AttendanceCatalog *cat, const char *name,
                               size_t *out_index, uint64_t *out_comparisons) {
    if (!cat) {
        return SEARCH_ERR_INVALID;
    }
    return linear_search_name(cat->records, cat->count, name, out_index, out_comparisons);
}

int catalog_binary_search_id(const AttendanceCatalog *cat, int student_id,
                             size_t *out_index, uint64_t *out_comparisons) {
    if (!cat) {
        return SEARCH_ERR_INVALID;
    }
    if (cat->sorted_hint) {
        return binary_search_id_presorted(cat->records, cat->count, student_id,
                                          out_index, out_comparisons);
    }
    return binary_search_id(cat->records, cat->count, student_id,
                            out_index, out_comparisons);
}

int catalog_binary_search_id_recursive(const AttendanceCatalog *cat, int student_id,
                                       size_t *out_index, uint64_t *out_comparisons) {
    if (!cat) {
        return SEARCH_ERR_INVALID;
    }
    if (cat->sorted_hint) {
        return binary_search_id_recursive_presorted(cat->records, cat->count, student_id,
                                                    out_index, out_comparisons);
    }
    return binary_search_id_recursive(cat->records, cat->count, student_id,
                                      out_index, out_comparisons);
}

int catalog_find_all_by_id(const AttendanceCatalog *cat, int student_id,
                           size_t *out_first, size_t *out_count, uint64_t *out_comparisons) {
    if (!cat) {
        return SEARCH_ERR_INVALID;
    }
    return binary_search_id_range(cat->records, cat->count, student_id,
                                  out_first, out_count, out_comparisons);
}

int catalog_sort(AttendanceCatalog *cat, SortAlgo algo, CmpCtx *ctx) {
    if (!cat) {
        return -1;
    }
    int rc = -1;
    switch (algo) {
        case SORT_INSERTION:       rc = insertion_sort(cat->records, cat->count, ctx); break;
        case SORT_MERGE_RECURSIVE: rc = merge_sort_recursive(cat->records, cat->count, ctx); break;
        case SORT_MERGE_ITERATIVE: rc = merge_sort_iterative(cat->records, cat->count, ctx); break;
        case SORT_HEAP:            rc = heap_sort(cat->records, cat->count, ctx); break;
        case SORT_QUICK:           rc = quick_sort(cat->records, cat->count, ctx); break;
        default:                   return -1;
    }
    if (rc == 0) {
        cat->sorted_hint = true;
    }
    return rc;
}

int catalog_populate_hash(const AttendanceCatalog *cat, HashTable *ht) {
    if (!cat || !ht) {
        return HASH_ERR_INVALID;
    }
    for (size_t i = 0; i < cat->count; ++i) {
        int rc = hash_insert(ht, &cat->records[i], NULL);
        if (rc != HASH_OK) {
            return rc;
        }
    }
    return HASH_OK;
}
