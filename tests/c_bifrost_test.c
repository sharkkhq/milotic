/* ============================================================================
 * tests/c_bifrost_test.c — Standalone C Verification Suite for Milotic + Bifrost Ergo
 *
 * Links BOTH `libmilotic.a` and `libmilotic_bifrost.a` together to prove:
 *   B1. Zero symbol collisions & zero-malloc footprint/init/close
 *   B2. Bifrost CPU SIMD rendering of full Milotic UIML + CSS scene (rounded boxes,
 *       gradients, borders, shadows, scissor clips, <viewport-3d>)
 *   B3. Hardware GPU auto-probe & live AMD RDNA2 rendering parity (when GPU present)
 * ============================================================================ */

#define _POSIX_C_SOURCE 200809L
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "milotic.h"
#include "milotic_bifrost.h"

static int g_pass = 0, g_fail = 0;

#define CHECK(cond, msg) do { \
    if (!(cond)) { fprintf(stderr, "  [FAIL] %s (line %d)\n", (msg), __LINE__); g_fail++; return; } \
} while (0)

static const char *TEST_UIML =
    "<window title=\"Milotic Bifrost C Test\" width=\"640\" height=\"400\">\n"
    "  <header-bar>\n"
    "    <mode-buttons slot=\"center\" items=\"Design|GPU|About\"/>\n"
    "    <button slot=\"end\" class=\"suggested\">Apply</button>\n"
    "  </header-bar>\n"
    "  <box class=\"content-area spaced\">\n"
    "    <box class=\"card spaced\">\n"
    "      <box class=\"row spaced\">\n"
    "        <button class=\"suggested\">Primary</button>\n"
    "        <switch checked=\"true\"/>\n"
    "        <slider min=\"0\" max=\"100\" value=\"65\"/>\n"
    "      </box>\n"
    "      <progress-bar value=\"720\"/>\n"
    "    </box>\n"
    "    <viewport-3d id=\"vp\" width=\"240\" height=\"120\"/>\n"
    "  </box>\n"
    "</window>\n";

static int px_near(uint32_t px, uint32_t r, uint32_t g, uint32_t b, int tol) {
    int pr = (int)((px >> 16) & 0xFFu);
    int pg = (int)((px >> 8) & 0xFFu);
    int pb = (int)(px & 0xFFu);
    return abs(pr - (int)r) <= tol && abs(pg - (int)g) <= tol && abs(pb - (int)b) <= tol;
}

static int render_q(milotic_bifrost_t *bf, const milotic_quad_instance_t *quads, uint32_t count,
                    uint32_t w, uint32_t h, uint32_t clear, uint32_t *fb) {
    milotic_bifrost_render_desc_t d;
    memset(&d, 0, sizeof(d));
    d.quads = quads;
    d.count = count;
    d.vp_w = w;
    d.vp_h = h;
    d.clear_bgra = clear;
    d.out_bgra = fb;
    return milotic_bifrost_render(bf, &d);
}

static int upload_tex(milotic_bifrost_t *bf, uint32_t tex_id, const void *data,
                      uint32_t w, uint32_t h, uint32_t stride, uint32_t fmt, uint64_t bytes) {
    milotic_bifrost_tex_desc_t d;
    memset(&d, 0, sizeof(d));
    d.tex_id = tex_id;
    d.width = w;
    d.height = h;
    d.stride_bytes = stride;
    d.fmt = fmt;
    d.data = data;
    d.data_bytes = bytes;
    return milotic_bifrost_upload_texture(bf, &d);
}

static milotic_quad_instance_t make_quad(uint32_t kind) {
    milotic_quad_instance_t q;
    memset(&q, 0, sizeof(q));
    q.kind = kind;
    q.color_argb = 0xFFFFFFFFu;
    return q;
}

