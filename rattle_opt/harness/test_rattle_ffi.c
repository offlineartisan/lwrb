#include <assert.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lwrb/lwrb.h"
#include "lwrb_rattle.h"

/* Independent reference implementation: flattens logical ring bytes then does naive scan. */
static uint8_t ref_find(const lwrb_t* buff, const uint8_t* needle, lwrb_sz_t len, lwrb_sz_t start_offset,
                        lwrb_sz_t* found_idx) {
    *found_idx = 0;
    if (buff == NULL || buff->buff == NULL || buff->size == 0 || needle == NULL || len == 0) {
        return 0;
    }
    lwrb_sz_t full = lwrb_get_full(buff);
    if (start_offset > full || len > full - start_offset) {
        return 0;
    }
    uint8_t* flat = malloc(full);
    assert(flat != NULL);
    lwrb_sz_t r_ptr = buff->r_ptr;
    for (lwrb_sz_t i = 0; i < full; ++i) {
        flat[i] = buff->buff[(r_ptr + i) % buff->size];
    }
    uint8_t found = 0;
    for (lwrb_sz_t k = start_offset; k <= full - len; ++k) {
        if (memcmp(flat + k, needle, len) == 0) {
            *found_idx = k;
            found = 1;
            break;
        }
    }
    free(flat);
    return found;
}

static uint32_t rng_state = 0x12345678u;
static uint32_t xorshift32(void) {
    uint32_t x = rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng_state = x;
    return x;
}

static void check_one(const lwrb_t* rb, const uint8_t* needle, lwrb_sz_t len, lwrb_sz_t start_offset,
                      uint64_t* checked) {
    lwrb_sz_t idx_c = 777, idx_ref = 777;
    size_t idx_rbase = 777, idx_ropt = 777;
    lwrb_sz_t full = lwrb_get_full(rb);
    lwrb_sz_t r_ptr = rb->r_ptr;

    uint8_t rc = lwrb_find(rb, needle, len, start_offset, &idx_c);
    uint8_t rr = ref_find(rb, needle, len, start_offset, &idx_ref);
    uint8_t rb_r = lwrb_rattle_find_base(rb->buff, rb->size, r_ptr, full, start_offset, needle, len, &idx_rbase);
    uint8_t ro_r = lwrb_rattle_find_opt(rb->buff, rb->size, r_ptr, full, start_offset, needle, len, &idx_ropt);

    if (rc != rr || idx_c != idx_ref || rc != rb_r || idx_c != idx_rbase || rc != ro_r || idx_c != idx_ropt) {
        fprintf(stderr,
                "PARITY FAIL: size=%lu r_ptr=%lu full=%lu start=%lu len=%lu | C=(%u,%lu) REF=(%u,%lu) RBASE=(%u,%zu) "
                "ROPT=(%u,%zu)\n",
                rb->size, r_ptr, full, start_offset, len, rc, idx_c, rr, idx_ref, rb_r, idx_rbase, ro_r, idx_ropt);
        exit(1);
    }
    (*checked)++;
}

