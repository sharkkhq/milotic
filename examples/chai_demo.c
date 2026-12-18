/* ============================================================================
 * examples/chai_demo.c — Portable C + Milotic + Chai Python 3.12 Demo
 *
 * Packages Milotic UI + Chai Python 3.12 via include/milotic_chai.h and
 * libmilotic_chai.a with zero external assets, runs a Python 3.12 script that
 * builds dynamic UIML widgets & shows a toast, and renders to a PPM image.
 *
 * Usage:
 *   chai_demo [out.ppm]
 * ============================================================================ */

#include <stdio.h>
#include <stdlib.h>

#include "milotic_chai.h"

static const char *DEMO_UIML =
    "<window title=\"Milotic + Chai\" width=\"640\" height=\"400\" resizable=\"true\">\n"
    "  <header-bar>\n"
    "    <button id=\"btn-go\" slot=\"end\" class=\"suggested\" on-click=\"on_go\">Go</button>\n"
    "  </header-bar>\n"
    "  <box class=\"content-area\">\n"
    "    <label id=\"heading\" class=\"title-2\">Waiting for Python...</label>\n"
    "    <box id=\"items\" class=\"card spaced\"/>\n"
    "  </box>\n"
    "</window>\n";

static const char *DEMO_PY =
    "ui.get('heading').text('Driven by Chai Python 3.12')\n"
    "labels = ['Strict UIML v1', 'Scoped Linear-Light CSS', 'Isolated Fuel-Metered VM']\n"
    "items = ui.get('items')\n"
    "for i, label in enumerate(labels, 1):\n"
    "    items.add({'tag': 'label', 'text': str(i) + '. ' + label})\n"
    "app.toast('Chai Python 3.12 initialized cleanly', 3000)\n";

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
    const char *out_path = (argc > 1) ? argv[1] : "chai_demo.ppm";

    size_t fp = milotic_chai_footprint(NULL, 0);
    void *arena = malloc(fp);
    if (!arena) {
        fprintf(stderr, "malloc failed\n");
        return 1;
    }
    milotic_chai_ctx_t *ctx = milotic_chai_init(arena, fp, NULL, 0);
    if (!ctx) {
        fprintf(stderr, "milotic_chai_init failed\n");
        return 1;
    }

    milotic_ctx_t *ui = milotic_chai_ui(ctx);
    milotic_load_default_css(ui, NULL);
    milotic_load_uiml(ui, DEMO_UIML, 0, NULL);

    milotic_host_policy_t pol = {0};
    pol.window_radius_pt = 10;
    milotic_set_host_policy(ui, &pol);

    const int W = 640, H = 400;
    milotic_chai_tick(ctx, W, H, 1000000000ULL);
    if (milotic_chai_eval(ctx, DEMO_PY, 0, 0) != MILOTIC_CHAI_OK) {
        uint32_t len = 0;
        const char *err = milotic_chai_last_output(ctx, &len);
        fprintf(stderr, "Chai error: %.*s\n", (int)len, err ? err : "");
        return 1;
    }
    milotic_chai_tick(ctx, W, H, 1016000000ULL);

    uint32_t *fb = (uint32_t *)malloc((size_t)W * (size_t)H * sizeof(uint32_t));
    milotic_chai_paint(ctx, fb, W, H, W);
    if (write_ppm(out_path, fb, W, H) != 0) {
        fprintf(stderr, "failed to write %s\n", out_path);
        return 1;
    }

    printf("[milotic-chai-demo] wrote %s (%dx%d)\n", out_path, W, H);
    free(fb);
    milotic_chai_destroy(ctx);
    free(arena);
    return 0;
}