static void run_backend_test(milotic_ctx_t *ui, const milotic_quad_instance_t *quads, uint32_t qcount, uint32_t prefer_gpu, const char *label) {
    (void)ui;
    size_t bfp = milotic_bifrost_footprint();
    CHECK(bfp >= 65536, "bifrost footprint sane");
    void *barena = malloc(bfp);
    CHECK(barena != NULL, "alloc bifrost arena");

    /* Null / undersized arena must fail cleanly */
    CHECK(milotic_bifrost_init(NULL, bfp, prefer_gpu) == NULL, "null arena rejected");
    CHECK(milotic_bifrost_init(barena, 64, prefer_gpu) == NULL, "small arena rejected");

    milotic_bifrost_t *bf = milotic_bifrost_init(barena, bfp, prefer_gpu);
    CHECK(bf != NULL, "bifrost init succeeded");
    uint32_t bk = milotic_bifrost_backend(bf);
    CHECK(bk == MILOTIC_BIFROST_BACKEND_CPU || bk == MILOTIC_BIFROST_BACKEND_AMD, "valid backend kind");

    uint32_t *fb = (uint32_t *)calloc(640u * 400u, sizeof(uint32_t));
    CHECK(fb != NULL, "alloc fb");

    milotic_bifrost_render_desc_t rdesc;
    memset(&rdesc, 0, sizeof(rdesc));
    rdesc.quads = quads;
    rdesc.count = qcount;
    rdesc.vp_w = 640;
    rdesc.vp_h = 400;
    rdesc.clear_bgra = 0xFF102030u;
    rdesc.out_bgra = fb;

    CHECK(milotic_bifrost_render(bf, &rdesc) == 0, "bifrost render succeeded");

#ifdef MILOTIC_BENCH
    struct timespec start, end;
    CHECK(!clock_gettime(CLOCK_MONOTONIC, &start), "start clock");
    for (int i = 0; i < 100; i++)
        CHECK(milotic_bifrost_render(bf, &rdesc) == 0, "benchmark render");
    CHECK(!clock_gettime(CLOCK_MONOTONIC, &end), "end clock");
    printf("Bifrost %s 640x400 (%u quads, including readback): %.1f us/frame\n",
           bk == MILOTIC_BIFROST_BACKEND_AMD ? "AMD" : "CPU", qcount,
           ((end.tv_sec - start.tv_sec) * 1e9 + end.tv_nsec - start.tv_nsec) / 1e5);
#endif
    uint32_t drawn = 0, skipped = 0, vp3d = 0;
    milotic_bifrost_last_stats(bf, &drawn, &skipped, &vp3d);
    CHECK(drawn >= 15, "drew >= 15 UI quads");
    CHECK(skipped == 0, "zero skipped quads");
    CHECK(vp3d == 1, "<viewport-3d> captured");

    /* Verify light window background rendered (not clear color) */
    uint32_t bg = fb[360u * 640u + 320u];
    uint32_t r = (bg >> 16) & 0xFFu, g = (bg >> 8) & 0xFFu, b = bg & 0xFFu;
    CHECK(r > 180 && g > 180 && b > 180, "window background rendered");

    /* Verify Aqua Blue suggested button pixels present */
    uint32_t blue_px = 0;
    for (size_t i = 0; i < 640u * 400u; i++) {
        uint32_t pr = (fb[i] >> 16) & 0xFFu;
        uint32_t pb = fb[i] & 0xFFu;
        if (pb > 150 && pb > pr + 50) blue_px++;
    }
    CHECK(blue_px >= 500, "blue suggested buttons rendered");

    /* B3: Regression tests for clamped pill radius (r=255 on 60x20 pill) & long 500px QUAD_LINE */
    milotic_quad_instance_t edge_quads[2];
    memset(edge_quads, 0, sizeof(edge_quads));
    edge_quads[0].kind = MILOTIC_QUAD_ROUNDED_BOX;
    edge_quads[0].dst_x = 10; edge_quads[0].dst_y = 10;
    edge_quads[0].dst_w = 60; edge_quads[0].dst_h = 20;
    edge_quads[0].color_argb = 0xFFFF0000u; /* solid red */
    edge_quads[0].color2_argb = 0xFFFF0000u;
    edge_quads[0].radius_px = 0xFFFFFFFFu;  /* r=255 on all 4 corners -> must clamp to 10! */

    edge_quads[1].kind = MILOTIC_QUAD_LINE;
    edge_quads[1].dst_x = 10; edge_quads[1].dst_y = 60;
    edge_quads[1].dst_w = 500; edge_quads[1].dst_h = 0; /* 500px horizontal line */
    edge_quads[1].blur_px = 4;                         /* 4px thick */
    edge_quads[1].color_argb = 0xFF00FF00u;            /* solid green */

    rdesc.quads = edge_quads;
    rdesc.count = 2;
    rdesc.clear_bgra = 0xFF000000u;
    CHECK(milotic_bifrost_render(bf, &rdesc) == 0, "edge-case pill+line render");

    /* Center of 60x20 pill (40, 20) MUST be solid red (no hole from unclamped r=255!) */
    uint32_t pill_mid = fb[20u * 640u + 40u];
    CHECK(((pill_mid >> 16) & 0xFFu) > 240 && (pill_mid & 0xFFu) < 15, "pill center solid red (clamped r=255)");
    /* Corner outside capsule (10, 10) MUST be black background */
    uint32_t pill_corner = fb[10u * 640u + 10u];
    CHECK(((pill_corner >> 16) & 0xFFu) < 15, "pill corner clipped outside capsule");
    /* Midpoint of 500px line (260, 60) and 1px below (260, 61) MUST be green (accurate thickness!) */
    uint32_t ln_mid = fb[60u * 640u + 260u];
    uint32_t ln_off = fb[61u * 640u + 260u];
    CHECK(((ln_mid >> 8) & 0xFFu) > 240 && ((ln_off >> 8) & 0xFFu) > 240, "500px line full 4px thickness");

    milotic_bifrost_close(bf);
    free(fb);
    free(barena);
    printf("[PASS] %s (backend=%s, quads=%u, blue_px=%u)\n",
           label, (bk == MILOTIC_BIFROST_BACKEND_AMD) ? "AMD-RDNA2-GPU" : "CPU-SIMD", drawn, blue_px);
    g_pass++;
}

