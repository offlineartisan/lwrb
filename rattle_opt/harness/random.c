#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "lwrb/lwrb.h"

int
main(void) {
    unsigned char storage[521], payload[521], needle[521];
    srand(41);
    for (unsigned i = 0; i < 200000; i++) {
        unsigned cap = 2 + rand() % 520, n = 1 + rand() % (cap - 1), off = rand() % (n + 1), len = 1 + rand() % n,
                 alphabet = 1 + rand() % 8;
        for (unsigned j = 0; j < n; j++) {
            payload[j] = rand() % alphabet;
        }
        if (i % 2) {
            memcpy(needle, payload + rand() % (n - len + 1), len);
        } else {
            for (unsigned j = 0; j < len; j++) {
                needle[j] = rand() % alphabet;
            }
        }
        lwrb_t rb;
        lwrb_init(&rb, storage, cap);
        rb.r_ptr = rb.w_ptr = rand() % cap;
        assert(lwrb_write(&rb, payload, n) == n);
        lwrb_sz_t idx = 99, expected = 0;
        int found = 0;
        for (unsigned j = off; j + len <= n; j++) {
            if (!memcmp(payload + j, needle, len)) {
                found = 1;
                expected = j;
                break;
            }
        }
        assert(lwrb_find(&rb, needle, len, off, &idx) == found && idx == expected);
    }
    puts("200000 comparisons passed");
}
