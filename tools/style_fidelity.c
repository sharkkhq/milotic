/* ============================================================================
 * tools/style_fidelity.c — Deterministic Baseline Capture & Style Fidelity Tool
 *
 * Captures and verifies reproducible Milotic software-rendered frames across
 * specimens, themes, accents, DPI scales, backdrop states, reduced motion, and
 * CSS loading/reloading APIs.
 * ============================================================================ */

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "milotic.h"

/* ---- Deterministic FNV-1a 64-bit hashing ---- */

static uint64_t fnv1a64_bytes(const void *data, size_t len) {
    const uint8_t *p = (const uint8_t *)data;
    uint64_t h = 14695981039346656037ULL;
    for (size_t i = 0; i < len; i++) {
        h ^= (uint64_t)p[i];
        h *= 1099511628211ULL;
    }
    return h;
}

static unsigned char *read_file_all(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long sz = ftell(f);
    if (sz < 0) { fclose(f); return NULL; }
    rewind(f);
    unsigned char *buf = (unsigned char *)malloc((size_t)sz + 1);
    if (!buf) { fclose(f); return NULL; }
    size_t got = (sz > 0) ? fread(buf, 1, (size_t)sz, f) : 0;
    fclose(f);
    if (got != (size_t)sz) { free(buf); return NULL; }
    buf[sz] = '\0';
    *out_len = got;
    return buf;
}

static int write_ppm_argb(const char *path, const uint32_t *argb, int w, int h) {
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    if (fprintf(f, "P6\n%d %d\n255\n", w, h) < 0) { fclose(f); return 0; }
    unsigned char *row = (unsigned char *)malloc((size_t)w * 3);
    if (!row) { fclose(f); return 0; }
    int ok = 1;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            uint32_t px = argb[(size_t)y * (size_t)w + (size_t)x];
            row[x * 3 + 0] = (unsigned char)((px >> 16) & 0xFF);
            row[x * 3 + 1] = (unsigned char)((px >> 8) & 0xFF);
            row[x * 3 + 2] = (unsigned char)(px & 0xFF);
        }
        if (fwrite(row, 1, (size_t)w * 3, f) != (size_t)w * 3) { ok = 0; break; }
    }
    free(row);
    if (fclose(f) != 0) ok = 0;
    return ok;
}

static void write_json_escaped(FILE *out, const char *s) {
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        if (*p == '"' || *p == '\\') { fputc('\\', out); fputc(*p, out); }
        else if (*p < 0x20) { fprintf(out, "\\u%04x", (unsigned)*p); }
        else { fputc(*p, out); }
    }
}

/* ---- Built-in UIML Specimens ---- */

static const char *SPECIMEN_CONTROLS =
    "<window title=\"Controls\" width=\"560\" height=\"380\">\n"
    "  <header-bar>\n"
    "    <back-button slot=\"start\">Back</back-button>\n"
    "    <label>Controls Specimen</label>\n"
    "    <button slot=\"end\" class=\"suggested\">Save</button>\n"
    "  </header-bar>\n"
    "  <box class=\"content-area\">\n"
    "    <box class=\"row spaced\">\n"
    "      <button>Standard</button>\n"
    "      <button class=\"flat\">Flat</button>\n"
    "      <button class=\"suggested-action\">Apply</button>\n"
    "      <button class=\"destructive-action\">Delete</button>\n"
    "      <button disabled=\"true\">Disabled</button>\n"
    "    </box>\n"
    "    <box class=\"row spaced\">\n"
    "      <box class=\"linked\">\n"
    "        <button checked=\"true\">List</button>\n"
    "        <button>Grid</button>\n"
    "        <button>Columns</button>\n"
    "      </box>\n"
    "      <switch checked=\"true\"/>\n"
    "      <switch/>\n"
    "    </box>\n"
    "    <box class=\"row spaced\">\n"
    "      <check-box checked=\"true\">Enable sync</check-box>\n"
    "      <radio-button checked=\"true\">Balanced</radio-button>\n"
    "      <radio-button>Performance</radio-button>\n"
    "    </box>\n"
    "    <box class=\"row spaced\">\n"
    "      <text-field value=\"Jirachi Design\"/>\n"
    "      <search-field placeholder=\"Filter controls...\"/>\n"
    "      <spin-button value=\"42\"/>\n"
    "    </box>\n"
    "    <slider value=\"65\"/>\n"
    "    <progress-bar value=\"72\"/>\n"
    "  </box>\n"
    "</window>\n";