static void run_texture_abi_tests(uint32_t prefer_gpu, const char *label) {
    size_t bfp = milotic_bifrost_footprint();
    void *barena = malloc(bfp);
    CHECK(barena != NULL, "alloc texture-test arena");
    milotic_bifrost_t *bf = milotic_bifrost_init(barena, bfp, prefer_gpu);
    CHECK(bf != NULL, "init texture-test session");
    uint32_t bk = milotic_bifrost_backend(bf);
    uint32_t *fb = (uint32_t *)calloc(256u * 256u, sizeof(uint32_t));
    CHECK(fb != NULL, "alloc texture fb");

    milotic_quad_instance_t q;
    uint32_t drawn = 0, skipped = 0, vp3d = 0;

    /* ---- 1. Uploaded BGRA8 texture with QUAD_TEXTURED (default full 0..1 UV) ---- */
    uint8_t bgra[4 * 4 * 4];
    for (size_t i = 0; i < sizeof(bgra); i += 4) {
        bgra[i + 0] = 0x10; /* B */
        bgra[i + 1] = 0x20; /* G */
        bgra[i + 2] = 0xC0; /* R */
        bgra[i + 3] = 0xFF; /* A */
    }
    CHECK(upload_tex(bf, 10, bgra, 4, 4, 16, MILOTIC_BIFROST_FMT_BGRA8, sizeof(bgra)) == 0,
          "upload BGRA8 texture");
    q = make_quad(MILOTIC_QUAD_TEXTURED);
    q.dst_w = 64; q.dst_h = 64; q.tex_id = 10;
    CHECK(render_q(bf, &q, 1, 256, 256, 0xFF000000u, fb) == 0, "render BGRA8 sprite");
    CHECK(px_near(fb[32u * 256u + 32u], 0xC0, 0x20, 0x10, 3), "BGRA8 sprite color matches");

    /* ---- 2. Uploaded RGBA8 texture with padded stride ---- */
    uint8_t rgba_pad[4 * 32];
    memset(rgba_pad, 0xEE, sizeof(rgba_pad));
    for (uint32_t y = 0; y < 4; y++) {
        for (uint32_t x = 0; x < 4; x++) {
            uint8_t *p = &rgba_pad[y * 32u + x * 4u];
            p[0] = 0xD0; p[1] = 0x40; p[2] = 0x08; p[3] = 0xFF;
        }
    }
    CHECK(upload_tex(bf, 11, rgba_pad, 4, 4, 32, MILOTIC_BIFROST_FMT_RGBA8, sizeof(rgba_pad)) == 0,
          "upload RGBA8 stride texture");
    q = make_quad(MILOTIC_QUAD_TEXTURED);
    q.dst_x = 64; q.dst_w = 64; q.dst_h = 64; q.tex_id = 11;
    CHECK(render_q(bf, &q, 1, 256, 256, 0xFF000000u, fb) == 0, "render RGBA8 sprite");
    CHECK(px_near(fb[32u * 256u + 96u], 0xD0, 0x40, 0x08, 3), "RGBA8 strided sprite color matches");

    /* ---- 3. Normalized UV sub-rect mapping on a 2x2 texture ---- */
    const uint8_t uvtex[16] = {
        255, 0, 0, 255,    0, 255, 0, 255,
        0, 0, 255, 255,    255, 255, 0, 255
    };
    CHECK(upload_tex(bf, 13, uvtex, 2, 2, 8, MILOTIC_BIFROST_FMT_RGBA8, sizeof(uvtex)) == 0,
          "upload 2x2 UV texture");
    q = make_quad(MILOTIC_QUAD_TEXTURED);
    q.dst_w = 64; q.dst_h = 64; q.tex_id = 13;
    q.uv_x0 = 0; q.uv_y0 = 0; q.uv_x1 = 32768; q.uv_y1 = 32768;
    CHECK(render_q(bf, &q, 1, 256, 256, 0xFF000000u, fb) == 0, "render UV subrect TL");
    CHECK(px_near(fb[32u * 256u + 32u], 255, 0, 0, 3), "UV subrect TL samples red");
    q.uv_x0 = 32768; q.uv_y0 = 0; q.uv_x1 = 65535; q.uv_y1 = 32768;
    CHECK(render_q(bf, &q, 1, 256, 256, 0xFF000000u, fb) == 0, "render UV subrect TR");
    CHECK(px_near(fb[32u * 256u + 32u], 0, 255, 0, 3), "UV subrect TR samples green");

    /* ---- 4. R8 texture upload (alpha-mask format) ---- */
    uint8_t r8tex[4 * 4];
    memset(r8tex, 200, sizeof(r8tex));
    CHECK(upload_tex(bf, 12, r8tex, 4, 4, 4, MILOTIC_BIFROST_FMT_R8, sizeof(r8tex)) == 0,
          "upload R8 texture");

    /* ---- 5. QUAD_NINE_SLICE with real uploaded texture and insets ---- */
    uint8_t ns_tex[16 * 16 * 4];
    for (uint32_t y = 0; y < 16; y++) {
        for (uint32_t x = 0; x < 16; x++) {
            uint8_t *p = &ns_tex[(y * 16u + x) * 4u];
            int center = (x >= 4 && x < 12 && y >= 4 && y < 12);
            p[0] = center ? 0x00 : 0xFF; /* R */
            p[1] = center ? 0xFF : 0x00; /* G */
            p[2] = 0x00;
            p[3] = 0xFF;
        }
    }
    CHECK(upload_tex(bf, 20, ns_tex, 16, 16, 64, MILOTIC_BIFROST_FMT_RGBA8, sizeof(ns_tex)) == 0,
          "upload 16x16 nine-slice texture");
    q = make_quad(MILOTIC_QUAD_NINE_SLICE);
    q.dst_w = 128; q.dst_h = 128; q.tex_id = 20;
    q.uv_x0 = 4; q.uv_y0 = 4; q.uv_x1 = 4; q.uv_y1 = 4;
    q.flags = 0; /* nearest */
    CHECK(render_q(bf, &q, 1, 256, 256, 0xFF000000u, fb) == 0, "render QUAD_NINE_SLICE");
    CHECK(px_near(fb[64u * 256u + 64u], 0, 255, 0, 4), "nine-slice center samples inner region");
    CHECK(px_near(fb[2u * 256u + 2u], 255, 0, 0, 4), "nine-slice corner samples border region");
    /* Oversized insets must clamp cleanly without divide/UV inversion */
    q.uv_x0 = 30; q.uv_y0 = 30; q.uv_x1 = 30; q.uv_y1 = 30;
    CHECK(render_q(bf, &q, 1, 256, 256, 0xFF000000u, fb) == 0, "nine-slice oversized insets clamped");

    /* ---- 6. Texture replacement & free_texture ---- */
    uint8_t bgra_y[4 * 4 * 4];
    for (size_t i = 0; i < sizeof(bgra_y); i += 4) {
        bgra_y[i + 0] = 0x00; bgra_y[i + 1] = 0xE0; bgra_y[i + 2] = 0xFF; bgra_y[i + 3] = 0xFF;
    }
    CHECK(upload_tex(bf, 10, bgra_y, 4, 4, 16, MILOTIC_BIFROST_FMT_BGRA8, sizeof(bgra_y)) == 0,
          "re-upload replace texture id 10");
    q = make_quad(MILOTIC_QUAD_TEXTURED);
    q.dst_w = 64; q.dst_h = 64; q.tex_id = 10;
    CHECK(render_q(bf, &q, 1, 256, 256, 0xFF000000u, fb) == 0, "render replaced texture");
    CHECK(px_near(fb[32u * 256u + 32u], 0xFF, 0xE0, 0x00, 3), "replaced texture color matches");
    CHECK(milotic_bifrost_free_texture(bf, 10) == 0, "free texture id 10");
    CHECK(milotic_bifrost_free_texture(bf, 10) != 0, "free already-freed texture rejected");
    q.color_argb = 0xFFFF00FFu; /* magenta fallback tint */
    CHECK(render_q(bf, &q, 1, 256, 256, 0xFF000000u, fb) == 0, "render after free falls back");
    CHECK(px_near(fb[32u * 256u + 32u], 0xFF, 0x00, 0xFF, 3), "freed texture uses tinted fallback");

    /* ---- 7. BC1 block-compressed upload & render ---- */
    const uint8_t bc1_red[8] = { 0x00, 0xF8, 0xE0, 0x07, 0x00, 0x00, 0x00, 0x00 };
    CHECK(upload_tex(bf, 14, bc1_red, 4, 4, 8, MILOTIC_BIFROST_FMT_BC1, sizeof(bc1_red)) == 0,
          "upload BC1 4x4 texture");
    q = make_quad(MILOTIC_QUAD_TEXTURED);
    q.dst_w = 64; q.dst_h = 64; q.tex_id = 14;
    CHECK(render_q(bf, &q, 1, 256, 256, 0xFF000000u, fb) == 0, "render BC1 texture");
    if (bk == MILOTIC_BIFROST_BACKEND_CPU) {
        CHECK(px_near(fb[32u * 256u + 32u], 255, 0, 0, 8), "BC1 CPU SIMD decodes solid red block");
    }
    CHECK(milotic_bifrost_free_texture(bf, 14) == 0, "free BC1 texture");

    /* All block-compressed format upload paths (graceful on GPU ASTC unsupported) */
    const uint8_t blk8[8] = { 0 };
    const uint8_t blk16[16] = { 0 };
    const struct { uint32_t fmt; const uint8_t *data; uint64_t bytes; } blk_cases[] = {
        { MILOTIC_BIFROST_FMT_BC3, blk16, sizeof(blk16) },
        { MILOTIC_BIFROST_FMT_BC4, blk8, sizeof(blk8) },
        { MILOTIC_BIFROST_FMT_BC5, blk16, sizeof(blk16) },
        { MILOTIC_BIFROST_FMT_BC7, blk16, sizeof(blk16) },
        { MILOTIC_BIFROST_FMT_ASTC_4X4, blk16, sizeof(blk16) },
    };
    for (size_t i = 0; i < sizeof(blk_cases) / sizeof(blk_cases[0]); i++) {
        uint32_t tid = 30u + (uint32_t)i;
        int rc = upload_tex(bf, tid, blk_cases[i].data, 4, 4, (uint32_t)blk_cases[i].bytes,
                            blk_cases[i].fmt, blk_cases[i].bytes);
        if (bk != MILOTIC_BIFROST_BACKEND_CPU && blk_cases[i].fmt == MILOTIC_BIFROST_FMT_ASTC_4X4) {
            CHECK(rc == 0 || rc == -9, "ASTC upload graceful on GPU");
        } else {
            CHECK(rc == 0, "block-compressed texture upload accepted");
        }
        if (rc == 0) {
            CHECK(milotic_bifrost_free_texture(bf, tid) == 0, "free block-compressed texture");
        }
    }

    /* ---- 8. Strict validation edge cases ---- */
    uint8_t px16[16];
    memset(px16, 0x7F, sizeof(px16));
    milotic_bifrost_tex_desc_t td;
    memset(&td, 0, sizeof(td));
    td.tex_id = 50; td.width = 2; td.height = 2; td.stride_bytes = 8;
    td.fmt = MILOTIC_BIFROST_FMT_BGRA8; td.data = px16; td.data_bytes = 16;
    CHECK(milotic_bifrost_upload_texture(NULL, &td) != 0, "upload NULL bf rejected");
    CHECK(milotic_bifrost_upload_texture(bf, NULL) != 0, "upload NULL desc rejected");
    td.tex_id = 0;
    CHECK(milotic_bifrost_upload_texture(bf, &td) != 0, "upload tex_id 0 rejected");
    td.tex_id = 50; td.width = 0;
    CHECK(milotic_bifrost_upload_texture(bf, &td) != 0, "upload zero width rejected");
    td.width = 2; td.height = 0;
    CHECK(milotic_bifrost_upload_texture(bf, &td) != 0, "upload zero height rejected");
    td.height = 2; td.fmt = 999;
    CHECK(milotic_bifrost_upload_texture(bf, &td) != 0, "upload invalid fmt rejected");
    td.fmt = MILOTIC_BIFROST_FMT_BGRA8; td.data = NULL;
    CHECK(milotic_bifrost_upload_texture(bf, &td) != 0, "upload NULL data rejected");
    td.data = px16; td.data_bytes = 0;
    CHECK(milotic_bifrost_upload_texture(bf, &td) != 0, "upload zero data_bytes rejected");
    td.data_bytes = 15; /* OOB: needs 16 bytes */
    CHECK(milotic_bifrost_upload_texture(bf, &td) != 0, "upload OOB data_bytes rejected");
    td.data_bytes = 16; td.stride_bytes = 4; /* < row bytes (8) */
    CHECK(milotic_bifrost_upload_texture(bf, &td) != 0, "upload stride < row bytes rejected");
    td.stride_bytes = 8; td.width = 0xFFFFFFFFu; td.height = 1; td.data_bytes = 0xFFFFFFFFFFFFFFFFull;
    CHECK(milotic_bifrost_upload_texture(bf, &td) != 0, "upload absurd dimensions rejected");
    CHECK(milotic_bifrost_free_texture(NULL, 1) != 0, "free NULL bf rejected");
    CHECK(milotic_bifrost_free_texture(bf, 0) != 0, "free tex_id 0 rejected");
    CHECK(milotic_bifrost_free_texture(bf, 4242) != 0, "free nonexistent texture rejected");
    CHECK(upload_tex(bf, 50, px16, 2, 2, 8, MILOTIC_BIFROST_FMT_BGRA8, 16) == 0,
          "valid upload after rejected cases");
    CHECK(milotic_bifrost_free_texture(bf, 50) == 0, "free validation texture");

    /* ---- 9. Font loader: NULL/invalid + optional real GLYF glyph render ---- */
    CHECK(milotic_bifrost_load_fonts_glyf(NULL, NULL, 0) != 0, "load fonts NULL bf rejected");
    CHECK(milotic_bifrost_load_fonts_glyf(bf, NULL, 0) == 0, "load fonts NULL unloads cleanly");
    CHECK(milotic_bifrost_load_fonts_glyf(bf, NULL, 128) == 0, "load fonts zero-len unloads cleanly");
    CHECK(milotic_bifrost_load_fonts_glyf(bf, "NOTGLYF!", 8) != 0, "invalid GLYF pack rejected");

    FILE *ff = fopen("/home/sky/Projects/eq/eq-content/ui/fonts.glyf", "rb");
    if (ff != NULL) {
        if (fseek(ff, 0, SEEK_END) == 0) {
            long fsz = ftell(ff);
            if (fsz > 0 && fsz < 64 * 1024 * 1024 && fseek(ff, 0, SEEK_SET) == 0) {
                uint8_t *fdata = (uint8_t *)malloc((size_t)fsz);
                CHECK(fdata != NULL, "alloc glyf read buffer");
                CHECK(fread(fdata, 1, (size_t)fsz, ff) == (size_t)fsz, "read glyf pack");
                CHECK(milotic_bifrost_load_fonts_glyf(bf, fdata, (size_t)fsz) == 0, "load real glyf pack");
                q = make_quad(MILOTIC_QUAD_GLYPH);
                q.dst_x = 32; q.dst_y = 32; q.dst_w = 40; q.dst_h = 40;
                q.color2_argb = (2048u << 16) | 0u; /* ppem_q6 = 32px, face 0 */
                q.aux = (uint32_t)'A';
                milotic_quad_instance_t glyph_quads[2];
                glyph_quads[0] = make_quad(MILOTIC_QUAD_SOLID);
                glyph_quads[0].dst_w = 256; glyph_quads[0].dst_h = 256;
                glyph_quads[0].color_argb = 0xFF000000u; /* opaque black background */
                glyph_quads[1] = q;
                CHECK(render_q(bf, glyph_quads, 2, 256, 256, 0xFF000000u, fb) == 0, "render QUAD_GLYPH");
                milotic_bifrost_last_stats(bf, &drawn, &skipped, &vp3d);
                CHECK(drawn >= 2, "glyph quad drawn via R8 atlas");
                size_t bright = 0;
                for (size_t i = 0; i < 256u * 256u; i++) {
                    if (((fb[i] >> 16) & 0xFFu) > 32) bright++;
                }
                CHECK(bright >= 20, "glyph produced antialiased coverage pixels");
                /* Unload clears atlas & font service */
                CHECK(milotic_bifrost_load_fonts_glyf(bf, NULL, 0) == 0, "unload fonts");
                CHECK(render_q(bf, glyph_quads, 2, 256, 256, 0xFF000000u, fb) == 0, "render glyph after unload");
                milotic_bifrost_last_stats(bf, &drawn, &skipped, &vp3d);
                CHECK(drawn == 1, "glyph skipped after unload (only background quad drawn)");
                size_t bright2 = 0;
                for (size_t i = 0; i < 256u * 256u; i++) {
                    if (((fb[i] >> 16) & 0xFFu) > 32) bright2++;
                }
                CHECK(bright2 == 0, "unloaded glyph leaves clean framebuffer");
                /* Reload reuses cleared glyph atlas cleanly */
                CHECK(milotic_bifrost_load_fonts_glyf(bf, fdata, (size_t)fsz) == 0, "reload real glyf pack");
                CHECK(render_q(bf, glyph_quads, 2, 256, 256, 0xFF000000u, fb) == 0, "render glyph after reload");
                milotic_bifrost_last_stats(bf, &drawn, &skipped, &vp3d);
                CHECK(drawn >= 2, "glyph drawn again after atlas clear/reload");
                CHECK(milotic_bifrost_load_fonts_glyf(bf, NULL, 0) == 0, "unload fonts before free");
                free(fdata);
            }
        }
        fclose(ff);
    }

    /* Free remaining uploaded textures, then test table-full ERR_OOM on CPU SIMD */
    CHECK(milotic_bifrost_free_texture(bf, 11) == 0, "free id 11");
    CHECK(milotic_bifrost_free_texture(bf, 12) == 0, "free id 12");
    CHECK(milotic_bifrost_free_texture(bf, 13) == 0, "free id 13");
    CHECK(milotic_bifrost_free_texture(bf, 20) == 0, "free id 20");

    if (bk == MILOTIC_BIFROST_BACKEND_CPU) {
        uint8_t one[4] = { 1, 2, 3, 255 };
        for (uint32_t i = 0; i < 256; i++) {
            CHECK(upload_tex(bf, 100u + i, one, 1, 1, 4, MILOTIC_BIFROST_FMT_BGRA8, 4) == 0,
                  "fill texture table slot");
        }
        int full_rc = upload_tex(bf, 999, one, 1, 1, 4, MILOTIC_BIFROST_FMT_BGRA8, 4);
        CHECK(full_rc == -2, "full texture table returns bt.ERR_OOM");
        for (uint32_t i = 0; i < 256; i++) {
            CHECK(milotic_bifrost_free_texture(bf, 100u + i) == 0, "free filled texture slot");
        }
        /* Atomic replacement: failed upload to existing tex_id must preserve prior live texture */
        uint8_t green_bgra[4] = { 0, 255, 0, 255 };
        CHECK(upload_tex(bf, 999, green_bgra, 1, 1, 4, MILOTIC_BIFROST_FMT_BGRA8, 4) == 0,
              "reuse freed texture table slot");
        CHECK(upload_tex(bf, 999, green_bgra, 1, 1, 4, 999u, 4) < 0,
              "invalid format replacement rejected");
        milotic_quad_instance_t aq;
        memset(&aq, 0, sizeof(aq));
        aq.kind = MILOTIC_QUAD_TEXTURED;
        aq.dst_x = 0; aq.dst_y = 0; aq.dst_w = 16; aq.dst_h = 16;
        aq.tex_id = 999; aq.color_argb = 0xFFFFFFFFu;
        CHECK(render_q(bf, &aq, 1, 256, 256, 0xFF000000u, fb) == 0, "render preserved tex 999");
        CHECK(px_near(fb[8u * 256u + 8u], 0, 255, 0, 4), "failed replace preserved old live texture");
        /* Leave this texture live so milotic_bifrost_close must free it */
    }

    milotic_bifrost_close(bf);
    free(fb);
    free(barena);
    printf("[PASS] %s (backend=%s)\n",
           label, (bk == MILOTIC_BIFROST_BACKEND_AMD) ? "AMD-RDNA2-GPU" : "CPU-SIMD");
    g_pass++;
}

