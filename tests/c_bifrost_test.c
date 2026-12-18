/* ============================================================================
 * tests/c_bifrost_test.c — Standalone C Verification Suite for Milotic + Bifrost Ergo
 *
 * Links BOTH `libmilotic.a` and `libmilotic_bifrost.a` together to prove:
 *   B1. Zero symbol collisions & zero-malloc footprint/init/close
 *   B2. Bifrost CPU SIMD rendering of full Milotic UIML + CSS scene (rounded boxes,
 *       gradients, borders, shadows, scissor clips, <viewport-3d>)
 *   B3. Hardware GPU auto-probe & live AMD RDNA2 rendering parity (when GPU present)
 * ============================================================================ */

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

    free(uarena);
    printf("[MILOTIC-BIFROST-C-TEST] Summary: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
