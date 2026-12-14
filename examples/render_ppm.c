/* ============================================================================
 * examples/render_ppm.c — Zero-Dependency Portable C Example for Milotic
 *
 * Demonstrates embedding Milotic via include/milotic.h + libmilotic.a:
 *   - Caller-allocated zero-malloc arena (milotic_footprint / milotic_init)
 *   - Built-in embedded Pantheon stylesheet (milotic_load_default_css)
 *   - Optional GLYF fonts (argv[3]) and VPK2 icons (argv[4]); works cleanly
 *     with zero external files via built-in MIT procedural icon fallbacks
 *   - Renders both Light and Dark themes to binary PPM (P6) images
 *
 * Usage:
 *   render_ppm [out_light.ppm] [out_dark.ppm] [fonts.glyf] [icons.vpk]
 * ============================================================================ */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "milotic.h"

static const char *DEMO_UIML =
    "<window title=\"Milotic Portable Demo\" width=\"640\" height=\"400\" resizable=\"true\">\n"
    "  <header-bar>\n"
    "    <back-button slot=\"start\">Back</back-button>\n"
    "    <mode-buttons id=\"view-mode\" slot=\"center\" items=\"Overview|Widgets|About\"/>\n"
    "    <button slot=\"end\" class=\"suggested\">Apply</button>\n"
    "  </header-bar>\n"
    "  <box class=\"content-area\">\n"
    "    <label class=\"title-2\">Pantheon UI, Anywhere</label>\n"
    "    <label class=\"dim-label\">Zero libc, zero OS syscalls, 12-bit linear-light rendering.</label>\n"
    "    <box class=\"card spaced\">\n"
    "      <box class=\"row spaced\">\n"
    "        <label class=\"heading\">Search</label>\n"
    "        <search-field id=\"q\" placeholder=\"Filter controls...\"/>\n"
    "      </box>\n"
    "      <box class=\"row spaced\">\n"
    "        <switch checked=\"true\"/>\n"
    "        <check-box checked=\"true\">Linear-light shadows</check-box>\n"
    "        <radio-button checked=\"true\">CSD</radio-button>\n"
    "      </box>\n"
    "      <slider min=\"0\" max=\"100\" value=\"65\"/>\n"
    "      <progress-bar value=\"720\"/>\n"
    "    </box>\n"
    "  </box>\n"
    "</window>\n";

static unsigned char *load_opt_file(const char *path, size_t *out_len) {
    if (!path) return NULL;
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long sz = ftell(f);
    if (sz <= 0) { fclose(f); return NULL; }
    rewind(f);
    unsigned char *buf = (unsigned char *)malloc((size_t)sz);
    if (!buf) { fclose(f); return NULL; }
    size_t got = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    if (got != (size_t)sz) { free(buf); return NULL; }
    *out_len = got;
    return buf;
}

static int write_ppm(const char *path, const uint32_t *argb, int w, int h) {
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    unsigned char *row = (unsigned char *)malloc((size_t)w * 3u);
    if (!row) { fclose(f); return -1; }
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            uint32_t p = argb[y * w + x];
            row[x * 3 + 0] = (unsigned char)((p >> 16) & 0xFFu);
            row[x * 3 + 1] = (unsigned char)((p >> 8) & 0xFFu);
            row[x * 3 + 2] = (unsigned char)(p & 0xFFu);
        }
        fwrite(row, 1, (size_t)w * 3u, f);
    }
    free(row);
    fclose(f);
    return 0;
}

int main(int argc, char **argv) {
    const char *out_light = (argc > 1) ? argv[1] : "milotic_demo_light.ppm";
    const char *out_dark  = (argc > 2) ? argv[2] : "milotic_demo_dark.ppm";
    size_t flen = 0, ilen = 0;
    unsigned char *fonts = (argc > 3) ? load_opt_file(argv[3], &flen) : NULL;
    unsigned char *icons = (argc > 4) ? load_opt_file(argv[4], &ilen) : NULL;

    size_t fp = milotic_footprint(NULL);
    void *arena = malloc(fp);
    milotic_ctx_t *ctx = milotic_init(arena, fp, NULL);
    if (!ctx) {
        fprintf(stderr, "milotic_init failed\n");
        return 1;
    }

    milotic_diagnostic_t diag = {0};
    if (milotic_load_default_css(ctx, &diag) != MILOTIC_OK) {
        fprintf(stderr, "default CSS error %u at %u:%u\n", diag.error_code, diag.line, diag.column);
        return 1;
    }
    if (milotic_load_uiml(ctx, DEMO_UIML, 0, &diag) != MILOTIC_OK) {
        fprintf(stderr, "UIML error %u at %u:%u\n", diag.error_code, diag.line, diag.column);
        return 1;
    }
    if (fonts) milotic_load_fonts_glyf(ctx, fonts, flen);
    if (icons) milotic_load_icons_vpk(ctx, icons, ilen);

    /* Enable 10pt rounded CSD corners */
    milotic_host_policy_t pol = {0};
    pol.window_radius_pt = 10;
    milotic_set_host_policy(ctx, &pol);

    const int W = 640, H = 400;
    uint32_t *fb = (uint32_t *)malloc((size_t)W * (size_t)H * sizeof(uint32_t));

    /* Render Light theme */
    milotic_set_appearance(ctx, MILOTIC_THEME_LIGHT, MILOTIC_ACCENT_BLUE, 0);
    milotic_tick(ctx, W, H, 1000000000ULL);
    milotic_paint(ctx, fb, W, H, W);
    if (write_ppm(out_light, fb, W, H) != 0) {
        fprintf(stderr, "failed to write %s\n", out_light);
        return 1;
    }

    /* Render Dark theme with Purple accent */
    milotic_set_appearance(ctx, MILOTIC_THEME_DARK, MILOTIC_ACCENT_PURPLE, 0);
    milotic_tick(ctx, W, H, 1016000000ULL);
    milotic_paint(ctx, fb, W, H, W);
    if (write_ppm(out_dark, fb, W, H) != 0) {
        fprintf(stderr, "failed to write %s\n", out_dark);
        return 1;
    }

    printf("[milotic-demo] wrote %s and %s (%dx%d)\n", out_light, out_dark, W, H);

    free(fb);
    free(arena);
    free(icons);
    free(fonts);
    return 0;
}