static const char *SPECIMEN_MATERIALS =
    "<window title=\"Materials\" width=\"560\" height=\"380\">\n"
    "  <header-bar>\n"
    "    <label>Materials &amp; Surfaces</label>\n"
    "    <button slot=\"end\" class=\"flat\">Inspect</button>\n"
    "  </header-bar>\n"
    "  <box class=\"info-bar info\">\n"
    "    <label>Linear-light surface composition and semantic feedback.</label>\n"
    "  </box>\n"
    "  <box class=\"row grow-col\">\n"
    "    <box class=\"sidebar\" style=\"width: 148pt;\">\n"
    "      <label class=\"sidebar-heading\">SURFACES</label>\n"
    "      <list-box>\n"
    "        <box checked=\"true\"><label>Overview</label></box>\n"
    "        <box><label>Glass</label></box>\n"
    "        <box><label>Elevation</label></box>\n"
    "      </list-box>\n"
    "    </box>\n"
    "    <box class=\"content-area\">\n"
    "      <box class=\"card\">\n"
    "        <box class=\"tab-bar\">\n"
    "          <box class=\"tab active\"><label>Canvas</label></box>\n"
    "          <box class=\"tab\"><label>Chrome</label></box>\n"
    "          <box class=\"tab\"><label>Well</label></box>\n"
    "        </box>\n"
    "        <label class=\"title-2\">Surface Hierarchy</label>\n"
    "        <label class=\"caption\">Card over window canvas with satin top highlight.</label>\n"
    "        <box class=\"row tight\">\n"
    "          <label class=\"badge\">Accent</label>\n"
    "          <label class=\"badge success\">OK</label>\n"
    "          <label class=\"badge warning\">Warn</label>\n"
    "          <label class=\"badge destructive\">Error</label>\n"
    "          <label class=\"keycap\">Ctrl+S</label>\n"
    "        </box>\n"
    "      </box>\n"
    "      <box class=\"glass padded\">\n"
    "        <label class=\"title-3\">Glass Overlay</label>\n"
    "        <label class=\"dim-label\">Backdrop blur 22pt, saturate 128%, brightness 96%.</label>\n"
    "      </box>\n"
    "      <box class=\"toast\">\n"
    "        <label>Saved changes to Jirachi manifest</label>\n"
    "      </box>\n"
    "    </box>\n"
    "  </box>\n"
    "</window>\n";

static const char *SPECIMEN_PREFS =
    "<window title=\"Settings\" width=\"600\" height=\"380\">\n"
    "  <header-bar>\n"
    "    <label>Appearance</label>\n"
    "  </header-bar>\n"
    "  <box class=\"prefs-body\">\n"
    "    <box class=\"prefs-sidebar sidebar\">\n"
    "      <label class=\"sidebar-heading\">SYSTEM</label>\n"
    "      <list-box class=\"prefs-nav\">\n"
    "        <box checked=\"true\"><label>Appearance</label></box>\n"
    "        <box><label>Displays</label></box>\n"
    "        <box><label>Keyboard</label></box>\n"
    "      </list-box>\n"
    "    </box>\n"
    "    <box class=\"prefs-content\">\n"
    "      <box class=\"prefs-pane\">\n"
    "        <label class=\"prefs-section\">STYLE</label>\n"
    "        <box class=\"card prefs-card\">\n"
    "          <box class=\"prefs-row\">\n"
    "            <box class=\"prefs-row-text\">\n"
    "              <label class=\"prefs-row-title\">Reduce Motion</label>\n"
    "              <label class=\"caption\">Replace spring and morph animations with fades.</label>\n"
    "            </box>\n"
    "            <switch/>\n"
    "          </box>\n"
    "          <box class=\"prefs-sep\"/>\n"
    "          <box class=\"prefs-row\">\n"
    "            <box class=\"prefs-row-text\">\n"
    "              <label class=\"prefs-row-title\">Accent Color</label>\n"
    "              <label class=\"caption\">Applied to selection, focus and suggested actions.</label>\n"
    "            </box>\n"
    "            <button class=\"suggested\">Blue</button>\n"
    "          </box>\n"
    "        </box>\n"
    "      </box>\n"
    "    </box>\n"
    "  </box>\n"
    "</window>\n";

