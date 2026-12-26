#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "lwrb/lwrb.h"
#include "lwrb_rattle.h"

static inline double now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1e9 + ts.tv_nsec;
}

static int cmp_double(const void* a, const void* b) {
    double da = *(const double*)a;
    double db = *(const double*)b;
    return (da > db) - (da < db);
}

static double median25(double arr[25]) {
    qsort(arr, 25, sizeof(double), cmp_double);
    return arr[12];
}

static void bench_case(const char* name, size_t cap, size_t r_init, size_t fill, const char* needle, size_t nlen,
                       size_t place_at, int rounds) {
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

    lwrb_sz_t full = lwrb_get_full(&rb);
    lwrb_sz_t r_ptr = rb.r_ptr;

    /* Warmup */
    volatile uint64_t sink = 0;
    for (int w = 0; w < 2000; ++w) {
        lwrb_sz_t idx = 0;
        size_t ridx = 0;
        sink += lwrb_find(&rb, needle, nlen, 0, &idx) + idx;
        sink += lwrb_rattle_find_base(rb.buff, rb.size, r_ptr, full, 0, (const uint8_t*)needle, nlen, &ridx) + ridx;
        sink += lwrb_rattle_find_opt(rb.buff, rb.size, r_ptr, full, 0, (const uint8_t*)needle, nlen, &ridx) + ridx;
    }

    double tc[25], trb[25], tro[25];
    for (int t = 0; t < 25; ++t) {
        double t0 = now_ns();
        for (int i = 0; i < rounds; ++i) {
            lwrb_sz_t idx = 0;
            sink += lwrb_find(&rb, needle, nlen, 0, &idx) + idx;
        }
        tc[t] = (now_ns() - t0) / rounds;

        t0 = now_ns();
        for (int i = 0; i < rounds; ++i) {
            size_t ridx = 0;
            sink += lwrb_rattle_find_base(rb.buff, rb.size, r_ptr, full, 0, (const uint8_t*)needle, nlen, &ridx) + ridx;
        }
        trb[t] = (now_ns() - t0) / rounds;

        t0 = now_ns();
        for (int i = 0; i < rounds; ++i) {
            size_t ridx = 0;
            sink += lwrb_rattle_find_opt(rb.buff, rb.size, r_ptr, full, 0, (const uint8_t*)needle, nlen, &ridx) + ridx;
        }
        tro[t] = (now_ns() - t0) / rounds;
    }

    printf("%-24s | C_lwrb=%8.1f ns | rattle_base=%8.1f ns | rattle_opt=%8.1f ns | rattle_ratio=%5.2fx\n", name,
           median25(tc), median25(trb), median25(tro), median25(trb) / median25(tro));
    (void)sink;
    free(payload);
    free(raw);
}

int main(void) {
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
    return 0;
}
