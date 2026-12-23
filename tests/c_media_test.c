/* ============================================================================
 * tests/c_media_test.c — Standalone C Verification Suite for Milotic Media
 *
 * Links BOTH `libmilotic.a` and `libmilotic_media.a` (static PIE & shared .so)
 * to verify zero symbol collisions and end-to-end correctness of:
 *   M1. C ABI struct sizes & boundary error handling
 *   M2. Multi-format lossless image round-trips (PNG, QOI, WebP, BMP, TGA, PNM, GIF, ICO, CUR)
 *   M3. JPEG lossy encode + auto-probe + decode round-trip
 *   M4. End-to-end Milotic UI framebuffer encode, CUR hardware cursor & MediaSlot integration
 *   M5. 6-codec compression & auto-probing decompression (Zstd, Gzip, Zlib, LZ4F, LZ4, Deflate)
 *   M6. Verified SPK archive build, BLAKE3/CRC32C open, find, read & tamper detection
 *   M7. Adversarial edge cases (overflow dims, corrupt bytes, tiny buffers, NULL args)
 * ============================================================================ */

#define _POSIX_C_SOURCE 200809L
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "milotic.h"
#include "milotic_media.h"

static int g_pass = 0, g_fail = 0;

#define CHECK(cond, msg) do { \
    if (!(cond)) { fprintf(stderr, "  [FAIL] %s (line %d)\n", (msg), __LINE__); g_fail++; return; } \
} while (0)

static void report_suite(const char *name) {
    printf("[PASS] %s\n", name);
    g_pass++;
}

static void fill_pattern_rgba(uint8_t *rgba, uint32_t w, uint32_t h, int with_alpha) {
    for (uint32_t y = 0; y < h; y++) {
        for (uint32_t x = 0; x < w; x++) {
            size_t o = ((size_t)y * w + x) * 4u;
            rgba[o + 0] = (uint8_t)((x * 13u + y * 5u) & 0xFFu);
            rgba[o + 1] = (uint8_t)((y * 17u + 40u) & 0xFFu);
            rgba[o + 2] = (uint8_t)(((x ^ y) * 9u + 80u) & 0xFFu);
            rgba[o + 3] = with_alpha ? (uint8_t)((((x + y) & 3u) == 0u) ? 128u : 255u) : 255u;
        }
    }
}

static uint8_t ref_mul255(uint32_t c, uint32_t a) {
    uint32_t t = c * a + 128u;
    return (uint8_t)((t + (t >> 8)) >> 8);
}

static void test_m1_abi_sizes(void) {
    CHECK(sizeof(milotic_image_info_t) == 64, "milotic_image_info_t == 64B");
    CHECK(sizeof(milotic_frame_info_t) == 32, "milotic_frame_info_t == 32B");
    CHECK(sizeof(milotic_image_decode_desc_t) == 80, "milotic_image_decode_desc_t == 80B");
    CHECK(sizeof(milotic_image_encode_desc_t) == 80, "milotic_image_encode_desc_t == 80B");
    CHECK(sizeof(milotic_anim_composite_desc_t) == 40, "milotic_anim_composite_desc_t == 40B");
    CHECK(sizeof(milotic_image_scale_desc_t) == 48, "milotic_image_scale_desc_t == 48B");
    CHECK(sizeof(milotic_compress_desc_t) == 64, "milotic_compress_desc_t == 64B");
    CHECK(sizeof(milotic_spk_archive_t) == 144, "milotic_spk_archive_t == 144B");
    CHECK(sizeof(milotic_spk_entry_t) == 32, "milotic_spk_entry_t == 32B");
    CHECK(sizeof(milotic_spk_read_desc_t) == 48, "milotic_spk_read_desc_t == 48B");
    CHECK(sizeof(milotic_spk_open_desc_t) == 40, "milotic_spk_open_desc_t == 40B");
    CHECK(sizeof(milotic_spk_builder_t) == 136, "milotic_spk_builder_t == 136B");
    CHECK(sizeof(milotic_spk_build_config_t) == 64, "milotic_spk_build_config_t == 64B");
    CHECK(sizeof(milotic_spk_build_add_t) == 40, "milotic_spk_build_add_t == 40B");
    CHECK(sizeof(milotic_tex_header_t) == 128, "milotic_tex_header_t == 128B");
    CHECK(sizeof(milotic_tex_mip_input_t) == 24, "milotic_tex_mip_input_t == 24B");
    CHECK(sizeof(milotic_tex_encode_opts_t) == 52, "milotic_tex_encode_opts_t == 52B");
    CHECK(sizeof(milotic_tex_encode_req_t) == 64, "milotic_tex_encode_req_t == 64B");
    CHECK(sizeof(milotic_tex_decode_mip_desc_t) == 72, "milotic_tex_decode_mip_desc_t == 72B");
    CHECK(sizeof(milotic_tex_block_desc_t) == 56, "milotic_tex_block_desc_t == 56B");
    CHECK(sizeof(milotic_mex_section_t) == 32, "milotic_mex_section_t == 32B");
    CHECK(sizeof(milotic_mex_build_section_t) == 32, "milotic_mex_build_section_t == 32B");
    CHECK(sizeof(milotic_mex_build_opts_t) == 48, "milotic_mex_build_opts_t == 48B");
    CHECK(sizeof(milotic_mex_build_desc_t) == 48, "milotic_mex_build_desc_t == 48B");
    report_suite("M1. C ABI Struct Sizes & Zero-Collision Linking");
}

