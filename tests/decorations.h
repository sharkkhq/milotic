#ifndef MILOTIC_TEST_DECORATIONS_H
#define MILOTIC_TEST_DECORATIONS_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "milotic.h"

static void decor_wr16(unsigned char *p, uint16_t v) {
    p[0] = (unsigned char)(v & 0xFFu);
    p[1] = (unsigned char)((v >> 8) & 0xFFu);
}

static void decor_wr32(unsigned char *p, uint32_t v) {
    p[0] = (unsigned char)(v & 0xFFu);
    p[1] = (unsigned char)((v >> 8) & 0xFFu);
    p[2] = (unsigned char)((v >> 16) & 0xFFu);
    p[3] = (unsigned char)((v >> 24) & 0xFFu);
}

/* Minimal valid 444-byte GLYF v2 pack (1 face, 1 glyph, advance_w = 500, no CRC)
 * so paint_node_sweep emits badge glyph quads even without external font files. */
static void decor_build_min_glyf(unsigned char buf[444]) {
    memset(buf, 0, 444);
    /* File header (48 bytes) */
    decor_wr32(buf + 0,  0x46594C47u); /* "GLYF" */
    decor_wr16(buf + 4,  2u);          /* version 2 */
    decor_wr16(buf + 6,  1u);          /* face_count = 1 */
    decor_wr32(buf + 8,  0u);          /* flags = 0 (no CRC) */
    decor_wr32(buf + 12, 444u);        /* total_bytes */
    decor_wr32(buf + 20, 48u);         /* face_dir_off */
    decor_wr32(buf + 24, 64u);         /* strings_off */
    decor_wr32(buf + 28, 0u);          /* strings_len */

    /* Face directory entry 0 (16 bytes at +48) */
    decor_wr32(buf + 48, 64u);         /* face_off */
    decor_wr32(buf + 52, 380u);        /* face_len = 96 + 260 + 24 */
    buf[56] = 0u;                      /* role = SANS */
    buf[57] = 0u;                      /* slant = UPRIGHT */
    decor_wr16(buf + 58, 400u);        /* weight = 400 */
    decor_wr32(buf + 60, 0u);          /* flags */

    /* Face header (96 bytes at +64) */
    unsigned char *fh = buf + 64;
    fh[18] = 0u;                       /* role */
    fh[19] = 0u;                       /* slant */
    decor_wr16(fh + 20, 400u);         /* weight */
    fh[22] = 0u;                       /* width_class */
    fh[23] = 0u;                       /* kern_format = NONE */
    decor_wr16(fh + 24, 1000u);        /* upem */
    decor_wr16(fh + 26, 800u);         /* ascent */
    decor_wr16(fh + 28, (uint16_t)(int16_t)-200); /* descent */
    decor_wr16(fh + 30, 0u);           /* line_gap */
    decor_wr16(fh + 32, 500u);         /* x_height */
    decor_wr16(fh + 34, 700u);         /* cap_height */
    decor_wr16(fh + 46, 0u);           /* flags */
    decor_wr32(fh + 48, 1u);           /* glyph_count = 1 */
    decor_wr32(fh + 52, 96u);          /* cmap_off */
    decor_wr32(fh + 56, 260u);         /* cmap_len */
    decor_wr32(fh + 60, 356u);         /* glyphs_off */
    decor_wr32(fh + 64, 24u);          /* glyphs_len */

    /* GlyphEntry[0] (24 bytes at +420): advance_w = 500, empty outline */
    decor_wr16(buf + 420, 500u);
}

static size_t decor_read_badge(const milotic_quad_instance_t *quads, uint32_t count,
                               const milotic_rect_t *r, char *out, size_t out_cap) {
    size_t n = 0;
    for (uint32_t i = 0; i < count; i++) {
        const milotic_quad_instance_t *q = &quads[i];
        if (q->kind == MILOTIC_QUAD_GLYPH && q->color_argb == 0xFFFFFFFFu &&
            q->dst_x >= r->x && q->dst_x < r->x + r->w &&
            q->dst_y >= r->y && q->dst_y < r->y + r->h) {
            if (n + 1 < out_cap) out[n] = (char)q->aux;
            n++;
        }
    }
    if (out_cap > 0) out[(n < out_cap) ? n : (out_cap - 1)] = '\0';
    return n;
}

