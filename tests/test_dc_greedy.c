#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "engine.h"

int main(void) {
    const char *fixed[6] = {"", "P", "A", "AAAAAA", "AAPAAAPAA", "PAAAPAAAP"};
    for (int i = 0; i < 6; ++i) {
        size_t len = strlen(fixed[i]);
        AbsenceRunResult bf = longest_absence_bruteforce(fixed[i], len);
        AbsenceRunResult dc = longest_absence_dc(fixed[i], len);
        AbsenceRunResult gr = longest_absence_greedy(fixed[i], len);
        assert(dc.max_len == bf.max_len && dc.start_index == bf.start_index && dc.end_index == bf.end_index);
        assert(gr.max_len == bf.max_len && gr.start_index == bf.start_index && gr.end_index == bf.end_index);
    }

    uint64_t rng = 987654321ULL;
    const char chars[3] = {'P', 'A', 'L'};
    char buf[24];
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
        assert(dc.max_len == bf.max_len && dc.start_index == bf.start_index && dc.end_index == bf.end_index);
        assert(gr.max_len == bf.max_len && gr.start_index == bf.start_index && gr.end_index == bf.end_index);
    }

    printf("All dc_greedy tests passed.\n");
    return 0;
}