static int roundtrip_image_codec(uint32_t codec, uint32_t w, uint32_t h, int with_alpha, int exact_rgba, uint16_t hx, uint16_t hy) {
    size_t rgba_sz = (size_t)w * h * 4u;
    uint8_t *src = (uint8_t *)malloc(rgba_sz);
    if (!src) return 0;
    fill_pattern_rgba(src, w, h, with_alpha);

    uint32_t eflags = with_alpha ? MILOTIC_IMG_ENC_ALPHA : 0u;
    if (codec == MILOTIC_IMG_CODEC_WEBP) eflags |= MILOTIC_IMG_ENC_LOSSLESS;

    size_t bound = milotic_image_encode_bound(codec, w, h, eflags);
    size_t scr_enc = milotic_image_encode_scratch(codec, w, h, MILOTIC_IMG_FMT_RGBA8);
    if (bound == 0) { free(src); return 0; }

    uint8_t *enc = (uint8_t *)malloc(bound);
    uint8_t *scr = scr_enc ? (uint8_t *)malloc(scr_enc) : NULL;
    size_t out_len = 0;

    milotic_image_encode_desc_t ed;
    memset(&ed, 0, sizeof(ed));
    ed.src = src;
    ed.dst = enc;
    ed.dst_capacity = bound;
    ed.scratch = scr;
    ed.scratch_len = scr_enc;
    ed.out_bytes = &out_len;
    ed.width = w;
    ed.height = h;
    ed.src_format = MILOTIC_IMG_FMT_RGBA8;
    ed.quality = 90;
    ed.flags = eflags;
    ed.hotspot_x = hx;
    ed.hotspot_y = hy;

    int32_t rc = milotic_image_encode(codec, &ed);
    free(scr);
    if (rc != MILOTIC_MEDIA_OK || out_len == 0) {
        fprintf(stderr, "  encode codec=%u failed rc=%d len=%zu\n", codec, rc, out_len);
        free(enc); free(src); return 0;
    }

    uint32_t probed = milotic_image_probe(enc, out_len);
    if (codec == MILOTIC_IMG_CODEC_CUR) {
        if (probed != MILOTIC_IMG_CODEC_CUR && probed != MILOTIC_IMG_CODEC_ICO) {
            fprintf(stderr, "  probe CUR got %u\n", probed);
            free(enc); free(src); return 0;
        }
    } else if (codec == MILOTIC_IMG_CODEC_PNM) {
        if (probed != MILOTIC_IMG_CODEC_PNM && probed != MILOTIC_IMG_CODEC_PAM) {
            fprintf(stderr, "  probe PNM got %u\n", probed);
            free(enc); free(src); return 0;
        }
    } else if (probed != codec) {
        fprintf(stderr, "  probe codec=%u got %u\n", codec, probed);
        free(enc); free(src); return 0;
    }

    milotic_image_info_t info;
    rc = milotic_image_decode_header(enc, out_len, &info);
    if (rc != MILOTIC_MEDIA_OK || info.width != w || info.height != h) {
        fprintf(stderr, "  header codec=%u rc=%d (%ux%u)\n", codec, rc, info.width, info.height);
        free(enc); free(src); return 0;
    }
    if (codec == MILOTIC_IMG_CODEC_CUR && (info.hotspot_x != hx || info.hotspot_y != hy)) {
        fprintf(stderr, "  CUR hotspot mismatch: got (%u,%u) want (%u,%u)\n", info.hotspot_x, info.hotspot_y, hx, hy);
        free(enc); free(src); return 0;
    }

    size_t dec_scr_sz = info.scratch_needed > rgba_sz ? (size_t)info.scratch_needed : rgba_sz;
    uint8_t *dec = (uint8_t *)calloc(1, rgba_sz);
    uint8_t *dec_scr = (uint8_t *)malloc(dec_scr_sz);

    /* Decode to RGBA8 */
    milotic_image_decode_desc_t dd;
    memset(&dd, 0, sizeof(dd));
    dd.src = enc;
    dd.src_len = out_len;
    dd.dst = dec;
    dd.dst_capacity = rgba_sz;
    dd.scratch = dec_scr;
    dd.scratch_len = dec_scr_sz;
    dd.info_out = &info;
    dd.desired_format = MILOTIC_IMG_FMT_RGBA8;

    rc = milotic_image_decode(&dd);
    if (rc != MILOTIC_MEDIA_OK) {
        fprintf(stderr, "  decode RGBA8 codec=%u rc=%d\n", codec, rc);
        free(dec_scr); free(dec); free(enc); free(src); return 0;
    }
    if (exact_rgba) {
        if (memcmp(dec, src, rgba_sz) != 0) {
            fprintf(stderr, "  exact RGBA8 mismatch for codec=%u\n", codec);
            free(dec_scr); free(dec); free(enc); free(src); return 0;
        }
    }

    /* Decode to native Milotic premultiplied ARGB8888 (BGRA bytes on LE) */
    dd.desired_format = MILOTIC_IMG_FMT_ARGB8_PREMUL;
    rc = milotic_image_decode(&dd);
    if (rc != MILOTIC_MEDIA_OK || !(info.flags & MILOTIC_IMG_FLAG_PREMUL_ALPHA)) {
        fprintf(stderr, "  decode ARGB8_PREMUL codec=%u rc=%d\n", codec, rc);
        free(dec_scr); free(dec); free(enc); free(src); return 0;
    }
    if (exact_rgba) {
        for (size_t i = 0; i < (size_t)w * h; i++) {
            uint8_t r = src[i * 4 + 0], g = src[i * 4 + 1], b = src[i * 4 + 2], a = src[i * 4 + 3];
            uint8_t eb = ref_mul255(b, a), eg = ref_mul255(g, a), er = ref_mul255(r, a);
            if (dec[i * 4 + 0] != eb || dec[i * 4 + 1] != eg || dec[i * 4 + 2] != er || dec[i * 4 + 3] != a) {
                fprintf(stderr, "  premul ARGB mismatch codec=%u px=%zu\n", codec, i);
                free(dec_scr); free(dec); free(enc); free(src); return 0;
            }
        }
    }

    free(dec_scr);
    free(dec);
    free(enc);
    free(src);
    return 1;
}

static void test_m2_lossless_images(void) {
    CHECK(roundtrip_image_codec(MILOTIC_IMG_CODEC_PNG,  24, 18, 1, 1, 0, 0), "PNG RGBA8 + ARGB8_PREMUL exact");
    CHECK(roundtrip_image_codec(MILOTIC_IMG_CODEC_QOI,  24, 18, 1, 1, 0, 0), "QOI RGBA8 + ARGB8_PREMUL exact");
    CHECK(roundtrip_image_codec(MILOTIC_IMG_CODEC_WEBP, 24, 18, 1, 1, 0, 0), "WebP lossless RGBA8 + ARGB8_PREMUL exact");
    CHECK(roundtrip_image_codec(MILOTIC_IMG_CODEC_BMP,  24, 18, 1, 1, 0, 0), "BMP RGBA8 + ARGB8_PREMUL exact");
    CHECK(roundtrip_image_codec(MILOTIC_IMG_CODEC_TGA,  24, 18, 1, 1, 0, 0), "TGA RGBA8 + ARGB8_PREMUL exact");
    CHECK(roundtrip_image_codec(MILOTIC_IMG_CODEC_PNM,  24, 18, 0, 1, 0, 0), "PNM/PPM RGB+RGBA8 exact");
    CHECK(roundtrip_image_codec(MILOTIC_IMG_CODEC_GIF,  16, 16, 0, 0, 0, 0), "GIF encode + probe + decode");
    CHECK(roundtrip_image_codec(MILOTIC_IMG_CODEC_ICO,  16, 16, 1, 1, 0, 0), "ICO RGBA8 + ARGB8_PREMUL exact");
    CHECK(roundtrip_image_codec(MILOTIC_IMG_CODEC_CUR,  16, 16, 1, 1, 5, 7), "CUR RGBA8 + hotspot (5,7) exact");
    report_suite("M2. Multi-Format Image Round-Trips (PNG, QOI, WebP, BMP, TGA, PNM, GIF, ICO, CUR)");
}