static int decor_has_sweep_quad(const milotic_quad_instance_t *quads, uint32_t count,
                                const milotic_rect_t *r, uint32_t tint_argb, int32_t expected_h) {
    for (uint32_t i = 0; i < count; i++) {
        const milotic_quad_instance_t *q = &quads[i];
        if (q->kind == MILOTIC_QUAD_SOLID && q->color_argb == tint_argb &&
            q->dst_x == r->x && q->dst_y == r->y &&
            q->dst_w == r->w && q->dst_h == expected_h) {
            return 1;
        }
    }
    return 0;
}

static int decor_any_sweep_quad(const milotic_quad_instance_t *quads, uint32_t count,
                                const milotic_rect_t *r) {
    for (uint32_t i = 0; i < count; i++) {
        const milotic_quad_instance_t *q = &quads[i];
        if (q->kind == MILOTIC_QUAD_SOLID && q->color_argb != 0xFFFFFFFFu &&
            q->dst_x == r->x && q->dst_y == r->y && q->dst_w == r->w) {
            return 1;
        }
    }
    return 0;
}

static void test_decorations(void) {
    unsigned char glyf[444];
    decor_build_min_glyf(glyf);

    /* ---- Part 1: 9x8 grid (72 distinct nodes) > old 64-slot cap, update,
     * partial clear, and node removal + ID reuse ---- */
    size_t need = milotic_footprint(NULL);
    void *arena = calloc(1, need);
    CHECK(arena != NULL, "decor arena alloc");
    milotic_ctx_t *ctx = milotic_init(arena, need, NULL);
    CHECK(ctx != NULL, "decor init");
    CHECK(milotic_load_fonts_glyf(ctx, glyf, sizeof(glyf)) == MILOTIC_OK, "decor load min GLYF");

    const char *css =
        "window { margin: 0pt; padding: 0pt; }\n"
        "#grid { display: grid; grid-columns: repeat(9, 1fr); width: 360pt; height: 320pt; margin: 0pt; padding: 0pt; gap: 0pt; }\n"
        "button { width: 40pt; height: 40pt; background: #FFFFFF; border-radius: 0pt; margin: 0pt; padding: 0pt; }\n";
    const char *uiml = "<window width=\"360\" height=\"320\"><grid id=\"grid\" columns=\"9\"/></window>";
    milotic_diagnostic_t diag = {0};
    CHECK(milotic_load_css(ctx, css, strlen(css), &diag) == MILOTIC_OK, "decor load css");
    CHECK(milotic_load_uiml(ctx, uiml, strlen(uiml), &diag) == MILOTIC_OK, "decor load uiml");

    int32_t grid_id = milotic_find(ctx, "grid", 4);
    CHECK(grid_id >= 0, "decor find grid");

    enum { GRID_N = 72 };
    int32_t ids[GRID_N];
    for (int i = 0; i < GRID_N; i++) {
        ids[i] = milotic_add_node(ctx, grid_id, MILOTIC_TAG_BUTTON);
        CHECK(ids[i] >= 0, "decor add grid button");
    }

    /* Decorate all 72 nodes with distinct badges; mix in sweeps on every 3rd node plus node 71. */
    const uint32_t TINT_A = 0xFF102030u;
    const uint32_t TINT_B = 0xFF405060u;
    const uint32_t TINT_C = 0xFF708090u;
    for (int i = 0; i < GRID_N; i++) {
        char lbl[8];
        int len = snprintf(lbl, sizeof(lbl), "%02d", i);
        if (i == 64) {
            /* Existing void setter must also work past the old 64-node ceiling. */
            milotic_set_node_badge(ctx, ids[i], lbl, (size_t)len);
        } else {
            CHECK(milotic_try_set_node_badge(ctx, ids[i], lbl, (size_t)len) == 1,
                  "decor try_set_node_badge succeeds for all 72 nodes");
        }
        if ((i % 3) == 0 || i == GRID_N - 1) {
            if (i == 66) {
                milotic_set_node_sweep(ctx, ids[i], 500, MILOTIC_SWEEP_VERTICAL, TINT_A);
            } else {
                CHECK(milotic_try_set_node_sweep(ctx, ids[i], 500, MILOTIC_SWEEP_VERTICAL, TINT_A) == 1,
                      "decor try_set_node_sweep succeeds for mixed nodes");
            }
        }
    }

    milotic_tick(ctx, 360, 320, 1000000ULL);
    enum { QUAD_CAP = 4096 };
    milotic_quad_instance_t *quads = (milotic_quad_instance_t *)calloc(QUAD_CAP, sizeof(*quads));
    CHECK(quads != NULL, "decor quad buffer alloc");

    uint32_t qcnt = 0, qovf = 0;
    CHECK(milotic_paint_quads(ctx, 360, 320, quads, QUAD_CAP, &qcnt, &qovf) == 1 && qovf == 0,
          "decor paint_quads 72 nodes");

    milotic_rect_t r;
    for (int i = 0; i < GRID_N; i++) {
        CHECK(milotic_get_node_rect(ctx, ids[i], &r) == 1 && r.w == 40 && r.h == 40,
              "decor button 40x40 rect");
        char want[8], got[16];
        snprintf(want, sizeof(want), "%02d", i);
        size_t gn = decor_read_badge(quads, qcnt, &r, got, sizeof(got));
        CHECK(gn == 2 && strcmp(got, want) == 0, "decor every node 0..71 renders exact badge");
        if ((i % 3) == 0 || i == GRID_N - 1) {
            CHECK(decor_has_sweep_quad(quads, qcnt, &r, TINT_A, 20),
                  "decor swept node renders 50% vertical sweep");
        } else {
            CHECK(!decor_any_sweep_quad(quads, qcnt, &r),
                  "decor unswept node has no sweep quad");
        }
    }

    /* Also verify CPU software paint renders the 72nd node's sweep pixels. */
    uint32_t *fb = (uint32_t *)calloc(360u * 320u, sizeof(uint32_t));
    CHECK(fb != NULL, "decor fb alloc");
    CHECK(milotic_paint(ctx, fb, 360, 320, 360) >= 1, "decor CPU paint");
    CHECK(milotic_get_node_rect(ctx, ids[GRID_N - 1], &r) == 1, "decor last node rect");
    CHECK(fb[(r.y + 4) * 360 + (r.x + 16)] == TINT_A, "decor CPU paint last node top half swept");
    CHECK(fb[(r.y + 30) * 360 + (r.x + 16)] == 0xFFFFFFFFu, "decor CPU paint last node bottom half clear");

    /* Update the last node (71): change both badge and sweep. */
    CHECK(milotic_try_set_node_badge(ctx, ids[GRID_N - 1], "OK", 2) == 1, "decor update last badge");
    CHECK(milotic_try_set_node_sweep(ctx, ids[GRID_N - 1], 750, MILOTIC_SWEEP_VERTICAL, TINT_B) == 1,
          "decor update last sweep");
    milotic_tick(ctx, 360, 320, 2000000ULL);
    CHECK(milotic_paint_quads(ctx, 360, 320, quads, QUAD_CAP, &qcnt, &qovf) == 1 && qovf == 0,
          "decor paint after update");
    {
        char got[16];
        CHECK(milotic_get_node_rect(ctx, ids[GRID_N - 1], &r) == 1, "decor updated last rect");
        CHECK(decor_read_badge(quads, qcnt, &r, got, sizeof(got)) == 2 && strcmp(got, "OK") == 0,
              "decor last node updated badge");
        CHECK(decor_has_sweep_quad(quads, qcnt, &r, TINT_B, 30),
              "decor last node updated 75% sweep");
        /* Neighbor node 70 remains untouched. */
        CHECK(milotic_get_node_rect(ctx, ids[GRID_N - 2], &r) == 1, "decor neighbor rect");
        CHECK(decor_read_badge(quads, qcnt, &r, got, sizeof(got)) == 2 && strcmp(got, "70") == 0,
              "decor neighbor badge preserved");
    }

    /* Clear just node 71's badge while keeping its sweep; clear node 66's sweep while keeping its badge. */
    CHECK(milotic_try_set_node_badge(ctx, ids[GRID_N - 1], NULL, 0) == 1, "decor clear last badge");
    CHECK(milotic_try_set_node_sweep(ctx, ids[66], 0, MILOTIC_SWEEP_VERTICAL, 0) == 1, "decor clear node 66 sweep");
    milotic_tick(ctx, 360, 320, 3000000ULL);
    CHECK(milotic_paint_quads(ctx, 360, 320, quads, QUAD_CAP, &qcnt, &qovf) == 1 && qovf == 0,
          "decor paint after partial clear");
    {
        char got[16];
        CHECK(milotic_get_node_rect(ctx, ids[GRID_N - 1], &r) == 1, "decor cleared-badge last rect");
        CHECK(decor_read_badge(quads, qcnt, &r, got, sizeof(got)) == 0,
              "decor last node badge cleared");
        CHECK(decor_has_sweep_quad(quads, qcnt, &r, TINT_B, 30),
              "decor last node sweep preserved after badge clear");

        CHECK(milotic_get_node_rect(ctx, ids[66], &r) == 1, "decor cleared-sweep node 66 rect");
        CHECK(!decor_any_sweep_quad(quads, qcnt, &r),
              "decor node 66 sweep cleared");
        CHECK(decor_read_badge(quads, qcnt, &r, got, sizeof(got)) == 2 && strcmp(got, "66") == 0,
              "decor node 66 badge preserved after sweep clear");
    }

    /* Remove all 72 buttons and reuse node IDs: verify zero stale overlays, then re-decorate. */
    CHECK(milotic_clear_children(ctx, grid_id) == MILOTIC_OK, "decor clear_children");
    int32_t reused[GRID_N];
    int reused_matches = 0;
    for (int i = 0; i < GRID_N; i++) {
        reused[i] = milotic_add_node(ctx, grid_id, MILOTIC_TAG_BUTTON);
        CHECK(reused[i] >= 0, "decor re-add button");
        for (int j = 0; j < GRID_N; j++) {
            if (reused[i] == ids[j]) { reused_matches++; break; }
        }
    }
    CHECK(reused_matches == GRID_N, "decor all 72 node IDs reused");

    milotic_tick(ctx, 360, 320, 4000000ULL);
    CHECK(milotic_paint_quads(ctx, 360, 320, quads, QUAD_CAP, &qcnt, &qovf) == 1 && qovf == 0,
          "decor paint reused clean nodes");
    for (int i = 0; i < GRID_N; i++) {
        char got[16];
        CHECK(milotic_get_node_rect(ctx, reused[i], &r) == 1, "decor reused rect");
        CHECK(decor_read_badge(quads, qcnt, &r, got, sizeof(got)) == 0,
              "decor reused node has no stale badge");
        CHECK(!decor_any_sweep_quad(quads, qcnt, &r),
              "decor reused node has no stale sweep");
    }

    for (int i = 0; i < GRID_N; i++) {
        char lbl[8];
        int len = snprintf(lbl, sizeof(lbl), "R%d", i);
        CHECK(milotic_try_set_node_badge(ctx, reused[i], lbl, (size_t)len) == 1,
              "decor set badge on reused node");
    }
    CHECK(milotic_try_set_node_sweep(ctx, reused[GRID_N - 1], 250, MILOTIC_SWEEP_VERTICAL, TINT_C) == 1,
          "decor set sweep on reused last node");
    milotic_tick(ctx, 360, 320, 5000000ULL);
    CHECK(milotic_paint_quads(ctx, 360, 320, quads, QUAD_CAP, &qcnt, &qovf) == 1 && qovf == 0,
          "decor paint re-decorated reused nodes");
    for (int i = 0; i < GRID_N; i++) {
        char want[8], got[16];
        int wlen = snprintf(want, sizeof(want), "R%d", i);
        CHECK(milotic_get_node_rect(ctx, reused[i], &r) == 1, "decor re-decorated rect");
        CHECK(decor_read_badge(quads, qcnt, &r, got, sizeof(got)) == (size_t)wlen &&
              strcmp(got, want) == 0, "decor reused node renders fresh badge");
    }
    CHECK(milotic_get_node_rect(ctx, reused[GRID_N - 1], &r) == 1, "decor reused last rect");
    CHECK(decor_has_sweep_quad(quads, qcnt, &r, TINT_C, 10), "decor reused last node renders fresh 25% sweep");

    /* Invalid arguments return 0 without corrupting state. */
    CHECK(milotic_try_set_node_sweep(NULL, 0, 500, MILOTIC_SWEEP_VERTICAL, TINT_A) == 0, "decor null ctx sweep");
    CHECK(milotic_try_set_node_badge(NULL, 0, "x", 1) == 0, "decor null ctx badge");
    CHECK(milotic_try_set_node_sweep(ctx, -1, 500, MILOTIC_SWEEP_VERTICAL, TINT_A) == 0, "decor neg id sweep");
    CHECK(milotic_try_set_node_badge(ctx, -1, "x", 1) == 0, "decor neg id badge");
    CHECK(milotic_try_set_node_sweep(ctx, 99999, 500, MILOTIC_SWEEP_VERTICAL, TINT_A) == 0, "decor oob id sweep");
    CHECK(milotic_try_set_node_badge(ctx, 99999, "x", 1) == 0, "decor oob id badge");

    free(fb);
    free(arena);

    /* ---- Part 2: Explicit string arena budget exhaustion ---- */
    milotic_limits_t lim = { .max_nodes = 40, .string_arena_cap = 512 };
    size_t small_need = milotic_footprint(&lim);
    void *small_arena = calloc(1, small_need);
    CHECK(small_arena != NULL, "decor small arena alloc");
    milotic_ctx_t *sctx = milotic_init(small_arena, small_need, &lim);
    CHECK(sctx != NULL, "decor small init");
    CHECK(milotic_load_fonts_glyf(sctx, glyf, sizeof(glyf)) == MILOTIC_OK, "decor small load GLYF");

    const char *small_css =
        "window { margin: 0pt; padding: 0pt; }\n"
        "#g { display: grid; grid-columns: repeat(6, 1fr); width: 240pt; height: 240pt; margin: 0pt; padding: 0pt; gap: 0pt; }\n"
        "button { width: 40pt; height: 40pt; background: #FFFFFF; border-radius: 0pt; margin: 0pt; padding: 0pt; }\n";
    const char *small_uiml = "<window width=\"240\" height=\"240\"><grid id=\"g\" columns=\"6\"/></window>";
    CHECK(milotic_load_css(sctx, small_css, strlen(small_css), &diag) == MILOTIC_OK, "decor small css");
    CHECK(milotic_load_uiml(sctx, small_uiml, strlen(small_uiml), &diag) == MILOTIC_OK, "decor small uiml");

    int32_t sg = milotic_find(sctx, "g", 1);
    CHECK(sg >= 0, "decor small find grid");

    enum { SMALL_N = 36 };
    int32_t sids[SMALL_N];
    for (int i = 0; i < SMALL_N; i++) {
        sids[i] = milotic_add_node(sctx, sg, MILOTIC_TAG_BUTTON);
        CHECK(sids[i] >= 0, "decor small add button");
    }

    int succeeded = 0;
    int failed_idx = -1;
    for (int i = 0; i < SMALL_N; i++) {
        char lbl[8];
        int len = snprintf(lbl, sizeof(lbl), "B%d", i);
        uint32_t ok = milotic_try_set_node_badge(sctx, sids[i], lbl, (size_t)len);
        if (ok == 1) {
            succeeded++;
        } else {
            CHECK(ok == 0, "decor exhaustion returns 0");
            failed_idx = i;
            break;
        }
    }
    CHECK(succeeded > 0 && failed_idx > 0, "decor small string arena allocates some then exhausts");

    /* Both checked setters report 0 on the exhausted node. */
    CHECK(milotic_try_set_node_sweep(sctx, sids[failed_idx], 500, MILOTIC_SWEEP_VERTICAL, TINT_A) == 0,
          "decor exhausted try_set_node_sweep returns 0");
    CHECK(milotic_try_set_node_badge(sctx, sids[failed_idx], "X", 1) == 0,
          "decor exhausted try_set_node_badge returns 0");

    /* Existing decorated node can still be updated in place, and clears succeed. */
    CHECK(milotic_try_set_node_sweep(sctx, sids[0], 500, MILOTIC_SWEEP_VERTICAL, TINT_B) == 1,
          "decor in-place sweep update on existing record succeeds when arena full");
    CHECK(milotic_try_set_node_badge(sctx, sids[failed_idx], NULL, 0) == 1,
          "decor clearing absent badge on exhausted node succeeds");
    CHECK(milotic_try_set_node_sweep(sctx, sids[failed_idx], 0, MILOTIC_SWEEP_VERTICAL, 0) == 1,
          "decor clearing absent sweep on exhausted node succeeds");

    /* Paint after exhaustion: committed nodes render cleanly, failed node has no partial overlay. */
    milotic_tick(sctx, 240, 240, 1000000ULL);
    CHECK(milotic_paint_quads(sctx, 240, 240, quads, QUAD_CAP, &qcnt, &qovf) == 1 && qovf == 0,
          "decor paint after exhaustion");
    for (int i = 0; i < succeeded; i++) {
        char want[8], got[16];
        int wlen = snprintf(want, sizeof(want), "B%d", i);
        CHECK(milotic_get_node_rect(sctx, sids[i], &r) == 1, "decor small ok rect");
        CHECK(decor_read_badge(quads, qcnt, &r, got, sizeof(got)) == (size_t)wlen &&
              strcmp(got, want) == 0, "decor committed badge intact after exhaustion");
    }
    CHECK(milotic_get_node_rect(sctx, sids[0], &r) == 1, "decor small node 0 rect");
    CHECK(decor_has_sweep_quad(quads, qcnt, &r, TINT_B, 20), "decor in-place sweep rendered");

    {
        char got[16];
        CHECK(milotic_get_node_rect(sctx, sids[failed_idx], &r) == 1, "decor failed node rect");
        CHECK(decor_read_badge(quads, qcnt, &r, got, sizeof(got)) == 0,
              "decor failed node has no partial badge");
        CHECK(!decor_any_sweep_quad(quads, qcnt, &r),
              "decor failed node has no partial sweep");
    }

    CHECK(milotic_try_set_node_badge(sctx, sids[1], NULL, 0), "release middle slot");
    CHECK(milotic_try_set_node_badge(sctx, sids[failed_idx], "X", 1), "reuse slot at capacity");
    CHECK(milotic_try_set_node_badge(sctx, sids[succeeded-1], "Y", 1), "moved record remains reachable");
    CHECK(milotic_clear_children(sctx, sg) == MILOTIC_OK, "clear exhausted grid");
    CHECK(!milotic_try_set_node_badge(sctx, sids[0], "X", 1), "removed node rejects writes");
    free(quads);
    free(small_arena);

    lim.max_nodes = 1025;
    lim.string_arena_cap = 28 * 1024 + 3;
    need = milotic_footprint(&lim);
    arena = calloc(1, need);
    CHECK(arena != NULL, "large decoration arena");
    ctx = milotic_init(arena, need, &lim);
    CHECK(ctx != NULL, "large decoration init");
    for (int pass = 0; pass < 2; pass++) {
        CHECK(milotic_load_uiml(ctx, "<window/>", 9, &diag) == MILOTIC_OK, "reload restores full arena");
        for (int i = 0; i < 1024; ++i) {
            int id = milotic_add_node(ctx, 0, MILOTIC_TAG_BOX);
            CHECK(milotic_try_set_node_badge(ctx, id, "x", 1), "1024 badges within budget");
            CHECK(milotic_try_set_node_sweep(ctx, id, 250, MILOTIC_SWEEP_RADIAL, TINT_C), "shared record");
        }
    }
    free(arena);
    report_suite("C25. Scalable Node Sweeps & Badges (#14)");
}

#endif /* MILOTIC_TEST_DECORATIONS_H */