typedef struct {
    const char *id;
    const char *uiml;
    int32_t vp_w;
    int32_t vp_h;
    uint32_t scale_q16;
    uint32_t theme;
    uint32_t accent;
    uint32_t backdrop;
    uint32_t reduce_motion;
    uint64_t now_ns;
} case_spec_t;

static const case_spec_t CASES[] = {
    { "controls_light_blue_1x",      NULL, 560, 380,  65536, 0, 0, 0, 0, 1000000000ULL },
    { "controls_dark_blue_1x",       NULL, 560, 380,  65536, 1, 0, 0, 0, 1000000000ULL },
    { "controls_light_purple_1x",    NULL, 560, 380,  65536, 0, 1, 0, 0, 1000000000ULL },
    { "controls_dark_red_1x",        NULL, 560, 380,  65536, 1, 3, 0, 0, 1000000000ULL },
    { "controls_light_green_1x",     NULL, 560, 380,  65536, 0, 6, 0, 0, 1000000000ULL },
    { "controls_light_graphite_1x",  NULL, 560, 380,  65536, 0, 7, 0, 0, 1000000000ULL },
    { "controls_light_backdrop_1x",  NULL, 560, 380,  65536, 0, 0, 1, 0, 1000000000ULL },
    { "controls_light_150pct",       NULL, 560, 380,  98304, 0, 0, 0, 0, 1000000000ULL },
    { "controls_dark_2x",            NULL, 560, 380, 131072, 1, 0, 0, 1, 1000000000ULL },
    { "materials_light_blue_1x",     NULL, 560, 380,  65536, 0, 0, 0, 0, 1000000000ULL },
    { "materials_dark_blue_1x",      NULL, 560, 380,  65536, 1, 0, 0, 0, 1000000000ULL },
    { "prefs_light_blue_1x",         NULL, 600, 380,  65536, 0, 0, 0, 0, 1000000000ULL },
    { "prefs_dark_purple_1x",        NULL, 600, 380,  65536, 1, 1, 0, 0, 1000000000ULL },
};

static const char *specimen_for_case(const char *id) {
    if (strncmp(id, "materials_", 10) == 0) return SPECIMEN_MATERIALS;
    if (strncmp(id, "prefs_", 6) == 0) return SPECIMEN_PREFS;
    return SPECIMEN_CONTROLS;
}

typedef struct {
    uint64_t hash;
    int32_t px_w;
    int32_t px_h;
    uint32_t *pixels;
} render_result_t;