static void test_m3_jpeg(void) {
    uint32_t w = 32, h = 24;
    size_t rgba_sz = (size_t)w * h * 4u;
    uint8_t *src = (uint8_t *)malloc(rgba_sz);
    CHECK(src != NULL, "m3 alloc src");
    /* Smooth gradient for high JPEG fidelity */
    for (uint32_t y = 0; y < h; y++) {
        for (uint32_t x = 0; x < w; x++) {
            size_t o = ((size_t)y * w + x) * 4u;
            src[o + 0] = (uint8_t)(40u + x * 6u);
            src[o + 1] = (uint8_t)(30u + y * 8u);
            src[o + 2] = 180u;
            src[o + 3] = 255u;
        }
    }
    size_t bound = milotic_image_encode_bound(MILOTIC_IMG_CODEC_JPEG, w, h, 0);
    CHECK(bound > 0, "m3 jpeg encode_bound > 0");
    uint8_t *jpg = (uint8_t *)malloc(bound);
    size_t jpg_len = 0;
    milotic_image_encode_desc_t ed;
    memset(&ed, 0, sizeof(ed));
    ed.src = src; ed.dst = jpg; ed.dst_capacity = bound;
    ed.out_bytes = &jpg_len; ed.width = w; ed.height = h;
    ed.src_format = MILOTIC_IMG_FMT_RGBA8; ed.quality = 95;
    CHECK(milotic_image_encode(MILOTIC_IMG_CODEC_JPEG, &ed) == MILOTIC_MEDIA_OK && jpg_len > 100, "m3 jpeg encode");
    CHECK(milotic_image_probe(jpg, jpg_len) == MILOTIC_IMG_CODEC_JPEG, "m3 jpeg probe");

    milotic_image_info_t info;
    CHECK(milotic_image_decode_header(jpg, jpg_len, &info) == MILOTIC_MEDIA_OK && info.width == w && info.height == h, "m3 jpeg header");
    uint8_t *dec = (uint8_t *)calloc(1, rgba_sz);
    uint8_t *scr = (uint8_t *)malloc(info.scratch_needed ? (size_t)info.scratch_needed : 65536u);
    milotic_image_decode_desc_t dd;
    memset(&dd, 0, sizeof(dd));
    dd.src = jpg; dd.src_len = jpg_len; dd.dst = dec; dd.dst_capacity = rgba_sz;
    dd.scratch = scr; dd.scratch_len = info.scratch_needed ? (size_t)info.scratch_needed : 65536u;
    dd.info_out = &info; dd.desired_format = MILOTIC_IMG_FMT_RGBA8;
    CHECK(milotic_image_decode(&dd) == MILOTIC_MEDIA_OK, "m3 jpeg decode");

    /* Check max channel error <= 12 on smooth Q95 gradient */
    int max_err = 0;
    for (size_t i = 0; i < rgba_sz; i++) {
        int d = (int)dec[i] - (int)src[i];
        if (d < 0) d = -d;
        if (d > max_err) max_err = d;
    }
    CHECK(max_err <= 12, "m3 jpeg Q95 max channel error <= 12");
    free(scr); free(dec); free(jpg); free(src);
    report_suite("M3. JPEG Encode, Auto-Probe & Decode Fidelity");
}

