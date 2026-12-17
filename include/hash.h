#ifndef HASH_H
#define HASH_H

#include "record.h"

#define HASH_OK           0
#define HASH_NOT_FOUND   -1
#define HASH_ERR_FULL    -2
#define HASH_ERR_INVALID -3
#define HASH_ERR_NOMEM   -4

typedef struct HashTable HashTable;

HashTable *hash_create(size_t initial_capacity, bool auto_resize);
void       hash_destroy(HashTable *ht);
int        hash_insert(HashTable *ht, const AttendanceRecord *rec, uint64_t *out_probes);
int        hash_find(const HashTable *ht, int student_id, AttendanceRecord *out_rec, uint64_t *out_probes);
int        hash_delete(HashTable *ht, int student_id, uint64_t *out_probes);

size_t     hash_get_count(const HashTable *ht);
size_t     hash_get_capacity(const HashTable *ht);
size_t     hash_get_tombstone_count(const HashTable *ht);
double     hash_get_load_factor(const HashTable *ht);
void       hash_print_stats(const HashTable *ht);
int        catalog_populate_hash(const AttendanceCatalog *cat, HashTable *ht);

#endif