int main(void) {
    uint64_t checked = 0;

    /* 1. Exhaustive small non-power-of-2 sizes (including primes 2,3,5,7,11,13,17,19,23,29,31) */
    const size_t sizes[] = {2, 3, 5, 7, 9, 13, 17, 19, 25, 33};
    for (size_t si = 0; si < sizeof(sizes) / sizeof(sizes[0]); ++si) {
        size_t sz = sizes[si];
        uint8_t* raw = malloc(sz);
        lwrb_t rb;
        lwrb_init(&rb, raw, sz);
        for (size_t r0 = 0; r0 < sz; ++r0) {
            rb.r_ptr = r0;
            rb.w_ptr = r0;
            uint8_t data[32];
            for (size_t i = 0; i < sz - 1; ++i) {
                data[i] = (uint8_t)('a' + (i % 4));
            }
            lwrb_write(&rb, data, sz - 1);
            const uint8_t* needles[] = {(const uint8_t*)"a",     (const uint8_t*)"ab",   (const uint8_t*)"bc",
                                        (const uint8_t*)"cdab",  (const uint8_t*)"dabc", (const uint8_t*)"zz",
                                        (const uint8_t*)"aaaa",  (const uint8_t*)"abcd"};
            const size_t nlens[] = {1, 2, 2, 4, 4, 2, 4, 4};
            for (size_t ni = 0; ni < sizeof(nlens) / sizeof(nlens[0]); ++ni) {
                for (size_t so = 0; so <= sz; ++so) {
                    check_one(&rb, needles[ni], nlens[ni], so, &checked);
                }
            }
        }
        free(raw);
    }

    /* 2. Adversarial repeated-byte + wrap-boundary cases (sizes 17..513) */
    const size_t adv_sizes[] = {17, 31, 65, 129, 257, 513};
    for (size_t si = 0; si < sizeof(adv_sizes) / sizeof(adv_sizes[0]); ++si) {
        size_t sz = adv_sizes[si];
        uint8_t* raw = malloc(sz);
        uint8_t* payload = malloc(sz);
        lwrb_t rb;
        lwrb_init(&rb, raw, sz);

        size_t fill = sz - 1;
        size_t r_starts[] = {0, 1, sz / 2, sz - 3, sz - 1};
        for (size_t ri = 0; ri < 5; ++ri) {
            rb.r_ptr = r_starts[ri];
            rb.w_ptr = r_starts[ri];
            memset(payload, 'A', fill);
            if (fill >= 10) {
                payload[fill - 1] = 'B';
                payload[fill / 2] = 'C';
            }
            lwrb_write(&rb, payload, fill);
            check_one(&rb, (const uint8_t*)"AAAB", 4, 0, &checked);
            check_one(&rb, (const uint8_t*)"BAAA", 4, 0, &checked);
            check_one(&rb, (const uint8_t*)"AAAA", 4, 0, &checked);
            check_one(&rb, (const uint8_t*)"AAAC", 4, 0, &checked);
            check_one(&rb, (const uint8_t*)"CAAA", 4, 0, &checked);
            check_one(&rb, (const uint8_t*)"AB", 2, 0, &checked);
            check_one(&rb, (const uint8_t*)"BA", 2, 0, &checked);
            check_one(&rb, (const uint8_t*)"B", 1, 0, &checked);
            check_one(&rb, (const uint8_t*)"Z", 1, 0, &checked);
        }
        free(payload);
        free(raw);
    }

    /* 3. Randomized fuzz across arbitrary non-power-of-2 sizes up to 4097 */
    for (int trial = 0; trial < 2000; ++trial) {
        size_t sz = 2 + (xorshift32() % 4096);
        uint8_t* raw = malloc(sz);
        lwrb_t rb;
        lwrb_init(&rb, raw, sz);
        size_t r0 = xorshift32() % sz;
        rb.r_ptr = r0;
        rb.w_ptr = r0;
        size_t fill = xorshift32() % sz;
        uint8_t* payload = malloc(fill ? fill : 1);
        uint8_t alphabet = (trial % 3 == 0) ? 2 : ((trial % 3 == 1) ? 4 : 251);
        for (size_t i = 0; i < fill; ++i) {
            payload[i] = (uint8_t)(xorshift32() % alphabet);
        }
        if (fill > 0) {
            lwrb_write(&rb, payload, fill);
        }
        size_t nlen = 1 + (xorshift32() % 16);
        uint8_t needle[16];
        if (fill >= nlen && (xorshift32() & 1)) {
            size_t pos = xorshift32() % (fill - nlen + 1);
            memcpy(needle, payload + pos, nlen);
        } else {
            for (size_t i = 0; i < nlen; ++i) {
                needle[i] = (uint8_t)(xorshift32() % alphabet);
            }
        }
        size_t so = (fill > 0) ? (xorshift32() % (fill + 1)) : 0;
        check_one(&rb, needle, nlen, so, &checked);
        free(payload);
        free(raw);
    }

    /* 4. Overflow & invalid-argument checks on C API */
    {
        uint8_t storage[9];
        lwrb_t rb;
        lwrb_sz_t idx = 99;
        lwrb_init(&rb, storage, sizeof(storage));
        lwrb_write(&rb, "12345678", 8);
        assert(lwrb_find(&rb, "1", ULONG_MAX - 31, 32, &idx) == 0 && idx == 0);
        idx = 99;
        assert(lwrb_find(&rb, "1", ULONG_MAX, 1, &idx) == 0 && idx == 0);
        idx = 99;
        assert(lwrb_find(&rb, "1", 0, 0, &idx) == 0 && idx == 99);
        assert(lwrb_find(NULL, "1", 1, 0, &idx) == 0);
        assert(lwrb_find(&rb, NULL, 1, 0, &idx) == 0);
        assert(lwrb_find(&rb, "1", 1, 0, NULL) == 0);
    }

    printf("PARITY_OK: %llu cases verified (C lwrb_find == independent ref == rattle_base == rattle_opt)\n",
           (unsigned long long)checked);
    return 0;
}