static void test_m4_milotic_ui_integration(void) {
    /* 1. Render a real Milotic UI window with padded stride -> encode ARGB8_PREMUL to PNG & QOI */
    size_t ufp = milotic_footprint(NULL);
    void *uarena = malloc(ufp);
    milotic_ctx_t *ui = milotic_init(uarena, ufp, NULL);
    CHECK(ui != NULL, "m4 init milotic");
    CHECK(milotic_load_default_css(ui, NULL) == MILOTIC_OK, "m4 load css");
    static const char *UIML =
        "<window title=\"Media Test\" width=\"160\" height=\"120\">\n"
        "  <box class=\"content-area spaced\">\n"
        "    <button class=\"suggested\">Save PNG</button>\n"
        "    <vector id=\"photo\" width=\"64\" height=\"48\"/>\n"
        "  </box>\n"
        "</window>\n";
    CHECK(milotic_load_uiml(ui, UIML, 0, NULL) == MILOTIC_OK, "m4 load uiml");
    milotic_set_reduce_motion(ui, 1);
    milotic_tick(ui, 160, 120, 1000000000ULL);

    uint32_t w = 160, h = 120, stride = 176; /* padded stride! */
    uint32_t *fb = (uint32_t *)calloc((size_t)stride * h, sizeof(uint32_t));
    uint32_t *fb_copy = (uint32_t *)calloc((size_t)stride * h, sizeof(uint32_t));
    CHECK(milotic_paint(ui, fb, (int32_t)w, (int32_t)h, (int32_t)stride) >= 1, "m4 paint UI");
    memcpy(fb_copy, fb, (size_t)stride * h * sizeof(uint32_t));

    size_t png_bound = milotic_image_encode_bound(MILOTIC_IMG_CODEC_PNG, w, h, 0);
    size_t png_scr_sz = milotic_image_encode_scratch(MILOTIC_IMG_CODEC_PNG, w, h, MILOTIC_IMG_FMT_ARGB8_PREMUL);
    uint8_t *png_buf = (uint8_t *)malloc(png_bound);
    uint8_t *png_scr = (uint8_t *)malloc(png_scr_sz);
    size_t png_len = 0;

    milotic_image_encode_desc_t ed;
    memset(&ed, 0, sizeof(ed));
    ed.src = (const uint8_t *)fb;
    ed.dst = png_buf;
    ed.dst_capacity = png_bound;
    ed.scratch = png_scr;
    ed.scratch_len = png_scr_sz;
    ed.out_bytes = &png_len;
    ed.width = w;
    ed.height = h;
    ed.stride_bytes = stride * 4u;
    ed.src_format = MILOTIC_IMG_FMT_ARGB8_PREMUL;

    CHECK(milotic_image_encode(MILOTIC_IMG_CODEC_PNG, &ed) == MILOTIC_MEDIA_OK && png_len > 64, "m4 encode UI ARGB8_PREMUL -> PNG");
    CHECK(memcmp(fb, fb_copy, (size_t)stride * h * sizeof(uint32_t)) == 0, "m4 const src fb untouched");

    /* Decode PNG back to ARGB8_PREMUL and attach to #photo MediaSlot! */
    milotic_image_info_t pinfo;
    CHECK(milotic_image_decode_header(png_buf, png_len, &pinfo) == MILOTIC_MEDIA_OK && pinfo.width == w && pinfo.height == h, "m4 decode UI PNG header");
    uint32_t *dec_px = (uint32_t *)malloc((size_t)w * h * 4u);
    size_t dscr_sz = pinfo.scratch_needed > 65536u ? (size_t)pinfo.scratch_needed : 65536u;
    uint8_t *dscr = (uint8_t *)malloc(dscr_sz);
    milotic_image_decode_desc_t dd;
    memset(&dd, 0, sizeof(dd));
    dd.src = png_buf; dd.src_len = png_len;
    dd.dst = (uint8_t *)dec_px; dd.dst_capacity = (size_t)w * h * 4u;
    dd.scratch = dscr; dd.scratch_len = dscr_sz;
    dd.info_out = &pinfo; dd.desired_format = MILOTIC_IMG_FMT_ARGB8_PREMUL;
    CHECK(milotic_image_decode(&dd) == MILOTIC_MEDIA_OK, "m4 decode UI PNG -> ARGB8_PREMUL");

#ifdef MILOTIC_BENCH
    struct timespec start, end;
    CHECK(!clock_gettime(CLOCK_MONOTONIC, &start), "start clock");
    for (int i = 0; i < 100; i++) {
        CHECK(milotic_image_encode(MILOTIC_IMG_CODEC_PNG, &ed) == MILOTIC_MEDIA_OK, "benchmark encode");
        dd.src_len = png_len;
        CHECK(milotic_image_decode(&dd) == MILOTIC_MEDIA_OK, "benchmark decode");
    }
    CHECK(!clock_gettime(CLOCK_MONOTONIC, &end), "end clock");
    printf("Media PNG %ux%u: %.1f us/round trip\n", w, h,
           ((end.tv_sec - start.tv_sec) * 1e9 + end.tv_nsec - start.tv_nsec) / 1e5);
#endif
    /* Also verify tight RGB8 decode updates metadata accurately */
    size_t rgb_sz = (size_t)w * h * 3u;
    uint8_t *rgb_px = (uint8_t *)malloc(rgb_sz);
    milotic_image_info_t rinfo;
    dd.dst = rgb_px; dd.dst_capacity = rgb_sz;
    dd.info_out = &rinfo; dd.desired_format = MILOTIC_IMG_FMT_RGB8;
    CHECK(milotic_image_decode(&dd) == MILOTIC_MEDIA_OK, "m4 tight RGB8 PNG decode");
    CHECK(rinfo.pixel_format == MILOTIC_IMG_FMT_RGB8 && rinfo.decoded_bytes == rgb_sz && !(rinfo.flags & MILOTIC_IMG_FLAG_PREMUL_ALPHA),
          "m4 tight RGB8 metadata accurate");
    free(rgb_px);

    /* Verify decoded opaque pixels match original UI framebuffer */
    for (uint32_t y = 0; y < h; y++) {
        for (uint32_t x = 0; x < w; x++) {
            uint32_t orig = fb[y * stride + x];
            if ((orig >> 24) == 0xFFu) {
                CHECK(dec_px[y * w + x] == orig, "m4 PNG UI pixel-exact match");
            }
        }
    }

    int32_t photo_id = milotic_find(ui, "photo", 0);
    CHECK(photo_id >= 0, "m4 find #photo");
    milotic_media_slot_t slot;
    CHECK(milotic_image_to_media_slot(&pinfo, dec_px, photo_id, &slot) == MILOTIC_MEDIA_OK, "m4 image_to_media_slot");
    milotic_set_media_slots(ui, &slot, 1);
    milotic_tick(ui, 160, 120, 1016000000ULL);
    CHECK(milotic_paint(ui, fb, (int32_t)w, (int32_t)h, (int32_t)stride) >= 1, "m4 paint UI with decoded PNG MediaSlot");

    /* 2. Encode CUR with hotspot (3, 9) -> decode -> milotic_image_to_cursor -> register in Milotic */
    uint8_t cur_rgba[16 * 16 * 4];
    fill_pattern_rgba(cur_rgba, 16, 16, 1);
    size_t cur_b = milotic_image_encode_bound(MILOTIC_IMG_CODEC_CUR, 16, 16, MILOTIC_IMG_ENC_ALPHA);
    uint8_t *cur_bytes = (uint8_t *)malloc(cur_b);
    size_t cur_len = 0;
    memset(&ed, 0, sizeof(ed));
    ed.src = cur_rgba; ed.dst = cur_bytes; ed.dst_capacity = cur_b;
    ed.out_bytes = &cur_len; ed.width = 16; ed.height = 16;
    ed.src_format = MILOTIC_IMG_FMT_RGBA8; ed.flags = MILOTIC_IMG_ENC_ALPHA;
    ed.hotspot_x = 3; ed.hotspot_y = 9;
    CHECK(milotic_image_encode(MILOTIC_IMG_CODEC_CUR, &ed) == MILOTIC_MEDIA_OK, "m4 encode CUR");

    uint32_t cur_px[16 * 16];
    milotic_image_info_t cinfo;
    memset(&dd, 0, sizeof(dd));
    dd.src = cur_bytes; dd.src_len = cur_len;
    dd.dst = (uint8_t *)cur_px; dd.dst_capacity = sizeof(cur_px);
    dd.scratch = dscr; dd.scratch_len = dscr_sz;
    dd.info_out = &cinfo; dd.desired_format = MILOTIC_IMG_FMT_ARGB8_PREMUL;
    CHECK(milotic_image_decode(&dd) == MILOTIC_MEDIA_OK, "m4 decode CUR");

    milotic_cursor_image_t cimg, cimg_out;
    CHECK(milotic_image_to_cursor(&cinfo, cur_px, MILOTIC_CURSOR_CUSTOM_BASE + 1u, &cimg) == MILOTIC_MEDIA_OK, "m4 image_to_cursor");
    CHECK(cimg.hot_x == 3 && cimg.hot_y == 9 && cimg.width == 16 && cimg.height == 16, "m4 cursor hotspot preserved");
    CHECK(milotic_register_cursor(ui, MILOTIC_CURSOR_CUSTOM_BASE + 1u, &cimg) == MILOTIC_OK, "m4 register CUR in milotic");
    milotic_set_cursor_override(ui, (int32_t)(MILOTIC_CURSOR_CUSTOM_BASE + 1u));
    CHECK(milotic_cursor_image(ui, &cimg_out) == 1 && cimg_out.hot_x == 3 && cimg_out.hot_y == 9, "m4 query registered CUR");

    free(cur_bytes); free(dscr); free(dec_px); free(png_scr); free(png_buf);
    free(fb_copy); free(fb); free(uarena);
    report_suite("M4. End-to-End Milotic UI Framebuffer PNG, CUR Hardware Cursor & MediaSlot Bridge");
}

