/* ============================================================================
 * examples/espresso_demo.c — Portable C + Milotic + Espresso ES2025 JS Demo
 * ============================================================================ */

#include <stdio.h>
#include <stdlib.h>
#include "milotic_espresso.h"

static const char *DEMO_UIML =
    "<window title=\"Milotic + Espresso ES2025\" width=\"640\" height=\"400\" resizable=\"true\">\n"
    "  <header-bar>\n"
    "    <button id=\"btn-go\" slot=\"end\" class=\"suggested\" on-click=\"on_go\">Go</button>\n"
    "  </header-bar>\n"
    "  <box class=\"content-area\">\n"
    "    <label id=\"heading\" class=\"title-2\">Waiting for JS...</label>\n"
    "    <box id=\"items\" class=\"card spaced\"/>\n"
    "  </box>\n"
    "</window>\n";

static const char *DEMO_JS =
    "ui.get('heading').text('Driven by Espresso ES2025');\n"
    "const items = ['Strict UIML v1', 'Scoped Linear-Light CSS', 'Isolated ES2025 + Promises'];\n"
    "items.forEach((txt, i) => ui.get('items').add({ tag: 'label', text: `${i + 1}. ${txt}` }));\n"
    "app.toast('Espresso ES2025 initialized cleanly', 3000);\n";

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
    const char *out_path = (argc > 1) ? argv[1] : "espresso_demo.ppm";
    size_t fp = milotic_espresso_footprint(NULL, 0);
    void *arena = malloc(fp);
    milotic_espresso_ctx_t *ectx = milotic_espresso_init(arena, fp, NULL, 0);
    if (!ectx) { fprintf(stderr, "milotic_espresso_init failed\n"); return 1; }

    milotic_ctx_t *ui = milotic_espresso_ui(ectx);
    milotic_load_default_css(ui, NULL);
    milotic_load_uiml(ui, DEMO_UIML, 0, NULL);

    milotic_host_policy_t pol = {0};
    pol.window_radius_pt = 10;
    milotic_set_host_policy(ui, &pol);

    const int W = 640, H = 400;
    milotic_espresso_tick(ectx, W, H, 1000000000ULL);
    if (milotic_espresso_eval(ectx, DEMO_JS, 0, 0) != MILOTIC_ESPRESSO_OK) {
        uint32_t len = 0;
        const char *err = milotic_espresso_last_output(ectx, &len);
        fprintf(stderr, "JS error: %.*s\n", (int)len, err ? err : "");
        return 1;
    }
    milotic_espresso_tick(ectx, W, H, 1016000000ULL);

    uint32_t *fb = (uint32_t *)malloc((size_t)W * (size_t)H * sizeof(uint32_t));
    milotic_espresso_paint(ectx, fb, W, H, W);
    if (write_ppm(out_path, fb, W, H) != 0) {
        fprintf(stderr, "failed to write %s\n", out_path);
        return 1;
    }
    printf("[milotic-espresso-demo] wrote %s (%dx%d)\n", out_path, W, H);
    milotic_espresso_destroy(ectx);
    free(fb);
    free(arena);
    return 0;
}