static void run_css_skin_test(uint32_t prefer_gpu, const char *label) {
    static const char *SKIN_CSS = "#skin-box { width: 96pt; height: 48pt; skin: 1; }\n";
    static const char *SKIN_UIML =
        "<window title=\"Skin Test\" width=\"640\" height=\"400\">\n"
        "  <box class=\"content-area spaced\">\n"
        "    <box id=\"skin-box\"/>\n"
        "  </box>\n"
        "</window>\n";
    size_t ufp = milotic_footprint(NULL);
    void *uarena = malloc(ufp);
    CHECK(uarena != NULL, "alloc skin milotic arena");
    milotic_ctx_t *ctx = milotic_init(uarena, ufp, NULL);
    CHECK(ctx != NULL, "init skin milotic ctx");
    CHECK(milotic_load_default_css(ctx, NULL) == MILOTIC_OK, "load default css for skin test");
    CHECK(milotic_append_css(ctx, SKIN_CSS, 0, NULL) == MILOTIC_OK, "append skin css");
    CHECK(milotic_load_uiml(ctx, SKIN_UIML, 0, NULL) == MILOTIC_OK, "load skin uiml");

    uint32_t atlas_px[8 * 8];
    for (uint32_t y = 0; y < 8; y++) {
        for (uint32_t x = 0; x < 8; x++) {
            int center = (x >= 2 && x < 6 && y >= 2 && y < 6);
            /* RGBA8 in memory (little-endian uint32: A<<24 | B<<16 | G<<8 | R) */
            atlas_px[y * 8u + x] = center ? 0xFF00FF00u : 0xFFFF00FFu;
        }
    }
    milotic_atlas_slot_t atlas;
    memset(&atlas, 0, sizeof(atlas));
    atlas.pixels = atlas_px;
    atlas.width = 8; atlas.height = 8; atlas.stride_px = 8;
    atlas.fmt = MILOTIC_ATLAS_FMT_RGBA8;
    milotic_skin_frame_t skin;
    memset(&skin, 0, sizeof(skin));
    skin.atlas_idx = 0;
    skin.mode = MILOTIC_SKIN_SLICE_9;
    skin.alpha = 255;
    skin.sx = 0; skin.sy = 0; skin.sw = 8; skin.sh = 8;
    skin.inset_l = 2; skin.inset_t = 2; skin.inset_r = 2; skin.inset_b = 2;
    milotic_set_atlases(ctx, &atlas, 1);
    milotic_set_skins(ctx, &skin, 1);
    milotic_set_reduce_motion(ctx, 1);
    milotic_set_appearance(ctx, MILOTIC_THEME_LIGHT, MILOTIC_ACCENT_BLUE, 0);
    milotic_tick(ctx, 640, 400, 1000000000ULL);

    milotic_quad_instance_t quads[256];
    uint32_t qcount = 0, qovf = 0;
    milotic_paint_quads(ctx, 640, 400, quads, 256, &qcount, &qovf);
    CHECK(qcount > 0 && qovf == 0, "skin paint quads succeeded");
    uint32_t atlas_quads = 0;
    for (uint32_t i = 0; i < qcount; i++) {
        if (quads[i].kind == MILOTIC_QUAD_TEXTURED &&
            quads[i].tex_id == MILOTIC_TEX_ID_ATLAS_BASE + 0u) {
            atlas_quads++;
        }
    }
    CHECK(atlas_quads > 0, "CSS 9-slice skin emits MILOTIC_TEX_ID_ATLAS_BASE + 0");

    size_t bfp = milotic_bifrost_footprint();
    void *barena = malloc(bfp);
    CHECK(barena != NULL, "alloc skin bifrost arena");
    milotic_bifrost_t *bf = milotic_bifrost_init(barena, bfp, prefer_gpu);
    CHECK(bf != NULL, "init skin bifrost session");
    uint32_t bk = milotic_bifrost_backend(bf);
    CHECK(upload_tex(bf, MILOTIC_TEX_ID_ATLAS_BASE, atlas_px, 8, 8, 32,
                     MILOTIC_BIFROST_FMT_RGBA8, sizeof(atlas_px)) == 0,
          "upload atlas 0 texture");

    uint32_t *fb = (uint32_t *)calloc(640u * 400u, sizeof(uint32_t));
    CHECK(fb != NULL, "alloc skin fb");
    CHECK(render_q(bf, quads, qcount, 640, 400, 0xFF000000u, fb) == 0, "render CSS skin scene");
    size_t green_px = 0, magenta_px = 0;
    for (size_t i = 0; i < 640u * 400u; i++) {
        uint32_t r = (fb[i] >> 16) & 0xFFu;
        uint32_t g = (fb[i] >> 8) & 0xFFu;
        uint32_t b = fb[i] & 0xFFu;
        if (g > 200 && r < 40 && b < 40) green_px++;
        if (r > 200 && b > 200 && g < 40) magenta_px++;
    }
    CHECK(green_px > 100, "CSS skin center slice sampled green from uploaded atlas");
    CHECK(magenta_px > 40, "CSS skin border slice sampled magenta from uploaded atlas");

    int id = milotic_find(ctx, "skin-box", 0);
    milotic_rect_t rect;
    CHECK(milotic_get_node_rect(ctx, id, &rect), "sweep geometry");
    for (unsigned turn = 0; turn <= 4; ++turn) {
        CHECK(milotic_try_set_node_sweep(ctx, id, turn * 250, MILOTIC_SWEEP_RADIAL, 0xFFFF0000u), "set radial sweep");
        CHECK(milotic_paint_quads(ctx, 640, 400, quads, 256, &qcount, &qovf) && !qovf, "encode radial sweep");
        CHECK(render_q(bf, quads, qcount, 640, 400, 0xFF000000u, fb) == 0, "render radial sweep");
        for (int y = 0; y < rect.h; ++y) {
            for (int x = 0; x < rect.w; ++x) {
                unsigned quadrant = x < rect.w/2 ? (y < rect.h/2 ? 3 : 2) : (y < rect.h/2 ? 0 : 1);
                uint32_t pixel = fb[(rect.y+y)*640 + rect.x+x];
                CHECK(px_near(pixel, 255, 0, 0, 2) == (quadrant < turn), "Bifrost radial coverage");
            }
        }
    }

    /* A cropped viewport cuts the second tape. Test both wrap seams without
     * re-registering the atlas or ticking between animation steps. */
    skin.mode = MILOTIC_SKIN_STRETCH;
    skin.flags = MILOTIC_SKIN_F_UV_WRAP_X | MILOTIC_SKIN_F_UV_WRAP_Y;
    skin.uv_off_x = 1;
    skin.uv_off_y = -1;
    milotic_set_skins(ctx, &skin, 1);
    CHECK(milotic_load_css(ctx, "window { padding: 0; gap: 0; direction: row; } "
          "box { width: 8pt; height: 8pt; skin: 1; }", 0, NULL) == MILOTIC_OK, "UV style");
    CHECK(milotic_load_uiml(ctx, "<window><box id=\"fixed\"/><box id=\"moving\"/></window>", 0, NULL) == MILOTIC_OK, "UV tree");
    milotic_tick(ctx, 16, 8, 2000000000ULL);
    int moving = milotic_find(ctx, "moving", 0);
    uint32_t cpu[14*8] = {0}, initial[14*8], full = 0;
    const int offsets[][2] = {{0,0}, {-4,4}, {2,-2}, {-1,1}, {0,0}};
    for (size_t step = 0; step < sizeof offsets / sizeof *offsets; ++step) {
        int u = offsets[step][0], v = offsets[step][1];
        CHECK(milotic_set_node_uv(ctx, moving, u, v), "set UV offset");
        if (step) CHECK(milotic_dirty_rects(ctx, NULL, 0, &full) && !full, "UV change is local");
        CHECK(milotic_paint(ctx, cpu, 14, 8, 14), "paint clipped tapes");
        CHECK(milotic_set_node_uv(ctx, moving, u+8, v-8), "equivalent UV offset");
        CHECK(!milotic_dirty_rects(ctx, NULL, 0, &full) && !full, "whole periods cause no damage");
        CHECK(milotic_set_node_uv(ctx, moving, u, v), "restore raw UV offset");
        CHECK(milotic_paint_quads(ctx, 14, 8, quads, 256, &qcount, &qovf) && !qovf, "encode tapes");
        CHECK(render_q(bf, quads, qcount, 14, 8, 0xFF000000u, fb) == 0, "render tapes");
        if (!step) memcpy(initial, cpu, sizeof cpu);
        for (int y = 0; y < 8; ++y) for (int x = 0; x < 14; ++x) {
            int sx = (x + 1 + (x < 8 ? 0 : u) + 8) % 8;
            int sy = (y - 1 + (x < 8 ? 0 : v) + 8) % 8;
            int i = y*14 + x;
            CHECK(cpu[i] == atlas_px[sy*8+sx], "independent frame-relative wrap");
            CHECK(px_near(fb[i], (cpu[i] >> 16) & 255, (cpu[i] >> 8) & 255, cpu[i] & 255, 2), "UV backend parity");
            if (x < 8 || (!u && !v)) CHECK(cpu[i] == initial[i], "peer unchanged and reset exact");
        }
    }
    CHECK(skin.uv_off_x == 1 && skin.uv_off_y == -1, "immutable frame");

    /* Red/blue halves make clockwise rotation and frame isolation visible. */
    for (int i = 0; i < 64; ++i) atlas_px[i] = (i%8 < 4) ? 0xff0000ffu : 0xffff0000u;
    CHECK(upload_tex(bf, MILOTIC_TEX_ID_ATLAS_BASE, atlas_px, 8, 8, 32,
          MILOTIC_BIFROST_FMT_RGBA8, sizeof atlas_px) == 0, "upload dial");
    skin.sx = 1; skin.sy = 1; skin.sw = 6; skin.sh = 6;
    skin.flags = MILOTIC_SKIN_F_ROTATE | MILOTIC_SKIN_F_CIRCLE_CLIP;
    skin.uv_off_x = skin.uv_off_y = 0;
    milotic_set_skins(ctx, &skin, 1);
    CHECK(!milotic_load_css(ctx, "window { background: #000000; direction: row; } box { width: 24pt; height: 24pt; skin: 1; }", 0, NULL), "dial CSS");
    milotic_tick(ctx, 48, 24, 2500000000ULL);
    uint32_t dials[48*24];
    CHECK(milotic_try_set_node_badge(ctx, moving, "Z", 1) && milotic_set_node_rotation(ctx, moving, 16384) &&
          milotic_try_set_node_badge(ctx, moving, NULL, 0), "angle survives badge clear");
    const int32_t angles[] = {16384, -16384, 8192, 0};
    for (int i = 0; i < 4; ++i) {
        CHECK(milotic_set_node_rotation(ctx, moving, angles[i]) && milotic_paint(ctx, dials, 48, 24, 48), "rotate shared frame");
        CHECK(milotic_set_node_rotation(ctx, moving, angles[i]+65536) && !milotic_dirty_rects(ctx, NULL, 0, &full) && !full,
              "equivalent turn idle");
        CHECK(milotic_paint_quads(ctx, 48, 24, quads, 256, &qcount, &qovf) && !qovf &&
              !render_q(bf, quads, qcount, 48, 24, 0xff000000, fb), "render dial quads");
        CHECK(dials[12*48+5] == 0xffff0000 && dials[12*48+18] == 0xff0000ff, "stationary dial");
        CHECK(dials[24] == 0xff000000 && fb[24] == 0xff000000, "dial corner clipped");
        if (i < 2) CHECK(dials[5*48+36] == (i ? 0xff0000ffu : 0xffff0000u), "clockwise and negative quarter turns");
        for (int y = 5; y < 19; ++y) for (int x = 29; x < 43; ++x) {
            uint32_t c = dials[y*48+x];
            CHECK(px_near(fb[y*48+x], (c>>16)&255, (c>>8)&255, c&255, 3), "dial bilinear parity");
            if (i == 3) CHECK(c == dials[y*48+x-24], "reset dial");
        }
    }

    /* White guard texels surround a six-pixel frame with alternating motifs. */
    for (int y = 0; y < 8; ++y) for (int x = 0; x < 8; ++x)
        atlas_px[y*8+x] = (!x || !y || x == 7 || y == 7) ? 0xffffffffu :
            ((x+y) & 1 ? 0xff00ff00u : 0xffff00ffu);
    CHECK(upload_tex(bf, MILOTIC_TEX_ID_ATLAS_BASE, atlas_px, 8, 8, 32,
          MILOTIC_BIFROST_FMT_RGBA8, sizeof atlas_px) == 0, "upload guarded atlas");
    milotic_skin_frame_t frame = {.mode = MILOTIC_SKIN_SLICE_9, .alpha = 255, .sx = 1, .sy = 1, .sw = 6, .sh = 6,
        .inset_l = 1, .inset_t = 1, .inset_r = 1, .inset_b = 1,
        .flags = MILOTIC_SKIN_REPEAT_TOP | MILOTIC_SKIN_REPEAT_LEFT | MILOTIC_SKIN_OMIT_CENTER};
    milotic_skin_borders_t borders = {2, 3, 1, 2};
    milotic_set_scale(ctx, 98304, 0);
    CHECK(milotic_load_css(ctx, "window { background: #000000; } box { width: 12pt; height: 10pt; skin: 1; }", 0, NULL) == MILOTIC_OK,
          "slice CSS");
    CHECK(milotic_load_uiml(ctx, "<window><box id=\"slice\"/></window>", 0, NULL) == MILOTIC_OK, "slice scene");
    milotic_tick(ctx, 12, 10, 3000000000ULL);
    uint32_t sliced[18*15];
    for (int pass = 0; pass < 4; ++pass) {
        if (pass == 1) {
            frame.mode = MILOTIC_SKIN_SLICE_3V;
            frame.flags = MILOTIC_SKIN_REPEAT_CENTER_Y;
        } else if (pass == 2) {
            frame.mode = MILOTIC_SKIN_SLICE_9;
            frame.flags = MILOTIC_SKIN_REPEAT_CENTER_X;
            frame.inset_l = 3; frame.inset_r = 3;
        } else if (pass == 3) {
            borders.left = 24; borders.right = 21; borders.top = 16; borders.bottom = 17;
        }
        milotic_set_skins(ctx, &frame, 1);
        CHECK(milotic_set_skin_borders(ctx, &borders, 1) == MILOTIC_OK, "set per-side borders");
        CHECK(milotic_paint(ctx, sliced, 18, 15, 18) && milotic_paint_quads(ctx, 18, 15, quads, 256, &qcount, &qovf)
              && !qovf && qcount < 40, "bounded slice emission");
        CHECK(render_q(bf, quads, qcount, 18, 15, 0xff000000u, fb) == 0, "render sliced frame");
        for (int y = 0; y < 15; ++y) for (int x = 0; x < 18; ++x) {
            uint32_t c = sliced[y*18+x];
            int hole = !pass && x >= 2 && x < 17 && y >= 3 && y < 13;
            CHECK(hole ? c == 0xff000000u : (c == 0xff00ff00u || c == 0xffff00ffu), "no gaps or guard bleed");
            if (!px_near(fb[y*18+x], (c>>16)&255, (c>>8)&255, c&255, 2)) {
                fprintf(stderr, "slice pass %d (%d,%d) CPU %08x Bifrost %08x\n", pass, x, y, c, fb[y*18+x]);
                CHECK(0, "slice CPU/GPU parity");
            }
            if (!pass && y == 0 && x >= 2 && x < 17)
                CHECK(c == atlas_px[8+2+(x-2)%4], "cropped top repeat");
            if (pass == 1 && x == 0 && y >= 3 && y < 13)
                CHECK(c == atlas_px[(2+(y-3)%4)*8+1], "cropped vertical rail repeat");
        }
    }
    enum { COLS = 12, ROWS = 10, WIDTH = 360, HEIGHT = 180, CAP = 1200 };
    milotic_quad_instance_t commands[CAP];
    uint32_t reference[WIDTH*HEIGHT];
    char grid[8192] = "<window><overlay><box/>";
    size_t used = strlen(grid);
    for (int i = 0; i < COLS*ROWS; ++i) {
        int n = snprintf(grid+used, sizeof grid-used, "<box class=\"%s\" x=\"%d\" y=\"%d\"/>",
                         i == 1 ? "tiny" : "frame", (i%COLS)*20-1, (i/COLS)*12);
        CHECK(n > 0 && (size_t)n < sizeof grid-used, "atlas grid capacity");
        used += (size_t)n;
    }
    CHECK(used + sizeof "</overlay></window>" <= sizeof grid, "grid suffix");
    strcpy(grid+used, "</overlay></window>");
    CHECK(!milotic_load_css(ctx, "window { background: none; } overlay { width: 240pt; height: 120pt; overflow: clip; }"
          ".frame { width: 20pt; height: 12pt; skin: 1; } .tiny { width: 2pt; height: 2pt; skin: 1; }", 0, NULL) &&
          !milotic_load_uiml(ctx, grid, 0, NULL), "atlas benchmark scene");
    milotic_tick(ctx, 240, 120, 4000000000ULL);
    frame.inset_l = 1; frame.inset_r = 2; frame.dst_inset = 3;
    for (int compact = 0; compact < 2; ++compact) {
        frame.flags = compact ? MILOTIC_SKIN_F_COMPACT : 0;
        milotic_set_skins(ctx, &frame, 1);
        CHECK(milotic_paint_quads(ctx, WIDTH, HEIGHT, commands, CAP, &qcount, &qovf) && !qovf, "encode atlas grid");
        unsigned slices = 0;
        for (uint32_t i = 0; i < qcount; ++i) slices += commands[i].kind == MILOTIC_QUAD_NINE_SLICE;
        CHECK(compact ? slices == COLS*ROWS : !slices && qcount > 1000, "atlas command count");
        milotic_bifrost_render_desc_t desc = {commands, qcount, WIDTH, HEIGHT, 0xff000000u, fb};
        CHECK(!milotic_bifrost_render(bf, &desc), "render atlas grid");
        if (!compact) memcpy(reference, fb, sizeof reference);
        else CHECK(!memcmp(reference, fb, sizeof reference), "compact and patch pixels identical");
#ifdef MILOTIC_BENCH
        struct timespec start, end;
        CHECK(!clock_gettime(CLOCK_MONOTONIC, &start), "start slice encoding");
        for (int i = 0; i < 1000; ++i)
            CHECK(milotic_paint_quads(ctx, WIDTH, HEIGHT, commands, CAP, &qcount, &qovf) && !qovf, "time slice encoding");
        CHECK(!clock_gettime(CLOCK_MONOTONIC, &end), "end slice encoding");
        double encode_us = ((end.tv_sec-start.tv_sec)*1e9 + end.tv_nsec-start.tv_nsec)/1e6;
        milotic_bifrost_frame_profile_t profile;
        uint64_t ticks = 0;
        for (int i = 0; i < 100; ++i) {
            CHECK(!milotic_bifrost_render_profile(bf, &desc, &profile) && profile.draws && profile.vertices, "profile slices");
            ticks += profile.ticks;
        }
        printf("atlas %s %s: %.2f us encode, %u commands, %zu bytes, %u draws, %u vertices",
               bk == MILOTIC_BIFROST_BACKEND_AMD ? "AMD" : "CPU", compact ? "compact" : "patch",
               encode_us, qcount, qcount*sizeof *commands, profile.draws, profile.vertices);
        if (profile.clock_hz) printf(", %.2f us GPU", 1e4*ticks/profile.clock_hz);
        puts("");
#endif
    }
    frame.tint_argb = 0x80ff0000u;
    milotic_set_skins(ctx, &frame, 1);
    CHECK(milotic_paint_quads(ctx, WIDTH, HEIGHT, commands, CAP, &qcount, &qovf) && !qovf, "tinted fallback");
    for (uint32_t i = 0; i < qcount; ++i) CHECK(commands[i].kind != MILOTIC_QUAD_NINE_SLICE, "tint requires patches");
    milotic_bifrost_close(bf);
    free(fb);
    free(barena);
    free(uarena);
    printf("[PASS] %s (backend=%s, atlas_quads=%u, green=%zu, magenta=%zu)\n",
           label, (bk == MILOTIC_BIFROST_BACKEND_AMD) ? "AMD-RDNA2-GPU" : "CPU-SIMD",
           atlas_quads, green_px, magenta_px);
    g_pass++;
}