static void test_m5_compression(void) {
    size_t css_len = 0;
    const char *css = milotic_default_css(&css_len);
    CHECK(css != NULL && css_len > 4000, "m5 default css available");

    static const uint32_t codecs[6] = {
        MILOTIC_COMP_ZSTD, MILOTIC_COMP_GZIP, MILOTIC_COMP_ZLIB,
        MILOTIC_COMP_LZ4_FRAME, MILOTIC_COMP_LZ4_RAW, MILOTIC_COMP_DEFLATE_RAW
    };

    for (size_t i = 0; i < 6; i++) {
        uint32_t c = codecs[i];
        size_t bound = milotic_compress_bound(c, css_len);
        size_t enc_scr_sz = milotic_compress_scratch(c, 1);
        size_t dec_scr_sz = milotic_compress_scratch(c, 0);
        CHECK(bound >= css_len, "m5 bound >= src_len");

        uint8_t *comp = (uint8_t *)malloc(bound);
        uint8_t *escr = enc_scr_sz ? (uint8_t *)malloc(enc_scr_sz) : NULL;
        size_t comp_len = 0;

        milotic_compress_desc_t cd;
        memset(&cd, 0, sizeof(cd));
        cd.src = (const uint8_t *)css; cd.src_len = css_len;
        cd.dst = comp; cd.dst_capacity = bound;
        cd.scratch = escr; cd.scratch_len = enc_scr_sz;
        cd.out_bytes = &comp_len; cd.codec = c;

        CHECK(milotic_compress(&cd) == MILOTIC_MEDIA_OK && comp_len > 0 && comp_len < css_len, "m5 compress default css shrinks");
        free(escr);

        if (c == MILOTIC_COMP_ZSTD || c == MILOTIC_COMP_GZIP || c == MILOTIC_COMP_ZLIB || c == MILOTIC_COMP_LZ4_FRAME) {
            CHECK(milotic_compress_probe(comp, comp_len) == c, "m5 auto-probe magic matches codec");
        }
        if (c == MILOTIC_COMP_ZSTD || c == MILOTIC_COMP_GZIP || c == MILOTIC_COMP_LZ4_FRAME) {
            uint64_t known_sz = 0;
            CHECK(milotic_decompress_content_size(MILOTIC_COMP_AUTO, comp, comp_len, &known_sz) == 1 && known_sz == css_len,
                  "m5 decompress_content_size exact");
        }

        uint8_t *out = (uint8_t *)calloc(1, css_len + 16u);
        uint8_t *dscr = dec_scr_sz ? (uint8_t *)malloc(dec_scr_sz) : NULL;
        size_t dec_len = 0;

        milotic_compress_desc_t dd;
        memset(&dd, 0, sizeof(dd));
        dd.src = comp; dd.src_len = comp_len;
        dd.dst = out; dd.dst_capacity = css_len + 16u;
        dd.scratch = dscr; dd.scratch_len = dec_scr_sz;
        dd.out_bytes = &dec_len;
        /* Use MILOTIC_COMP_AUTO on framed formats! */
        dd.codec = (c == MILOTIC_COMP_LZ4_RAW || c == MILOTIC_COMP_DEFLATE_RAW) ? c : MILOTIC_COMP_AUTO;

        CHECK(milotic_decompress(&dd) == MILOTIC_MEDIA_OK && dec_len == css_len, "m5 decompress length matches");
        CHECK(memcmp(out, css, css_len) == 0, "m5 decompress bytes bit-identical");

        /* max_ratio bomb guard: ratio=1 must reject high-ratio compressed CSS! */
        dd.src_len = comp_len;
        dd.max_ratio = 1;
        CHECK(milotic_decompress(&dd) == MILOTIC_MEDIA_ERR_BOMB, "m5 max_ratio=1 triggers ERR_BOMB");
        dd.max_ratio = 0;

        /* Truncated stream must fail cleanly (no crash) */
        if (comp_len > 8 && c != MILOTIC_COMP_LZ4_RAW) {
            dd.src_len = comp_len / 2u;
            CHECK(milotic_decompress(&dd) != MILOTIC_MEDIA_OK, "m5 truncated stream rejected");
        } else if (comp_len > 2 && c == MILOTIC_COMP_LZ4_RAW) {
            dd.src_len = comp_len - 1u;
            CHECK(milotic_decompress(&dd) != MILOTIC_MEDIA_OK || dec_len != css_len, "m5 truncated lz4_raw does not produce full output");
        }
        free(dscr); free(out); free(comp);
    }

    report_suite("M5. 6-Codec Compression & Auto-Probing Decompression (Zstd, Gzip, Zlib, LZ4F, LZ4, Deflate)");
}

static void test_m6_spk_archive(void) {
    size_t css_len = 0;
    const char *css = milotic_default_css(&css_len);
    const char *uiml = "<window title=\"From SPK\"><label id=\"msg\">Packed in SPK!</label></window>";
    size_t uiml_len = strlen(uiml);

    size_t out_cap = 256u * 1024u;
    size_t work_cap = 512u * 1024u;
    uint8_t *spk_buf = (uint8_t *)calloc(1, out_cap);
    uint8_t *work_buf = (uint8_t *)calloc(1, work_cap);

    milotic_spk_builder_t builder;
    milotic_spk_build_config_t bcfg;
    memset(&bcfg, 0, sizeof(bcfg));
    bcfg.out_buf = spk_buf;
    bcfg.out_cap = out_cap;
    bcfg.work_buf = work_buf;
    bcfg.work_cap = work_cap;
    bcfg.max_entries = 16;
    bcfg.max_blobs = 16;
    bcfg.max_chunks = 64;
    bcfg.strings_cap = 4096;
    bcfg.flags = MILOTIC_SPK_FLAG_CONTENT_DEDUP | MILOTIC_SPK_FLAG_HAS_TAIL_DIGEST;
    bcfg.chunk_bytes = 262144; /* > 128 KiB to prove zero artificial chunk cap! */
    bcfg.page_shift = 12;
    bcfg.default_codec = MILOTIC_SPK_COMP_ZSTD;

    CHECK(milotic_spk_build_init(&builder, &bcfg) == MILOTIC_MEDIA_OK, "m6 spk_build_init");

    milotic_spk_build_add_t add;
    memset(&add, 0, sizeof(add));
    add.path = "ui/app.uiml"; add.path_len = strlen(add.path);
    add.payload = (const uint8_t *)uiml; add.payload_len = uiml_len;
    add.codec = MILOTIC_SPK_COMP_LZ4;
    CHECK(milotic_spk_build_add(&builder, &add) == MILOTIC_MEDIA_OK, "m6 spk add ui/app.uiml (LZ4)");

    add.path = "styles/system.css"; add.path_len = strlen(add.path);
    add.payload = (const uint8_t *)css; add.payload_len = css_len;
    add.codec = MILOTIC_SPK_COMP_ZSTD;
    CHECK(milotic_spk_build_add(&builder, &add) == MILOTIC_MEDIA_OK, "m6 spk add styles/system.css (Zstd)");

    size_t spk_len = 0;
    CHECK(milotic_spk_build_finish(&builder, &spk_len) == MILOTIC_MEDIA_OK && spk_len > 128 && spk_len < css_len,
          "m6 spk_build_finish compressed < raw css");

    /* Open & verify BLAKE3 tail digest + CRC32C */
    size_t rscr_sz = milotic_spk_scratch(MILOTIC_SPK_COMP_ZSTD, bcfg.chunk_bytes);
    uint8_t *rscr = (uint8_t *)malloc(rscr_sz);
    milotic_spk_archive_t arch;
    milotic_spk_open_desc_t odesc;
    odesc.data = spk_buf;
    odesc.len = spk_len;
    odesc.out_archive = &arch;
    odesc.scratch = rscr;
    odesc.scratch_len = rscr_sz;
    CHECK(milotic_spk_open(&odesc) == MILOTIC_MEDIA_OK, "m6 spk_open verifies BLAKE3 + CRC32C");

    milotic_spk_entry_t ent;
    CHECK(milotic_spk_find(&arch, "styles/system.css", 0, &ent) == MILOTIC_MEDIA_OK && ent.logical_bytes == css_len,
          "m6 spk_find styles/system.css");
    CHECK(milotic_spk_find(&arch, "missing/file.txt", 0, &ent) == MILOTIC_MEDIA_ERR_NOT_FOUND,
          "m6 spk_find missing -> NOT_FOUND");

    uint8_t *read_css = (uint8_t *)calloc(1, css_len);
    milotic_spk_read_desc_t rreq;
    memset(&rreq, 0, sizeof(rreq));
    rreq.dir_idx = ent.dir_idx;
    rreq.offset = 0;
    rreq.dst = read_css;
    rreq.len = css_len;
    rreq.scratch = rscr;
    rreq.scratch_len = rscr_sz;
    CHECK(milotic_spk_read(&arch, &rreq) == MILOTIC_MEDIA_OK, "m6 spk_read Zstd styles/system.css");
    CHECK(memcmp(read_css, css, css_len) == 0, "m6 spk_read styles/system.css bit-identical");

    CHECK(milotic_spk_find(&arch, "ui/app.uiml", 0, &ent) == MILOTIC_MEDIA_OK && ent.logical_bytes == uiml_len,
          "m6 spk_find ui/app.uiml");
    uint8_t *read_uiml = (uint8_t *)calloc(1, uiml_len + 1u);
    rreq.dir_idx = ent.dir_idx; rreq.dst = read_uiml; rreq.len = uiml_len;
    CHECK(milotic_spk_read(&arch, &rreq) == MILOTIC_MEDIA_OK && memcmp(read_uiml, uiml, uiml_len) == 0,
          "m6 spk_read LZ4 ui/app.uiml bit-identical");

    /* Tamper 1 bit in archive payload -> BLAKE3 tail digest MUST reject! */
    spk_buf[spk_len / 2u] ^= 0x01u;
    CHECK(milotic_spk_open(&odesc) == MILOTIC_MEDIA_ERR_CORRUPT, "m6 tampered SPK rejected by BLAKE3");

    free(read_uiml); free(read_css); free(rscr); free(work_buf); free(spk_buf);
    report_suite("M6. Verified SPK Asset Pack Builder, BLAKE3/CRC32C Reader & Tamper Rejection");
}