static int render_case(
    const case_spec_t *cs,
    const char *uiml_src,
    const unsigned char *fonts, size_t fonts_len,
    const unsigned char *icons, size_t icons_len,
    const char *css_override, size_t css_override_len,
    render_result_t *out
) {
    size_t fp = milotic_footprint(NULL);
    void *arena = malloc(fp);
    if (!arena) return 0;
    milotic_ctx_t *ctx = milotic_init(arena, fp, NULL);
    if (!ctx) { free(arena); return 0; }

    if (fonts && fonts_len > 0) {
        if (milotic_load_fonts_glyf(ctx, fonts, fonts_len) != MILOTIC_OK) {
            fprintf(stderr, "[ERROR] failed to load fonts\n");
            free(arena);
            return 0;
        }
    }
    if (icons && icons_len > 0) {
        if (milotic_load_icons_vpk(ctx, icons, icons_len) != MILOTIC_OK) {
            fprintf(stderr, "[ERROR] failed to load icons\n");
            free(arena);
            return 0;
        }
    }

    milotic_diagnostic_t diag;
    memset(&diag, 0, sizeof(diag));
    uint32_t rc;
    if (css_override) {
        rc = milotic_load_css(ctx, css_override, css_override_len, &diag);
    } else {
        rc = milotic_load_default_css(ctx, &diag);
    }
    if (rc != MILOTIC_OK) {
        fprintf(stderr, "[ERROR] CSS load failed (code=%u line=%u col=%u) for %s\n",
                rc, diag.line, diag.column, cs->id);
        free(arena);
        return 0;
    }

    rc = milotic_load_uiml(ctx, uiml_src, 0, &diag);
    if (rc != MILOTIC_OK) {
        fprintf(stderr, "[ERROR] UIML load failed (code=%u line=%u col=%u) for %s\n",
                rc, diag.line, diag.column, cs->id);
        free(arena);
        return 0;
    }

    milotic_set_reduce_motion(ctx, cs->reduce_motion);
    milotic_set_scale(ctx, cs->scale_q16, 0);
    milotic_set_appearance(ctx, cs->theme, cs->accent, 0);
    milotic_set_backdrop(ctx, cs->backdrop);

    /* Advance past any 160ms appearance morph so the frame is fully settled. */
    milotic_tick(ctx, cs->vp_w, cs->vp_h, cs->now_ns);

    int32_t px_w = (int32_t)(((int64_t)cs->vp_w * (int64_t)cs->scale_q16 + 32768) >> 16);
    int32_t px_h = (int32_t)(((int64_t)cs->vp_h * (int64_t)cs->scale_q16 + 32768) >> 16);
    uint32_t *pixels = (uint32_t *)calloc((size_t)px_w * (size_t)px_h, sizeof(uint32_t));
    if (!pixels) { free(arena); return 0; }

    milotic_paint(ctx, pixels, px_w, px_h, px_w);
    out->hash = fnv1a64_bytes(pixels, (size_t)px_w * (size_t)px_h * sizeof(uint32_t));
    out->px_w = px_w;
    out->px_h = px_h;
    out->pixels = pixels;

    free(arena);
    return 1;
}

static int parse_expected_hash(const char *json, const char *case_id, uint64_t *out_hash) {
    char id_pat[128];
    int n = snprintf(id_pat, sizeof(id_pat), "\"%s\"", case_id);
    if (n <= 0 || (size_t)n >= sizeof(id_pat)) return 0;
    const char *p = json;
    while ((p = strstr(p, "\"id\"")) != NULL) {
        const char *q = p + 4;
        while (*q == ' ' || *q == '\t' || *q == '\n' || *q == '\r') q++;
        if (*q != ':') { p += 4; continue; }
        q++;
        while (*q == ' ' || *q == '\t' || *q == '\n' || *q == '\r') q++;
        if (strncmp(q, id_pat, (size_t)n) == 0) {
            const char *obj_end = strchr(q + n, '}');
            const char *hp = strstr(q + n, "\"frame_fnv1a64\"");
            if (!hp || (obj_end && hp > obj_end)) return 0;
            hp += strlen("\"frame_fnv1a64\"");
            while (*hp == ' ' || *hp == '\t' || *hp == '\n' || *hp == '\r') hp++;
            if (*hp != ':') return 0;
            hp++;
            while (*hp == ' ' || *hp == '\t' || *hp == '\n' || *hp == '\r') hp++;
            if (*hp != '"') return 0;
            hp++;
            errno = 0;
            char *end = NULL;
            unsigned long long v = strtoull(hp, &end, 16);
            if (errno == ERANGE || end == hp || *end != '"') return 0;
            *out_hash = (uint64_t)v;
            return 1;
        }
        p = q;
    }
    return 0;
}