int main(void) {
    size_t ufp = milotic_footprint(NULL);
    void *uarena = malloc(ufp);
    milotic_ctx_t *ui = milotic_init(uarena, ufp, NULL);
    if (!ui) return 1;
    if (milotic_load_default_css(ui, NULL) != MILOTIC_OK) return 2;
    if (milotic_load_uiml(ui, TEST_UIML, 0, NULL) != MILOTIC_OK) return 3;
    milotic_set_reduce_motion(ui, 1);
    milotic_set_appearance(ui, MILOTIC_THEME_LIGHT, MILOTIC_ACCENT_BLUE, 0);
    milotic_tick(ui, 640, 400, 1000000000ULL);

    milotic_quad_instance_t quads[512];
    uint32_t qcount = 0, qovf = 0;
    milotic_paint_quads(ui, 640, 400, quads, 512, &qcount, &qovf);
    if (qcount < 15 || qovf != 0) {
        fprintf(stderr, "quad emit failed: count=%u ovf=%u\n", qcount, qovf);
        return 4;
    }

    run_backend_test(ui, quads, qcount, 0, "B1. Milotic + Bifrost Ergo C ABI (CPU SIMD)");
    run_backend_test(ui, quads, qcount, 1, "B2. Milotic + Bifrost Ergo C ABI (Auto GPU -> CPU Fallback)");
    run_css_skin_test(0, "B3. Milotic CSS 9-slice skin -> QUAD_TEXTURED atlas (CPU SIMD)");
    run_css_skin_test(1, "B4. Milotic CSS 9-slice skin -> QUAD_TEXTURED atlas (Auto GPU)");
    run_texture_abi_tests(0, "B5. Bifrost texture/font C ABI + edge cases (CPU SIMD)");
    run_texture_abi_tests(1, "B6. Bifrost texture/font C ABI + edge cases (Auto GPU)");

    free(uarena);
    printf("[MILOTIC-BIFROST-C-TEST] Summary: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
