#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "engine.h"

/* Open addressing with linear probing and tombstones for safe deletions. */
typedef enum SlotState {
    SLOT_EMPTY     = 0,
    SLOT_OCCUPIED  = 1,
    SLOT_TOMBSTONE = 2
} SlotState;

typedef struct HashSlot {
    SlotState        state;
    AttendanceRecord record;
} HashSlot;

struct HashTable {
    HashSlot *slots;
    size_t    capacity;
    size_t    count;
    size_t    tombstones;
    bool      auto_resize;
};

static bool is_prime_sz(size_t n) {
    if (n < 2) {
        return false;
    }
    if (n == 2 || n == 3) {
        return true;
    }
    if (n % 2 == 0 || n % 3 == 0) {
        return false;
    }
    for (size_t i = 5; i <= n / i; i += 6) {
        if (n % i == 0 || n % (i + 2) == 0) {
            return false;
        }
    }
    return true;
}

static size_t next_prime_sz(size_t n) {
    if (n <= 2) {
        return 2;
    }
    if (n % 2 == 0) {
        n++;
    }
    while (!is_prime_sz(n)) {
        n += 2;
    }
    return n;
}

static uint32_t mix_u32(uint32_t x) {
    x ^= x >> 16;
    x *= 0x85ebca6bU;
    x ^= x >> 13;
    x *= 0xc2b2ae35U;
    x ^= x >> 16;
    return x;
}

static size_t hash_index(int student_id, size_t capacity) {
    return (size_t)(mix_u32((uint32_t)student_id) % (uint32_t)capacity);
}

static int hash_rehash(HashTable *ht, size_t new_capacity) {
    size_t cap = next_prime_sz(new_capacity < 17 ? 17 : new_capacity);
    HashSlot *new_slots = (HashSlot *)calloc(cap, sizeof(HashSlot));
    if (!new_slots) {
        return HASH_ERR_NOMEM;
    }

    for (size_t i = 0; i < ht->capacity; ++i) {
        if (ht->slots[i].state == SLOT_OCCUPIED) {
            size_t idx = hash_index(ht->slots[i].record.student_id, cap);
            while (new_slots[idx].state == SLOT_OCCUPIED) {
                idx = (idx + 1) % cap;
            }
            new_slots[idx].state = SLOT_OCCUPIED;
            new_slots[idx].record = ht->slots[i].record;
        }
    }

    free(ht->slots);
    ht->slots = new_slots;
    ht->capacity = cap;
    ht->tombstones = 0;
    return HASH_OK;
}

HashTable *hash_create(size_t initial_capacity, bool auto_resize) {
    HashTable *ht = (HashTable *)malloc(sizeof(HashTable));
    if (!ht) {
        return NULL;
    }
    size_t cap = (initial_capacity == 0) ? 17 : initial_capacity;
    if (auto_resize) {
        cap = next_prime_sz(cap < 17 ? 17 : cap);
    }
    ht->slots = (HashSlot *)calloc(cap, sizeof(HashSlot));
    if (!ht->slots) {
        free(ht);
        return NULL;
    }
    ht->capacity = cap;
    ht->count = 0;
    ht->tombstones = 0;
    ht->auto_resize = auto_resize;
    return ht;
}

void hash_destroy(HashTable *ht) {
    if (!ht) {
        return;
    }
    free(ht->slots);
    free(ht);
}