static int run_css_api_tests(const unsigned char *fonts, size_t fonts_len,
                             const unsigned char *icons, size_t icons_len) {
    size_t fp = milotic_footprint(NULL);
    void *arena = malloc(fp);
    if (!arena) return 0;
    milotic_ctx_t *ctx = milotic_init(arena, fp, NULL);
    if (!ctx) { free(arena); return 0; }
    if (fonts && fonts_len && milotic_load_fonts_glyf(ctx, fonts, fonts_len) != MILOTIC_OK) {
        fprintf(stderr, "[FAIL] milotic_load_fonts_glyf failed\n");
        free(arena);
        return 0;
    }
    if (icons && icons_len && milotic_load_icons_vpk(ctx, icons, icons_len) != MILOTIC_OK) {
        fprintf(stderr, "[FAIL] milotic_load_icons_vpk failed\n");
        free(arena);
        return 0;
    }

    size_t def_len = 0;
    const char *def_css = milotic_default_css(&def_len);
    if (!def_css || def_len == 0) {
        fprintf(stderr, "[FAIL] milotic_default_css returned empty\n");
        free(arena);
        return 0;
    }

    milotic_diagnostic_t diag = {0};
    if (milotic_load_default_css(ctx, &diag) != MILOTIC_OK ||
        milotic_load_uiml(ctx, SPECIMEN_CONTROLS, 0, &diag) != MILOTIC_OK) {
        fprintf(stderr, "[FAIL] initial default CSS/UIML load failed\n");
        free(arena);
        return 0;
    }

    milotic_set_scale(ctx, 65536, 0);
    milotic_set_appearance(ctx, 0, 0, 0);
    milotic_tick(ctx, 560, 380, 1000000000ULL);
    uint32_t *fb1 = (uint32_t *)calloc(560u * 380u, sizeof(uint32_t));
    uint32_t *fb2 = (uint32_t *)calloc(560u * 380u, sizeof(uint32_t));
    if (!fb1 || !fb2) {
        fprintf(stderr, "[FAIL] out of memory in CSS API tests\n");
        free(fb1); free(fb2); free(arena);
        return 0;
    }
    milotic_paint(ctx, fb1, 560, 380, 560);
    uint64_t h_default = fnv1a64_bytes(fb1, 560u * 380u * 4u);

    /* 1. milotic_load_css with exact embedded bytes must match milotic_load_default_css */
    if (milotic_load_css(ctx, def_css, def_len, &diag) != MILOTIC_OK) {
        fprintf(stderr, "[FAIL] milotic_load_css(default) failed\n");
        free(fb1); free(fb2); free(arena);
        return 0;
    }
    milotic_tick(ctx, 560, 380, 1000000000ULL);
    milotic_paint(ctx, fb2, 560, 380, 560);
    uint64_t h_loaded = fnv1a64_bytes(fb2, 560u * 380u * 4u);
    if (h_default != h_loaded) {
        fprintf(stderr, "[FAIL] load_default_css (%016llx) != load_css (%016llx)\n",
                (unsigned long long)h_default, (unsigned long long)h_loaded);
        free(fb1); free(fb2); free(arena);
        return 0;
    }

    /* 2. milotic_append_css overlay must change rendered output */
    const char *overlay = "window { background: #102030; }\nbutton.suggested { border-radius: 12pt; }\n";
    if (milotic_append_css(ctx, overlay, 0, &diag) != MILOTIC_OK) {
        fprintf(stderr, "[FAIL] milotic_append_css failed\n");
        free(fb1); free(fb2); free(arena);
        return 0;
    }
    milotic_tick(ctx, 560, 380, 1000000000ULL);
    milotic_paint(ctx, fb2, 560, 380, 560);
    uint64_t h_appended = fnv1a64_bytes(fb2, 560u * 380u * 4u);
    if (h_appended == h_default) {
        fprintf(stderr, "[FAIL] milotic_append_css did not alter frame\n");
        free(fb1); free(fb2); free(arena);
        return 0;
    }

    /* 3. milotic_reload_css with invalid CSS must fail AND preserve prior frame */
    size_t scratch_sz = milotic_reload_css_bytes(ctx);
    void *scratch = malloc(scratch_sz ? scratch_sz : 1);
    if (!scratch) {
        fprintf(stderr, "[FAIL] out of memory for reload scratch\n");
        free(fb1); free(fb2); free(arena);
        return 0;
    }
    const char *bad_css = "window { bogus-prop: ???; }\n";
    milotic_css_sources_t bad_src = { def_css, def_len, bad_css, strlen(bad_css) };
    if (milotic_reload_css(ctx, &bad_src, scratch, scratch_sz, &diag) == MILOTIC_OK) {
        fprintf(stderr, "[FAIL] milotic_reload_css accepted invalid CSS\n");
        free(scratch); free(fb1); free(fb2); free(arena);
        return 0;
    }
    milotic_tick(ctx, 560, 380, 1000000000ULL);
    milotic_paint(ctx, fb2, 560, 380, 560);
    uint64_t h_after_bad = fnv1a64_bytes(fb2, 560u * 380u * 4u);
    if (h_after_bad != h_appended) {
        fprintf(stderr, "[FAIL] failed reload mutated active cascade\n");
        free(scratch); free(fb1); free(fb2); free(arena);
        return 0;
    }

    /* 4. milotic_reload_css back to base-only must restore exact default frame */
    milotic_css_sources_t base_src = { def_css, def_len, NULL, 0 };
    if (milotic_reload_css(ctx, &base_src, scratch, scratch_sz, &diag) != MILOTIC_OK) {
        fprintf(stderr, "[FAIL] milotic_reload_css(base) failed\n");
        free(scratch); free(fb1); free(fb2); free(arena);
        return 0;
    }
    milotic_tick(ctx, 560, 380, 1000000000ULL);
    milotic_paint(ctx, fb2, 560, 380, 560);
    uint64_t h_restored = fnv1a64_bytes(fb2, 560u * 380u * 4u);
    if (h_restored != h_default) {
        fprintf(stderr, "[FAIL] reload_css(base) (%016llx) != default (%016llx)\n",
                (unsigned long long)h_restored, (unsigned long long)h_default);
        free(scratch); free(fb1); free(fb2); free(arena);
        return 0;
    }

    printf("[PASS] CSS lifecycle APIs (default=%016llx, appended=%016llx, rollback-ok, restored-ok)\n",
           (unsigned long long)h_default, (unsigned long long)h_appended);
    free(scratch);
    free(fb1);
    free(fb2);
    free(arena);
    return 1;
}

