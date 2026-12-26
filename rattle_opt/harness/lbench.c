#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "lwrb/lwrb.h"

static inline double
now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts);
    return ts.tv_sec * 1e9 + ts.tv_nsec;
}

static int
cmp_double(const void* a, const void* b) {
    double da = *(const double*)a;
    double db = *(const double*)b;
    return (da > db) - (da < db);
}

static double
median25(double arr[25]) {
    qsort(arr, 25, sizeof(double), cmp_double);
    return arr[12];
}

static void
bench_case(const char* name, size_t cap, size_t r_init, size_t fill, const char* needle, size_t nlen, size_t place_at,
           int rounds) {
    uint8_t* raw = malloc(cap);
    lwrb_t rb;
    lwrb_init(&rb, raw, cap);
    rb.r_ptr = r_init;
    rb.w_ptr = r_init;
    uint8_t* payload = malloc(fill);
    memset(payload, 'A', fill);
    if (place_at != (size_t)-1) {
        memcpy(payload + place_at, needle, nlen);
    }
    lwrb_write(&rb, payload, fill);

    volatile uint64_t sink = 0;
    double tc[25];
    for (int t = 0; t < 25; t++) {
        double start = now_ns();
        for (int i = 0; i < rounds; i++) {
            lwrb_sz_t idx = 0;
            int found = lwrb_find(&rb, needle, nlen, 0, &idx);
            sink += found + idx;
        }
        tc[t] = (now_ns() - start) / rounds;
    }
    printf("%s %.1f\n", name, median25(tc));
    (void)sink;
    free(payload);
    free(raw);
}

int
main(void) {
    bench_case("tiny8_hit0_len3", 9, 0, 8, "123", 3, 0, 100000);
    bench_case("tiny8_hit5_wrap_len3", 9, 6, 8, "123", 3, 5, 100000);
    bench_case("small64_crlf_end", 65, 40, 64, "\r\n", 2, 62, 50000);
    bench_case("med256_crlf_wrapped", 257, 200, 256, "\r\n", 2, 240, 20000);
    bench_case("med1024_at_ok_wrapped", 1025, 700, 1024, "OK\r\n", 4, 900, 10000);
    bench_case("large4096_crlf_wrap", 4097, 3000, 4096, "\r\n", 2, 3900, 5000);
    bench_case("large4096_miss_len4", 4097, 3000, 4096, "SYNC", 4, (size_t)-1, 5000);
    bench_case("large4096_1byte_wrap", 4097, 3000, 4096, "\n", 1, 3900, 5000);
    bench_case("large4096_span_wrap", 4097, 3000, 4096, "ABCD", 4, 1095, 5000);
    bench_case("large4096_false_pfx", 4097, 3000, 4096, "AAAB", 4, 3900, 5000);
    bench_case("repeat_ends", 4097, 3000, 4096, "ABA", 3, (size_t)-1, 500);
    bench_case("repeat_both", 4097, 3000, 4096, "AAAA", 4, 0, 5000);
    return 0;
}
