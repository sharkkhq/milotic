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

/* Texture pixel/block formats (values match Bifrost bt.Format) */
#define MILOTIC_BIFROST_FMT_RGBA8    1u
#define MILOTIC_BIFROST_FMT_BGRA8    2u
#define MILOTIC_BIFROST_FMT_R8       7u
#define MILOTIC_BIFROST_FMT_BC1     12u
#define MILOTIC_BIFROST_FMT_BC3     14u
#define MILOTIC_BIFROST_FMT_BC4     16u
#define MILOTIC_BIFROST_FMT_BC5     17u
#define MILOTIC_BIFROST_FMT_BC7     19u
#define MILOTIC_BIFROST_FMT_ASTC_4X4 21u

typedef struct milotic_bifrost_render_desc {
    const milotic_quad_instance_t *quads;
    uint32_t                       count;
    uint32_t                       vp_w;
    uint32_t                       vp_h;
    uint32_t                       clear_bgra;
    uint32_t                      *out_bgra;
} milotic_bifrost_render_desc_t;

/* 40-byte texture upload descriptor (2-arg ABI, Win64-safe) */
typedef struct milotic_bifrost_tex_desc {
    uint32_t   tex_id;       /* >= 1; matches milotic_quad_instance_t.tex_id */
    uint32_t   width;        /* texels (or blocks*4 for BCn/ASTC) */
    uint32_t   height;
    uint32_t   stride_bytes; /* 0 = tightly packed, else >= row bytes */
    uint32_t   fmt;          /* MILOTIC_BIFROST_FMT_* */
    uint32_t   _pad0;
    const void *data;
    uint64_t   data_bytes;
} milotic_bifrost_tex_desc_t;

MILOTIC_ABI size_t             milotic_bifrost_footprint(void);
MILOTIC_ABI milotic_bifrost_t *milotic_bifrost_init(void *arena, size_t bytes, uint32_t prefer_gpu);
MILOTIC_ABI void               milotic_bifrost_close(milotic_bifrost_t *bf);
MILOTIC_ABI uint32_t           milotic_bifrost_backend(const milotic_bifrost_t *bf);
MILOTIC_ABI uint32_t           milotic_bifrost_last_stats(const milotic_bifrost_t *bf, uint32_t *out_drawn, uint32_t *out_skipped, uint32_t *out_vp3d);
typedef struct milotic_bifrost_frame_profile {
    uint64_t ticks, clock_hz; /* GPU command timestamps; both zero when unavailable */
    uint32_t draws, vertices;
} milotic_bifrost_frame_profile_t;
MILOTIC_ABI int32_t milotic_bifrost_render_profile(milotic_bifrost_t *bf, const milotic_bifrost_render_desc_t *desc,
                                                    milotic_bifrost_frame_profile_t *profile);
MILOTIC_ABI int32_t            milotic_bifrost_render(milotic_bifrost_t *bf, const milotic_bifrost_render_desc_t *desc);
MILOTIC_ABI int32_t            milotic_bifrost_upload_texture(milotic_bifrost_t *bf, const milotic_bifrost_tex_desc_t *desc);
MILOTIC_ABI int32_t            milotic_bifrost_free_texture(milotic_bifrost_t *bf, uint32_t tex_id);
MILOTIC_ABI uint32_t           milotic_bifrost_load_fonts_glyf(milotic_bifrost_t *bf, const void *data, size_t len);
MILOTIC_ABI uint32_t           milotic_bifrost_load_icons(milotic_bifrost_t *bf, const void *data, size_t len);

#ifdef __cplusplus
}
#endif

#endif /* MILOTIC_BIFROST_H */