int main(int argc, char **argv) {
    const char *fonts_path = NULL;
    const char *icons_path = NULL;
    const char *css_path = NULL;
    const char *uiml_path = NULL;
    const char *capture_path = NULL;
    const char *verify_path = NULL;
    const char *compare_path = NULL;
    const char *ppm_dir = NULL;
    const char *git_rev = "unknown";
    int test_css_apis = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--fonts") == 0 && i + 1 < argc) fonts_path = argv[++i];
        else if (strcmp(argv[i], "--icons") == 0 && i + 1 < argc) icons_path = argv[++i];
        else if (strcmp(argv[i], "--css") == 0 && i + 1 < argc) css_path = argv[++i];
        else if (strcmp(argv[i], "--uiml") == 0 && i + 1 < argc) uiml_path = argv[++i];
        else if (strcmp(argv[i], "--capture") == 0 && i + 1 < argc) capture_path = argv[++i];
        else if (strcmp(argv[i], "--verify") == 0 && i + 1 < argc) verify_path = argv[++i];
        else if (strcmp(argv[i], "--compare") == 0 && i + 1 < argc) compare_path = argv[++i];
        else if (strcmp(argv[i], "--ppm-dir") == 0 && i + 1 < argc) ppm_dir = argv[++i];
        else if (strcmp(argv[i], "--rev") == 0 && i + 1 < argc) git_rev = argv[++i];
        else if (strcmp(argv[i], "--test-css-apis") == 0) test_css_apis = 1;
        else {
            fprintf(stderr, "Usage: %s [--fonts P] [--icons P] [--css P] [--uiml P] [--ppm-dir D] [--rev R] [--capture M | --verify M | --compare M] [--test-css-apis]\n", argv[0]);
            return 2;
        }
    }

    if (verify_path && compare_path) {
        fprintf(stderr, "[ERROR] --verify and --compare are mutually exclusive\n");
        return 2;
    }
    if (uiml_path && (capture_path || verify_path || compare_path)) {
        fprintf(stderr, "[ERROR] --uiml cannot be combined with --capture, --verify, or --compare\n");
        return 2;
    }

    size_t fonts_len = 0, icons_len = 0, css_len = 0, uiml_len = 0;
    unsigned char *fonts = fonts_path ? read_file_all(fonts_path, &fonts_len) : NULL;
    unsigned char *icons = icons_path ? read_file_all(icons_path, &icons_len) : NULL;
    unsigned char *css_buf = css_path ? read_file_all(css_path, &css_len) : NULL;
    unsigned char *uiml_buf = uiml_path ? read_file_all(uiml_path, &uiml_len) : NULL;
    int exit_code = 0;

    if (fonts_path && !fonts) { fprintf(stderr, "[ERROR] cannot read fonts: %s\n", fonts_path); exit_code = 1; goto cleanup; }
    if (icons_path && !icons) { fprintf(stderr, "[ERROR] cannot read icons: %s\n", icons_path); exit_code = 1; goto cleanup; }
    if (css_path && !css_buf) { fprintf(stderr, "[ERROR] cannot read css: %s\n", css_path); exit_code = 1; goto cleanup; }
    if (uiml_path && !uiml_buf) { fprintf(stderr, "[ERROR] cannot read uiml: %s\n", uiml_path); exit_code = 1; goto cleanup; }

    if (test_css_apis) {
        if (!run_css_api_tests(fonts, fonts_len, icons, icons_len)) {
            exit_code = 1;
            goto cleanup;
        }
    }

    /* Single UIML render mode */
    if (uiml_buf) {
        case_spec_t single = { "custom", NULL, 800, 520, 65536, 0, 0, 0, 0, 1000000000ULL };
        render_result_t rr = {0};
        if (!render_case(&single, (const char *)uiml_buf, fonts, fonts_len, icons, icons_len,
                         (const char *)css_buf, css_len, &rr)) {
            exit_code = 1;
            goto cleanup;
        }
        printf("[OK] %s (%dx%d) fnv1a64=%016llx\n", uiml_path, rr.px_w, rr.px_h, (unsigned long long)rr.hash);
        if (ppm_dir) {
            char pbuf[512];
            int pn = snprintf(pbuf, sizeof(pbuf), "%s/custom.ppm", ppm_dir);
            if (pn < 0 || (size_t)pn >= sizeof(pbuf) || !write_ppm_argb(pbuf, rr.pixels, rr.px_w, rr.px_h)) {
                fprintf(stderr, "[ERROR] failed to write PPM to %s\n", ppm_dir);
                free(rr.pixels);
                exit_code = 1;
                goto cleanup;
            }
        }
        free(rr.pixels);
        goto cleanup;
    }

    size_t n_cases = sizeof(CASES) / sizeof(CASES[0]);
    size_t def_css_len = 0;
    const char *def_css = milotic_default_css(&def_css_len);
    uint64_t css_hash = css_buf ? fnv1a64_bytes(css_buf, css_len) : fnv1a64_bytes(def_css, def_css_len);
    uint64_t fonts_hash = fonts ? fnv1a64_bytes(fonts, fonts_len) : 0;
    uint64_t icons_hash = icons ? fnv1a64_bytes(icons, icons_len) : 0;

    if (capture_path) {
        FILE *out = fopen(capture_path, "wb");
        if (!out) { fprintf(stderr, "[ERROR] cannot write %s\n", capture_path); exit_code = 1; goto cleanup; }
        fprintf(out, "{\n  \"milotic_rev\": \"");
        write_json_escaped(out, git_rev);
        fprintf(out, "\",\n");
        fprintf(out, "  \"stylesheet_bytes\": %zu,\n", css_buf ? css_len : def_css_len);
        fprintf(out, "  \"stylesheet_fnv1a64\": \"%016llx\",\n", (unsigned long long)css_hash);
        fprintf(out, "  \"fonts_bytes\": %zu,\n", fonts_len);
        fprintf(out, "  \"fonts_fnv1a64\": \"%016llx\",\n", (unsigned long long)fonts_hash);
        fprintf(out, "  \"icons_bytes\": %zu,\n", icons_len);
        fprintf(out, "  \"icons_fnv1a64\": \"%016llx\",\n", (unsigned long long)icons_hash);
        fprintf(out, "  \"cases\": [\n");
        for (size_t i = 0; i < n_cases; i++) {
            render_result_t rr = {0};
            const char *src = specimen_for_case(CASES[i].id);
            if (!render_case(&CASES[i], src, fonts, fonts_len, icons, icons_len,
                             (const char *)css_buf, css_len, &rr)) {
                fclose(out);
                exit_code = 1;
                goto cleanup;
            }
            if (ppm_dir) {
                char pbuf[512];
                int pn = snprintf(pbuf, sizeof(pbuf), "%s/%s.ppm", ppm_dir, CASES[i].id);
                if (pn < 0 || (size_t)pn >= sizeof(pbuf) || !write_ppm_argb(pbuf, rr.pixels, rr.px_w, rr.px_h)) {
                    fprintf(stderr, "[ERROR] failed to write PPM for %s\n", CASES[i].id);
                    free(rr.pixels);
                    fclose(out);
                    exit_code = 1;
                    goto cleanup;
                }
            }
            fprintf(out,
                    "    {\"id\": \"%s\", \"vp\": [%d, %d], \"px\": [%d, %d], \"scale_q16\": %u, "
                    "\"theme\": %u, \"accent\": %u, \"backdrop\": %u, \"reduce_motion\": %u, "
                    "\"now_ns\": %llu, \"frame_fnv1a64\": \"%016llx\"}%s\n",
                    CASES[i].id, CASES[i].vp_w, CASES[i].vp_h, rr.px_w, rr.px_h,
                    CASES[i].scale_q16, CASES[i].theme, CASES[i].accent, CASES[i].backdrop,
                    CASES[i].reduce_motion, (unsigned long long)CASES[i].now_ns,
                    (unsigned long long)rr.hash, (i + 1 < n_cases) ? "," : "");
            free(rr.pixels);
        }
        fprintf(out, "  ]\n}\n");
        if (fclose(out) != 0) { fprintf(stderr, "[ERROR] failed to flush %s\n", capture_path); exit_code = 1; goto cleanup; }
        printf("[CAPTURED] %zu baseline frames -> %s (css=%016llx)\n",
               n_cases, capture_path, (unsigned long long)css_hash);
    }

    if (verify_path || compare_path) {
        const char *mpath = verify_path ? verify_path : compare_path;
        size_t mlen = 0;
        unsigned char *mjson = read_file_all(mpath, &mlen);
        if (!mjson) { fprintf(stderr, "[ERROR] cannot read manifest %s\n", mpath); exit_code = 1; goto cleanup; }
        size_t matched = 0, mismatched = 0;
        for (size_t i = 0; i < n_cases; i++) {
            uint64_t expected = 0;
            if (!parse_expected_hash((const char *)mjson, CASES[i].id, &expected)) {
                fprintf(stderr, "[ERROR] missing case %s in %s\n", CASES[i].id, mpath);
                free(mjson);
                exit_code = 1;
                goto cleanup;
            }
            render_result_t rr = {0};
            const char *src = specimen_for_case(CASES[i].id);
            if (!render_case(&CASES[i], src, fonts, fonts_len, icons, icons_len,
                             (const char *)css_buf, css_len, &rr)) {
                free(mjson);
                exit_code = 1;
                goto cleanup;
            }
            if (rr.hash == expected) {
                matched++;
                if (compare_path) {
                    printf("  [IDENTICAL] %-28s %016llx\n", CASES[i].id, (unsigned long long)rr.hash);
                }
            } else {
                mismatched++;
                if (verify_path) {
                    fprintf(stderr, "  [MISMATCH] %-28s expected=%016llx got=%016llx\n",
                            CASES[i].id, (unsigned long long)expected, (unsigned long long)rr.hash);
                } else {
                    printf("  [CHANGED]   %-28s baseline=%016llx current=%016llx\n",
                           CASES[i].id, (unsigned long long)expected, (unsigned long long)rr.hash);
                }
            }
            free(rr.pixels);
        }
        free(mjson);
        if (verify_path) {
            if (mismatched > 0) {
                fprintf(stderr, "[FAIL] Style fidelity verification: %zu matched, %zu mismatched\n", matched, mismatched);
                exit_code = 1;
                goto cleanup;
            }
            printf("[PASS] Style fidelity verification: %zu/%zu exact frame matches\n", matched, n_cases);
        } else {
            printf("[COMPARE] %zu identical, %zu changed out of %zu cases\n", matched, mismatched, n_cases);
        }
    }

cleanup:
    free(fonts);
    free(icons);
    free(css_buf);
    free(uiml_buf);
    return exit_code;
}