static void test_m7_adversarial_edge_cases(void) {
    milotic_image_info_t info;
    uint8_t junk[32];
    memset(junk, 0xAA, sizeof(junk));

    CHECK(milotic_image_probe(NULL, 10) == MILOTIC_IMG_CODEC_UNKNOWN, "m7 probe NULL");
    CHECK(milotic_image_probe(junk, 0) == MILOTIC_IMG_CODEC_UNKNOWN, "m7 probe len=0");
    CHECK(milotic_image_decode_header(NULL, 10, &info) == MILOTIC_MEDIA_ERR_INVALID, "m7 header NULL");
    CHECK(milotic_image_decode(NULL) == MILOTIC_MEDIA_ERR_INVALID, "m7 decode NULL");
    CHECK(milotic_image_encode(MILOTIC_IMG_CODEC_PNG, NULL) == MILOTIC_MEDIA_ERR_INVALID, "m7 encode NULL");
    CHECK(milotic_image_encode_bound(MILOTIC_IMG_CODEC_PNG, 0, 10, 0) == 0, "m7 encode_bound w=0");
    CHECK(milotic_image_encode_scratch(MILOTIC_IMG_CODEC_PNG, 0xFFFFFFFFu, 0xFFFFFFFFu, MILOTIC_IMG_FMT_ARGB8_PREMUL) == 0,
          "m7 encode_scratch u32*u32 overflow -> 0");

    /* Undersized stride & unsupported format */
    size_t out_n = 0;
    milotic_image_encode_desc_t ed;
    memset(&ed, 0, sizeof(ed));
    ed.src = junk; ed.dst = junk; ed.dst_capacity = sizeof(junk);
    ed.out_bytes = &out_n; ed.width = 4; ed.height = 4;
    ed.stride_bytes = 8; /* < 4*4 = 16! */
    ed.src_format = MILOTIC_IMG_FMT_RGBA8;
    CHECK(milotic_image_encode(MILOTIC_IMG_CODEC_PNG, &ed) == MILOTIC_MEDIA_ERR_INVALID, "m7 stride < row_bytes rejected");
    ed.stride_bytes = 16; ed.src_format = 999u;
    CHECK(milotic_image_encode(MILOTIC_IMG_CODEC_PNG, &ed) == MILOTIC_MEDIA_ERR_UNSUPPORTED, "m7 unknown src_format rejected");

    /* Compression NULL / corrupt / unsupported guards */
    CHECK(milotic_compress(NULL) == MILOTIC_MEDIA_ERR_INVALID, "m7 compress NULL");
    CHECK(milotic_decompress(NULL) == MILOTIC_MEDIA_ERR_INVALID, "m7 decompress NULL");
    CHECK(milotic_compress_probe(junk, sizeof(junk)) == MILOTIC_COMP_AUTO, "m7 compress_probe junk -> AUTO");
    uint64_t dummy_sz = 0;
    CHECK(milotic_decompress_content_size(99u, junk, sizeof(junk), &dummy_sz) == MILOTIC_MEDIA_ERR_UNSUPPORTED,
          "m7 decompress_content_size unknown codec -> UNSUPPORTED");

    /* Unknown decode flags rejected */
    milotic_image_decode_desc_t bad_dd;
    memset(&bad_dd, 0, sizeof(bad_dd));
    bad_dd.src = junk; bad_dd.src_len = sizeof(junk); bad_dd.dst = junk; bad_dd.dst_capacity = sizeof(junk);
    bad_dd.flags = 0x8000u;
    CHECK(milotic_image_decode(&bad_dd) == MILOTIC_MEDIA_ERR_UNSUPPORTED, "m7 unknown decode flags rejected");

    milotic_compress_desc_t cd;
    memset(&cd, 0, sizeof(cd));
    cd.src = junk; cd.src_len = sizeof(junk); cd.dst = junk; cd.dst_capacity = sizeof(junk);
    cd.out_bytes = &out_n; cd.codec = MILOTIC_COMP_AUTO;
    CHECK(milotic_decompress(&cd) == MILOTIC_MEDIA_ERR_UNSUPPORTED, "m7 decompress unknown magic -> UNSUPPORTED");

    /* SPK NULL / corrupt guards */
    CHECK(milotic_spk_open(NULL) == MILOTIC_MEDIA_ERR_INVALID, "m7 spk_open NULL");
    milotic_spk_archive_t arch;
    milotic_spk_open_desc_t od = { junk, sizeof(junk), &arch, NULL, 0 };
    CHECK(milotic_spk_open(&od) != MILOTIC_MEDIA_OK, "m7 spk_open junk rejected");

    report_suite("M7. Adversarial Edge Cases (NULL, Overflow, Corrupt, Undersized Stride/Scratch)");
}

