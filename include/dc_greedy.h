#ifndef DC_GREEDY_H
#define DC_GREEDY_H

#include <stddef.h>

typedef struct AbsenceRunResult {
    size_t max_len;
    size_t start_index;
    size_t end_index;
} AbsenceRunResult;

AbsenceRunResult longest_absence_dc(const char *seq, size_t n);
AbsenceRunResult longest_absence_greedy(const char *seq, size_t n);
AbsenceRunResult longest_absence_bruteforce(const char *seq, size_t n);

#endif
