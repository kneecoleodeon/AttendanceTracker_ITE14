#ifndef RECORD_H
#define RECORD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct AttendanceRecord {
    int  student_id;
    char name[64];
    char course_code[12];
    int  date_yyyymmdd;
    char status;            /* 'P' present, 'A' absent, 'L' late */
} AttendanceRecord;

typedef struct AttendanceCatalog AttendanceCatalog;

typedef enum DataOrder {
    DATA_ORDER_RANDOM  = 0,
    DATA_ORDER_SORTED  = 1,
    DATA_ORDER_REVERSE = 2
} DataOrder;

#define DEFAULT_RNG_SEED 20260414ULL

AttendanceCatalog *catalog_create(size_t initial_capacity);
void               catalog_destroy(AttendanceCatalog *cat);
int                catalog_add(AttendanceCatalog *cat, const AttendanceRecord *rec);
int                catalog_update(AttendanceCatalog *cat, int student_id, int date_yyyymmdd, const AttendanceRecord *new_data);
int                catalog_delete(AttendanceCatalog *cat, int student_id, int date_yyyymmdd);
size_t             catalog_get_count(const AttendanceCatalog *cat);

int                catalog_get_record(const AttendanceCatalog *cat, size_t index, AttendanceRecord *out);
int                catalog_get_student_id(const AttendanceCatalog *cat, size_t index);
int                catalog_get_date(const AttendanceCatalog *cat, size_t index);
char               catalog_get_status(const AttendanceCatalog *cat, size_t index);
const char        *catalog_get_name(const AttendanceCatalog *cat, size_t index);
const char        *catalog_get_course(const AttendanceCatalog *cat, size_t index);
bool               catalog_get_sorted_hint(const AttendanceCatalog *cat);

void               catalog_display_record(const AttendanceRecord *rec);
void               catalog_display_all(const AttendanceCatalog *cat, size_t max_rows);

int                catalog_load_file(AttendanceCatalog *cat, const char *path);
int                catalog_save_file(const AttendanceCatalog *cat, const char *path);

AttendanceCatalog *catalog_generate(size_t n, DataOrder order, uint64_t seed);
const char        *data_order_name(DataOrder order);
int                catalog_extract_student_statuses(const AttendanceCatalog *cat,
                                                    int student_id,
                                                    char *out_buf,
                                                    size_t max_len,
                                                    size_t *out_len);

#endif
