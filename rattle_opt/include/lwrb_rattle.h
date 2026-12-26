#ifndef LWRB_RATTLE_H
#define LWRB_RATTLE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Proved reference model of lwrb_find (byte-by-byte circular wrap scan).
 *
 * Preconditions:
 *   - buf_ptr != NULL when buf_len > 0; needle_ptr != NULL when needle_len > 0
 *   - found_idx != NULL
 *   - r_ptr < buf_len, full < buf_len, buf_len > 0, needle_len > 0
 * Returns 1 and writes *found_idx on match; returns 0 and writes *found_idx = 0 otherwise.
 */
uint8_t lwrb_rattle_find_base(const uint8_t* buf_ptr, size_t buf_len, size_t r_ptr, size_t full, size_t start_offset,
                              const uint8_t* needle_ptr, size_t needle_len, size_t* found_idx);

/*
 * Proved optimized two-segment adaptive-anchor ring search matching lwrb_find_base.
 *
 * Same preconditions and return contract as lwrb_rattle_find_base.
 */
uint8_t lwrb_rattle_find_opt(const uint8_t* buf_ptr, size_t buf_len, size_t r_ptr, size_t full, size_t start_offset,
                             const uint8_t* needle_ptr, size_t needle_len, size_t* found_idx);

#ifdef __cplusplus
}
#endif

#endif /* LWRB_RATTLE_H */
