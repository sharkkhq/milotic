/* ============================================================================
 * include/milotic_bifrost.h — Freestanding Zero-Malloc C ABI for Milotic Bifrost Ergo
 *
 * Composes cleanly with libmilotic.a, libmilotic_kahlua.a, libmilotic_chai.a,
 * or libmilotic_espresso.a (zero libc, zero global state, zero symbol overlap).
 * Auto-probes hardware GPU (AMD RDNA2/3 via std/bifrost/auto.asm) with
 * seamless multi-core SIMD CPU fallback (SSE2/AVX2/NEON).
 * ============================================================================ */

#ifndef MILOTIC_BIFROST_H
#define MILOTIC_BIFROST_H

#include <stddef.h>
#include <stdint.h>
#include "milotic.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct milotic_bifrost milotic_bifrost_t;

#define MILOTIC_BIFROST_BACKEND_AMD  2u
#define MILOTIC_BIFROST_BACKEND_CPU  7u

typedef struct milotic_bifrost_render_desc {
    const milotic_quad_instance_t *quads;
    uint32_t                       count;
    uint32_t                       vp_w;
    uint32_t                       vp_h;
    uint32_t                       clear_bgra;
    uint32_t                      *out_bgra;
} milotic_bifrost_render_desc_t;

MILOTIC_ABI size_t             milotic_bifrost_footprint(void);
MILOTIC_ABI milotic_bifrost_t *milotic_bifrost_init(void *arena, size_t bytes, uint32_t prefer_gpu);
MILOTIC_ABI void               milotic_bifrost_close(milotic_bifrost_t *bf);
MILOTIC_ABI uint32_t           milotic_bifrost_backend(const milotic_bifrost_t *bf);
MILOTIC_ABI uint32_t           milotic_bifrost_last_stats(const milotic_bifrost_t *bf, uint32_t *out_drawn, uint32_t *out_skipped, uint32_t *out_vp3d);
MILOTIC_ABI int32_t            milotic_bifrost_render(milotic_bifrost_t *bf, const milotic_bifrost_render_desc_t *desc);

#ifdef __cplusplus
}
#endif

#endif /* MILOTIC_BIFROST_H */