int hash_insert(HashTable *ht, const AttendanceRecord *rec, uint64_t *out_probes) {
    if (out_probes) {
        *out_probes = 0;
    }
    if (!ht || !rec || ht->capacity == 0) {
        return HASH_ERR_INVALID;
    }

    if (ht->auto_resize && (ht->count + ht->tombstones + 1) * 10 > ht->capacity * 7) {
        size_t target = (ht->tombstones > ht->count && ht->count * 2 <= ht->capacity)
            ? ht->capacity : ht->capacity * 2;
        int rrc = hash_rehash(ht, target);
        if (rrc != HASH_OK) {
            return rrc;
        }
    }

    size_t start = hash_index(rec->student_id, ht->capacity);
    size_t first_tombstone = ht->capacity;
    uint64_t probes = 0;

    for (size_t step = 0; step < ht->capacity; ++step) {
        size_t idx = (start + step) % ht->capacity;
        probes++;
        SlotState st = ht->slots[idx].state;

        if (st == SLOT_OCCUPIED) {
            if (ht->slots[idx].record.student_id == rec->student_id) {
                ht->slots[idx].record = *rec;
                if (out_probes) {
                    *out_probes = probes;
                }
                return HASH_OK;
            }
        } else if (st == SLOT_TOMBSTONE) {
            if (first_tombstone == ht->capacity) {
                first_tombstone = idx;
            }
        } else {
            size_t target_idx = (first_tombstone != ht->capacity) ? first_tombstone : idx;
            if (ht->slots[target_idx].state == SLOT_TOMBSTONE) {
                ht->tombstones--;
            }
            ht->slots[target_idx].state = SLOT_OCCUPIED;
            ht->slots[target_idx].record = *rec;
            ht->count++;
            if (out_probes) {
                *out_probes = probes;
            }
            return HASH_OK;
        }
    }

    if (first_tombstone != ht->capacity) {
        ht->tombstones--;
        ht->slots[first_tombstone].state = SLOT_OCCUPIED;
        ht->slots[first_tombstone].record = *rec;
        ht->count++;
        if (out_probes) {
            *out_probes = probes;
        }
        return HASH_OK;
    }

    if (out_probes) {
        *out_probes = probes;
    }
    return HASH_ERR_FULL;
}

int hash_find(const HashTable *ht, int student_id, AttendanceRecord *out_rec, uint64_t *out_probes) {
    if (out_probes) {
        *out_probes = 0;
    }
    if (!ht || ht->capacity == 0) {
        return HASH_ERR_INVALID;
    }

    size_t start = hash_index(student_id, ht->capacity);
    uint64_t probes = 0;

    for (size_t step = 0; step < ht->capacity; ++step) {
        size_t idx = (start + step) % ht->capacity;
        probes++;
        SlotState st = ht->slots[idx].state;

        if (st == SLOT_EMPTY) {
            break;
        }
        if (st == SLOT_OCCUPIED && ht->slots[idx].record.student_id == student_id) {
            if (out_rec) {
                *out_rec = ht->slots[idx].record;
            }
            if (out_probes) {
                *out_probes = probes;
            }
            return HASH_OK;
        }
    }

    if (out_probes) {
        *out_probes = probes;
    }
    return HASH_NOT_FOUND;
}

int hash_delete(HashTable *ht, int student_id, uint64_t *out_probes) {
    if (out_probes) {
        *out_probes = 0;
    }
    if (!ht || ht->capacity == 0) {
        return HASH_ERR_INVALID;
    }

    size_t start = hash_index(student_id, ht->capacity);
    uint64_t probes = 0;

    for (size_t step = 0; step < ht->capacity; ++step) {
        size_t idx = (start + step) % ht->capacity;
        probes++;
        SlotState st = ht->slots[idx].state;

        if (st == SLOT_EMPTY) {
            break;
        }
        if (st == SLOT_OCCUPIED && ht->slots[idx].record.student_id == student_id) {
            ht->slots[idx].state = SLOT_TOMBSTONE;
            memset(&ht->slots[idx].record, 0, sizeof(AttendanceRecord));
            ht->count--;
            ht->tombstones++;
            if (out_probes) {
                *out_probes = probes;
            }
            return HASH_OK;
        }
    }

    if (out_probes) {
        *out_probes = probes;
    }
    return HASH_NOT_FOUND;
}

size_t hash_get_count(const HashTable *ht) {
    return ht ? ht->count : 0;
}

size_t hash_get_capacity(const HashTable *ht) {
    return ht ? ht->capacity : 0;
}

size_t hash_get_tombstone_count(const HashTable *ht) {
    return ht ? ht->tombstones : 0;
}

double hash_get_load_factor(const HashTable *ht) {
    return (ht && ht->capacity > 0) ? (double)ht->count / (double)ht->capacity : 0.0;
}

void hash_print_stats(const HashTable *ht) {
    if (!ht) {
        printf("Hash table is NULL.\n");
        return;
    }
    printf("Capacity: %zu | Items: %zu | Tombstones: %zu | Load factor: %.3f\n",
           ht->capacity, ht->count, ht->tombstones, hash_get_load_factor(ht));
}