static void test_m8_tex1_and_mex1(void) {
    /* 1. Encode 16x16 RGBA8 -> BC7 blocks & BC1 blocks -> decode back */
    uint32_t w = 16, h = 16;
    uint8_t rgba[16 * 16 * 4];
    fill_pattern_rgba(rgba, w, h, 1);

    uint8_t bc7_blocks[4 * 4 * 16]; /* 16 blocks * 16B = 256B */
    size_t blk_bytes = 0;
    milotic_tex_block_desc_t bd;
    memset(&bd, 0, sizeof(bd));
    bd.src = rgba; bd.src_len = sizeof(rgba);
    bd.dst = bc7_blocks; bd.dst_capacity = sizeof(bc7_blocks);
    bd.out_bytes = &blk_bytes;
    bd.width = w; bd.height = h; bd.fmt = MILOTIC_TEX_FMT_BC7;
    CHECK(milotic_tex_encode_blocks(&bd) == MILOTIC_MEDIA_OK && blk_bytes == sizeof(bc7_blocks), "m8 encode BC7 blocks");

    /* 2. Pack BC7 blocks into Zstd-compressed TEX1 container with BLAKE3 digest */
    milotic_tex_encode_opts_t topts;
    memset(&topts, 0, sizeof(topts));
    topts.pixel_format = MILOTIC_TEX_FMT_BC7;
    topts.dimension = 1; /* 2D */
    topts.color_space = 1; /* sRGB */
    topts.mip_count = 1;
    topts.page_shift = 12;
    topts.width = w;
    topts.height = h;
    topts.depth_or_layers = 1;

    milotic_tex_mip_input_t mip0;
    memset(&mip0, 0, sizeof(mip0));
    mip0.data = bc7_blocks;
    mip0.len = blk_bytes;
    mip0.compression = MILOTIC_TEX_COMP_ZSTD;

    uint8_t *tex_buf = (uint8_t *)calloc(1, 65536u);
    uint8_t *b3_scr = (uint8_t *)malloc(4096u);
    uint8_t *comp_scr = (uint8_t *)malloc(262144u);
    size_t tex_len = 0;

    milotic_tex_encode_req_t treq;
    memset(&treq, 0, sizeof(treq));
    treq.opts = &topts; treq.mips = &mip0;
    treq.dst = tex_buf; treq.dst_cap = 65536u;
    treq.b3_scratch = b3_scr;
    treq.comp_scratch = comp_scr; treq.comp_cap = 262144u;
    treq.out_bytes = &tex_len;
    CHECK(milotic_tex_encode(&treq) == MILOTIC_MEDIA_OK && tex_len >= 128u, "m8 tex_encode BC7+Zstd TEX1");

    milotic_tex_header_t thdr;
    CHECK(milotic_tex_open(tex_buf, tex_len, &thdr) == MILOTIC_MEDIA_OK && thdr.width == w && thdr.height == h && thdr.pixel_format == MILOTIC_TEX_FMT_BC7,
          "m8 tex_open header");
    CHECK(milotic_tex_validate(tex_buf, tex_len, b3_scr) == MILOTIC_MEDIA_OK, "m8 tex_validate BLAKE3");

    /* 3. Auto-probe & decode TEX1 via unified milotic_image_* (BOTH raw blocks AND RGBA8/ARGB8_PREMUL!) */
    CHECK(milotic_image_probe(tex_buf, tex_len) == MILOTIC_IMG_CODEC_TEX1, "m8 image_probe detects TEX1");
    milotic_image_info_t tinfo;
    CHECK(milotic_image_decode_header(tex_buf, tex_len, &tinfo) == MILOTIC_MEDIA_OK && tinfo.codec == MILOTIC_IMG_CODEC_TEX1,
          "m8 image_decode_header TEX1");

    uint8_t kept_blocks[256];
    milotic_image_decode_desc_t dd;
    memset(&dd, 0, sizeof(dd));
    dd.src = tex_buf; dd.src_len = tex_len;
    dd.dst = kept_blocks; dd.dst_capacity = sizeof(kept_blocks);
    dd.scratch = comp_scr; dd.scratch_len = 262144u;
    dd.info_out = &tinfo;
    dd.flags = MILOTIC_IMG_DEC_KEEP_BLOCKS;
    CHECK(milotic_image_decode(&dd) == MILOTIC_MEDIA_OK && memcmp(kept_blocks, bc7_blocks, sizeof(bc7_blocks)) == 0,
          "m8 image_decode TEX1 KEEP_BLOCKS exact");

    uint8_t dec_argb[16 * 16 * 4];
    dd.dst = dec_argb; dd.dst_capacity = sizeof(dec_argb);
    dd.desired_format = MILOTIC_IMG_FMT_ARGB8_PREMUL;
    dd.flags = 0;
    CHECK(milotic_image_decode(&dd) == MILOTIC_MEDIA_OK && (tinfo.flags & MILOTIC_IMG_FLAG_PREMUL_ALPHA),
          "m8 image_decode TEX1 BC7 -> ARGB8_PREMUL");

    /* Direct mip decode + undersized zstd_scratch_len rejection (P1 regression) */
    uint8_t mip_out[256];
    size_t mip_bytes = 0;
    milotic_tex_decode_mip_desc_t md;
    memset(&md, 0, sizeof(md));
    md.data = tex_buf; md.len = tex_len;
    md.dst = mip_out; md.dst_capacity = sizeof(mip_out);
    md.zstd_scratch = comp_scr; md.zstd_scratch_len = 1024u; md.out_bytes = &mip_bytes;
    CHECK(milotic_tex_decode_mip(&md) == MILOTIC_MEDIA_ERR_BUFFER, "m8 undersized zstd_scratch_len rejected");
    md.zstd_scratch_len = 262144u;
    CHECK(milotic_tex_decode_mip(&md) == MILOTIC_MEDIA_OK && mip_bytes == sizeof(bc7_blocks) &&
          memcmp(mip_out, bc7_blocks, sizeof(bc7_blocks)) == 0, "m8 tex_decode_mip exact");

    /* Pre-multiplied RGBA8 TEX1 must NOT be double-premultiplied on decode to ARGB8_PREMUL (P1 regression) */
    uint8_t pm_rgba[4 * 4 * 4];
    for (int i = 0; i < 16; i++) {
        pm_rgba[i * 4 + 0] = 100; pm_rgba[i * 4 + 1] = 60; pm_rgba[i * 4 + 2] = 20; pm_rgba[i * 4 + 3] = 128;
    }
    milotic_tex_encode_opts_t pm_opts;
    memset(&pm_opts, 0, sizeof(pm_opts));
    pm_opts.pixel_format = MILOTIC_TEX_FMT_RGBA8;
    pm_opts.dimension = 1; pm_opts.color_space = 1; pm_opts.mip_count = 1;
    pm_opts.page_shift = 12; pm_opts.flags = 1u; /* TEX_F_PREMULTIPLIED_ALPHA */
    pm_opts.width = 4; pm_opts.height = 4; pm_opts.depth_or_layers = 1;
    milotic_tex_mip_input_t pm_mip = { pm_rgba, sizeof(pm_rgba), MILOTIC_TEX_COMP_NONE, {0} };
    size_t pm_tex_len = 0;
    milotic_tex_encode_req_t pm_req;
    memset(&pm_req, 0, sizeof(pm_req));
    pm_req.opts = &pm_opts; pm_req.mips = &pm_mip;
    pm_req.dst = tex_buf; pm_req.dst_cap = 65536u;
    pm_req.b3_scratch = b3_scr; pm_req.out_bytes = &pm_tex_len;
    CHECK(milotic_tex_encode(&pm_req) == MILOTIC_MEDIA_OK, "m8 encode premul RGBA8 TEX1");
    uint8_t pm_out[4 * 4 * 4];
    memset(&dd, 0, sizeof(dd));
    dd.src = tex_buf; dd.src_len = pm_tex_len;
    dd.dst = pm_out; dd.dst_capacity = sizeof(pm_out);
    dd.scratch = comp_scr; dd.scratch_len = 262144u;
    dd.info_out = &tinfo; dd.desired_format = MILOTIC_IMG_FMT_ARGB8_PREMUL;
    CHECK(milotic_image_decode(&dd) == MILOTIC_MEDIA_OK, "m8 decode premul TEX1 -> ARGB8_PREMUL");
    CHECK(pm_out[0] == 20 && pm_out[1] == 60 && pm_out[2] == 100 && pm_out[3] == 128,
          "m8 premul TEX1 NOT double-premultiplied");

    /* 4. Build, validate, query & tamper-check a MEX1 3D asset container */
    uint8_t mats_hdr[64];
    memset(mats_hdr, 0, sizeof(mats_hdr));
    /* Spec-compliant MexMatSectionHeader: magic="MATS" (0x5354414D), ver=1, flags=1 (STANDALONE_LIB), offs=64 */
    mats_hdr[0] = 'M'; mats_hdr[1] = 'A'; mats_hdr[2] = 'T'; mats_hdr[3] = 'S';
    mats_hdr[4] = 1; mats_hdr[6] = 1;
    mats_hdr[24] = 64; mats_hdr[32] = 64; mats_hdr[40] = 64; mats_hdr[48] = 64; mats_hdr[56] = 64;

    milotic_mex_build_opts_t mopts;
    memset(&mopts, 0, sizeof(mopts));
    mopts.kind = MILOTIC_MEX_KIND_MAT;
    mopts.page_shift = 12;
    mopts.material_count = 0;

    milotic_mex_build_section_t msec;
    memset(&msec, 0, sizeof(msec));
    msec.kind = MILOTIC_MEX_SEC_MATS;
    msec.data = mats_hdr;
    msec.byte_len = sizeof(mats_hdr);
    msec.elem_count = 1;
    msec.elem_stride = 64;

    uint8_t *mex_buf = (uint8_t *)calloc(1, 32768u);
    size_t mex_len = 0;
    milotic_mex_build_desc_t mbd;
    memset(&mbd, 0, sizeof(mbd));
    mbd.opts = &mopts; mbd.sections = &msec; mbd.section_count = 1;
    mbd.out_buf = mex_buf; mbd.out_cap = 32768u; mbd.out_bytes = &mex_len;
    CHECK(milotic_mex_build(&mbd) == MILOTIC_MEDIA_OK && mex_len >= 128u, "m8 mex_build MEX1");
    CHECK(milotic_mex_validate(mex_buf, mex_len, b3_scr, 4096u) == MILOTIC_MEDIA_OK, "m8 mex_validate BLAKE3+CRC32C");

    milotic_mex_section_t found_sec;
    CHECK(milotic_mex_find_section(mex_buf, mex_len, MILOTIC_MEX_SEC_MATS, &found_sec) == MILOTIC_MEDIA_OK &&
          found_sec.byte_len == sizeof(mats_hdr) && found_sec.elem_count == 1, "m8 mex_find_section MATS");
    CHECK(milotic_mex_find_section(mex_buf, mex_len, MILOTIC_MEX_SEC_SKEL, &found_sec) != MILOTIC_MEDIA_OK,
          "m8 mex_find_section missing -> error");

    /* Tamper 1 bit in MEX payload -> BLAKE3 validation MUST reject! */
    mex_buf[found_sec.byte_off] ^= 0x80u;
    CHECK(milotic_mex_validate(mex_buf, mex_len, b3_scr, 4096u) == MILOTIC_MEDIA_ERR_CORRUPT,
          "m8 tampered MEX1 rejected by BLAKE3");

    /* 5. Freestanding image scaling (std/image/scale.asm: box downscale & bilinear upscale) */
    uint8_t sc_src[8 * 8 * 4];
    for (int i = 0; i < 64; i++) {
        sc_src[i * 4 + 0] = 200; sc_src[i * 4 + 1] = 100; sc_src[i * 4 + 2] = 50; sc_src[i * 4 + 3] = 255;
    }
    uint8_t sc_down[4 * 4 * 4];
    uint8_t sc_up[16 * 16 * 4];
    milotic_image_scale_desc_t sd;
    memset(&sd, 0, sizeof(sd));
    sd.src = sc_src; sd.dst = sc_down;
    sd.src_w = 8; sd.src_h = 8; sd.dst_w = 4; sd.dst_h = 4;
    CHECK(milotic_image_scale(MILOTIC_SCALE_BOX, &sd) == MILOTIC_MEDIA_OK, "m8 box downscale 8x8 -> 4x4");
    CHECK(sc_down[0] == 200 && sc_down[1] == 100 && sc_down[2] == 50 && sc_down[3] == 255, "m8 box downscale exact constant");

    sd.src = sc_down; sd.dst = sc_up;
    sd.src_w = 4; sd.src_h = 4; sd.dst_w = 16; sd.dst_h = 16;
    CHECK(milotic_image_scale(MILOTIC_SCALE_BILINEAR, &sd) == MILOTIC_MEDIA_OK, "m8 bilinear upscale 4x4 -> 16x16");
    CHECK(sc_up[0] == 200 && sc_up[1] == 100 && sc_up[2] == 50 && sc_up[3] == 255, "m8 bilinear upscale exact constant");
    CHECK(milotic_image_scale(MILOTIC_SCALE_AUTO, &sd) == MILOTIC_MEDIA_OK, "m8 auto resample 4x4 -> 16x16");
    CHECK(milotic_image_scale(99u, &sd) == MILOTIC_MEDIA_ERR_UNSUPPORTED, "m8 unknown scale mode rejected");

    /* 6. Corphish SPK scratch sizing check (chunk-scaled via std/storage/spk.asm::spk_read_scratch_bytes) */
    CHECK(milotic_spk_scratch(MILOTIC_SPK_COMP_CORPHISH, 65536u) == 65536u + 163840u, "m8 spk corphish 64K scratch");
    CHECK(milotic_spk_scratch(MILOTIC_SPK_COMP_CORPHISH, 131072u) == 131072u + 294912u, "m8 spk corphish 128K scratch");
    CHECK(milotic_spk_scratch(MILOTIC_SPK_COMP_CORPHISH, 262144u) == 262144u + 557056u, "m8 spk corphish 256K scratch");

    free(mex_buf); free(comp_scr); free(b3_scr); free(tex_buf);
    report_suite("M8. Sapphire TEX1 (BC7+Zstd+BLAKE3), GPU Block Codecs, Image Scale & MEX1 3D Asset Container");
}

int main(void) {
    test_m1_abi_sizes();
    test_m2_lossless_images();
    test_m3_jpeg();
    test_m4_milotic_ui_integration();
    test_m5_compression();
    test_m6_spk_archive();
    test_m7_adversarial_edge_cases();
    test_m8_tex1_and_mex1();
    printf("[MILOTIC-MEDIA-TEST] Summary: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
