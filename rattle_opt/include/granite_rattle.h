/* SPDX-License-Identifier: MIT */
#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Preconditions for both granite_frustum_cull_batch_{base,opt}:
 * - px/py/pz/pw must each be non-NULL with length == 6.
 * - lx/ly/lz/lw/hx/hy/hz/hw and out must each be non-NULL with identical length n.
 * - out must not alias any input slice.
 * - Writes 1 (visible, all 6 balanced-tree plane dot products >= 0.0f) or 0 (culled).
 */
void granite_frustum_cull_batch_base(
    const float *px_ptr, size_t px_len,
    const float *py_ptr, size_t py_len,
    const float *pz_ptr, size_t pz_len,
    const float *pw_ptr, size_t pw_len,
    const float *lx_ptr, size_t lx_len,
    const float *ly_ptr, size_t ly_len,
    const float *lz_ptr, size_t lz_len,
    const float *lw_ptr, size_t lw_len,
    const float *hx_ptr, size_t hx_len,
    const float *hy_ptr, size_t hy_len,
    const float *hz_ptr, size_t hz_len,
    const float *hw_ptr, size_t hw_len,
    uint32_t *out_ptr, size_t out_len);

void granite_frustum_cull_batch_opt(
    const float *px_ptr, size_t px_len,
    const float *py_ptr, size_t py_len,
    const float *pz_ptr, size_t pz_len,
    const float *pw_ptr, size_t pw_len,
    const float *lx_ptr, size_t lx_len,
    const float *ly_ptr, size_t ly_len,
    const float *lz_ptr, size_t lz_len,
    const float *lw_ptr, size_t lw_len,
    const float *hx_ptr, size_t hx_len,
    const float *hy_ptr, size_t hy_len,
    const float *hz_ptr, size_t hz_len,
    const float *hw_ptr, size_t hw_len,
    uint32_t *out_ptr, size_t out_len);

#ifdef __cplusplus
}
#endif
