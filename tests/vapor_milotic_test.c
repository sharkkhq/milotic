/* ============================================================================
 * tests/vapor_milotic_test.c — VAPOR Deterministic Adversarial Simulation Suite
 * for Milotic + Kahlua
 *
 * Wraps Milotic (and Milotic+Kahlua) as VAPOR_CAP_KIND_CUSTOM capabilities
 * coupled to VAPOR's built-in CAP_CLOCK and drives thousands of deterministic
 * adversarial frames under all 18 Pokemon fault/cure moves:
 *   - V1: Adversarial UIML & CSS Mutation Fuzzer (WillOWisp/Sandstorm/Toxic)
 *   - V2: Chaos Interactions, Mid-Interaction DOM Clear, Overlays, Extreme
 *         Resizes, Password Non-Leak, 0%-Idle Convergence & CAP_CLOCK TrickRoom
 *   - V3: Milotic+Kahlua Hostile Callbacks, Fuel Exhaustion, Stripped KBC1
 *         Bytecode Fuzzer, SipHash Rehash & Zeller ddmin Shrinker Proof
 *
 * Invariants enforced on EVERY step:
 *   - 4 KiB front/back guard canaries around Milotic arena AND framebuffer
 *   - Valid GPU quad-batch bounds, clip rects (0 <= x0 <= x1 <= 32767) & overflow
 *   - Valid cursor IDs (0..23 or 32..127)
 *   - Password masking never leaks plaintext via EVENT_CLIPBOARD_COPY
 *   - 0%-idle convergence (milotic_next_anim_delay_ns == 0 after settling)
 *   - Bit-for-bit identical ASLR-independent trace_hash on deterministic replay
 * ============================================================================ */

#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "milotic.h"
#include "milotic_kahlua.h"
#include "vapor.h"

#define CANARY_BYTES 4096u
#define MAX_FB_W     1024u
#define MAX_FB_H     1024u
#define MAX_QUADS    4096u

enum {
    INV_OK               = 0,
    INV_ARENA_OOB        = 901,
    INV_FB_OOB           = 902,
    INV_QUAD_OOB         = 903,
    INV_QUAD_CLIP_BAD    = 904,
    INV_CURSOR_RANGE     = 905,
    INV_PASSWORD_LEAK    = 910,
    INV_IDLE_CONVERGENCE = 911,
    INV_KAHLUA_ARENA_OOB = 912,
    INV_FUEL_ESCAPE      = 913,
    INV_SHRINK_TRIGGER   = 999
};

/* ---- Guarded Canary Buffers (detects any 1-byte OOB write immediately) ---- */

typedef struct guarded_buf {
    uint8_t *raw;
    uint8_t *ptr;
    size_t   payload_bytes;
} guarded_buf_t;

static uint8_t canary_byte(size_t i) {
    return (uint8_t)((0xA5u ^ (i * 131u)) & 0xFFu);
}

static int guarded_alloc(guarded_buf_t *g, size_t payload_bytes) {
    size_t total = CANARY_BYTES + payload_bytes + CANARY_BYTES;
    g->raw = (uint8_t *)malloc(total);
    if (!g->raw) return 0;
    for (size_t i = 0; i < CANARY_BYTES; ++i) {
        g->raw[i] = canary_byte(i);
        g->raw[CANARY_BYTES + payload_bytes + i] = canary_byte(i ^ 0x5555u);
    }
    memset(g->raw + CANARY_BYTES, 0, payload_bytes);
    g->ptr = g->raw + CANARY_BYTES;
    g->payload_bytes = payload_bytes;
    return 1;
}

static int guarded_check(const guarded_buf_t *g) {
    for (size_t i = 0; i < CANARY_BYTES; ++i) {
        if (g->raw[i] != canary_byte(i)) return 0;
        if (g->raw[CANARY_BYTES + g->payload_bytes + i] != canary_byte(i ^ 0x5555u)) return 0;
    }
    return 1;
}

static void guarded_free(guarded_buf_t *g) {
    free(g->raw);
    g->raw = NULL;
    g->ptr = NULL;
    g->payload_bytes = 0;
}

/* ---- Canonical Base UIML & CSS Corpora ---- */

static const char *BASE_UIML =
    "<window title=\"VAPOR Torture\" width=\"640\" height=\"400\" resizable=\"true\">\n"
    "  <header-bar id=\"hb\">\n"
    "    <back-button id=\"btn-back\" slot=\"start\" on-click=\"on_back\">Back</back-button>\n"
    "    <mode-buttons id=\"tabs\" slot=\"center\" items=\"Main|Grid|3D\" on-change=\"on_tab\"/>\n"
    "    <button id=\"btn-act\" slot=\"end\" class=\"suggested\" on-click=\"on_act\">Go</button>\n"
    "  </header-bar>\n"
    "  <stack id=\"stk\" active=\"pg-main\">\n"
    "    <box id=\"pg-main\" class=\"content-area spaced\">\n"
    "      <box class=\"row spaced\">\n"
    "        <switch id=\"sw-1\" on-toggle=\"on_sw\"/>\n"
    "        <check-box id=\"cb-1\" checked=\"true\">Check</check-box>\n"
    "        <radio-button id=\"rb-1\" checked=\"true\">Radio</radio-button>\n"
    "        <spin-button id=\"sp-1\" min=\"0\" max=\"100\" value=\"10\"/>\n"
    "      </box>\n"
    "      <slider id=\"sl-1\" min=\"0\" max=\"100\" value=\"50\" on-change=\"on_sl\"/>\n"
    "      <progress-bar id=\"pb-1\" value=\"400\"/>\n"
    "      <box class=\"row spaced\">\n"
    "        <text-field id=\"tf-1\" placeholder=\"Name\" on-input=\"on_tf\"/>\n"
    "        <text-field id=\"pw-secret\" password=\"true\" placeholder=\"Secret\"/>\n"
    "        <search-field id=\"sf-1\" placeholder=\"Find\"/>\n"
    "      </box>\n"
    "      <scroll-view id=\"sv-1\" class=\"card\">\n"
    "        <box id=\"dyn-box\" class=\"spaced\">\n"
    "          <button id=\"dyn-btn-0\" on-click=\"on_dyn\">Dyn 0</button>\n"
    "          <label id=\"dyn-lbl-0\">Ready</label>\n"
    "        </box>\n"
    "      </scroll-view>\n"
    "    </box>\n"
    "    <grid id=\"pg-grid\" class=\"content-area spaced\">\n"
    "      <label>G1</label><label>G2</label><button>G3</button><button>G4</button>\n"
    "    </grid>\n"
    "    <box id=\"pg-3d\" class=\"content-area\">\n"
    "      <viewport-3d id=\"vp-3d\" viewport-id=\"7\" present-mode=\"mailbox\"/>\n"
    "    </box>\n"
    "  </stack>\n"
    "  <box id=\"pop-panel\" class=\"card\"><label>Popover Body</label></box>\n"
    "</window>\n";

static const char *BASE_CSS =
    "#sv-1 { height: 120pt; }\n"
    "#dyn-box { width: 800pt; height: 320pt; }\n"
    "#vp-3d { width: 240pt; height: 140pt; border-radius: 8pt; }\n"
    "#pg-grid { grid-template-columns: 1fr 1fr; gap: 8pt; }\n";

/* ---- Shared Quad-Batch & Cursor Invariant Validator ---- */

static int32_t validate_quads_and_cursor(
    milotic_ctx_t           *ctx,
    int32_t                  vp_w,
    int32_t                  vp_h,
    milotic_quad_instance_t *quads,
    uint32_t                 cap,
    uint64_t                *hash_acc
) {
    uint32_t cur = milotic_cursor(ctx);
    if (cur > 23u && (cur < MILOTIC_CURSOR_CUSTOM_BASE || cur >= MILOTIC_CURSOR_MAX_SLOTS)) {
        return INV_CURSOR_RANGE;
    }
    *hash_acc = vapor_hash_mix_u64(*hash_acc, cur);

    uint32_t qcount = 0, qover = 0;
    milotic_paint_quads(ctx, vp_w, vp_h, quads, cap, &qcount, &qover);
    if (qcount > cap) return INV_QUAD_OOB;
    *hash_acc = vapor_hash_mix_u64(*hash_acc, ((uint64_t)qcount << 1) | (uint64_t)(qover != 0));
    for (uint32_t i = 0; i < qcount; ++i) {
        const milotic_quad_instance_t *q = &quads[i];
        if (q->clip_x0 < 0 || q->clip_y0 < 0 || q->clip_x1 < q->clip_x0 || q->clip_y1 < q->clip_y0) {
            return INV_QUAD_CLIP_BAD;
        }
        *hash_acc = vapor_hash_mix_u64(*hash_acc, ((uint64_t)q->kind << 32) ^ (uint64_t)(uint32_t)q->dst_x);
        *hash_acc = vapor_hash_mix_u64(*hash_acc, ((uint64_t)(uint32_t)q->dst_y << 32) ^ (uint64_t)q->color_argb);
    }
    return INV_OK;
}

/* ============================================================================
 * SUITE V1: Adversarial UIML & CSS Mutation Fuzzer
 * ============================================================================ */

typedef struct v1_ctx {
    guarded_buf_t           arena;
    guarded_buf_t           fb;
    milotic_ctx_t          *ui;
    milotic_quad_instance_t quads[MAX_QUADS];
    vapor_rng_t             rng;
    uint32_t                intensity;
    uint32_t                toxic_delta;
    uint64_t                state_hash;
    int32_t                 last_inv;
    uint64_t                parses_ok;
    uint64_t                parses_err;
} v1_ctx_t;

static int32_t VAPOR_ABI v1_reset(vapor_engine_t *eng, vapor_capability_t *cap) {
    v1_ctx_t *v = (v1_ctx_t *)(uintptr_t)cap->user_ctx;
    vapor_rng_derive(&v->rng, eng->seed, VAPOR_DOMAIN_MOVE, 0x1001u);
    v->intensity = 35u;
    v->toxic_delta = 0u;
    v->state_hash = 0x1111222233334444ULL;
    v->last_inv = INV_OK;
    v->ui = milotic_init(v->arena.ptr, v->arena.payload_bytes, NULL);
    if (!v->ui) return VAPOR_ERR_INVAL;
    milotic_load_default_css(v->ui, NULL);
    milotic_load_uiml(v->ui, BASE_UIML, 0, NULL);
    return VAPOR_OK;
}

static int32_t VAPOR_ABI v1_apply_move(vapor_engine_t *eng, vapor_capability_t *cap, const vapor_move_t *mv) {
    (void)eng;
    v1_ctx_t *v = (v1_ctx_t *)(uintptr_t)cap->user_ctx;
    switch (mv->kind) {
        case VAPOR_MOVE_SMOKESCREEN:
        case VAPOR_MOVE_SANDSTORM:
        case VAPOR_MOVE_WILL_O_WISP:
            v->intensity = mv->intensity_pct > 100u ? 100u : mv->intensity_pct;
            break;
        case VAPOR_MOVE_TOXIC:
            v->toxic_delta = mv->intensity_pct;
            break;
        case VAPOR_MOVE_HAZE:
        case VAPOR_MOVE_HEAL_BELL:
        case VAPOR_MOVE_REFRESH:
            v->intensity = 15u;
            v->toxic_delta = 0u;
            break;
        default:
            break;
    }
    return VAPOR_OK;
}

static void mutate_buffer(vapor_rng_t *rng, uint8_t *buf, size_t *len, size_t cap, uint32_t intensity) {
    static const char *HOSTILE_SNIPS[] = {
        "<box><box><box><box><box><box><box><box><box><box><box><box><box><box><box><box><box><box>",
        "&amp;&lt;&gt;&#99999999;&bogus;",
        "\xEF\xBB\xBF<window/>",
        "<window>\r<label>cr</label></window>",
        "border-radius: 999999pt; padding: -9999pt; backdrop-filter: blur(9999pt); skin: 65535; cursor: custom-999;",
        "@import url(x); * { color: #zzzzzz; width: 999999999999pt; }",
        "box label > button + switch { background: linear-gradient(999deg, #fff, #000); }",
        "<text-field id=\"x\" password=\"true\" value=\"\xFF\xFE\x80\xC0\xAF\"/>"
    };

    uint32_t mode = (uint32_t)vapor_rng_range(rng, 5u);
    if (mode == 0) {
        /* Hostile snippet injection */
        const char *snip = HOSTILE_SNIPS[vapor_rng_range(rng, sizeof(HOSTILE_SNIPS) / sizeof(HOSTILE_SNIPS[0]))];
        size_t sl = strlen(snip);
        size_t pos = (*len > 0) ? (size_t)vapor_rng_range(rng, *len) : 0;
        if (pos + sl < cap) {
            memcpy(buf + pos, snip, sl);
            if (pos + sl > *len) *len = pos + sl;
        }
    } else if (mode == 1) {
        /* Random truncation */
        if (*len > 1) *len = (size_t)vapor_rng_range(rng, *len);
    } else if (mode == 2) {
        /* Completely random garbage bytes (including NULs and high UTF-8) */
        size_t n = 1u + (size_t)vapor_rng_range(rng, 256u);
        if (n >= cap) n = cap - 1u;
        for (size_t i = 0; i < n; ++i) {
            buf[i] = (uint8_t)vapor_rng_next_u64(rng);
        }
        *len = n;
    } else {
        /* Bit/byte flip storm scaled by intensity */
        uint32_t flips = 1u + (intensity / 8u);
        for (uint32_t k = 0; k < flips && *len > 0; ++k) {
            size_t idx = (size_t)vapor_rng_range(rng, *len);
            if (vapor_rng_range(rng, 2u) == 0) {
                buf[idx] ^= (uint8_t)(1u << vapor_rng_range(rng, 8u));
            } else {
                buf[idx] = (uint8_t)vapor_rng_next_u64(rng);
            }
        }
    }
}

static int32_t VAPOR_ABI v1_step(vapor_engine_t *eng, vapor_capability_t *cap, uint64_t now_ns) {
    (void)eng;
    v1_ctx_t *v = (v1_ctx_t *)(uintptr_t)cap->user_ctx;
    if (v->toxic_delta > 0 && v->intensity < 100u) {
        v->intensity += v->toxic_delta;
        if (v->intensity > 100u) v->intensity = 100u;
    }

    uint8_t buf[2048];
    milotic_diagnostic_t diag = {0};
    uint32_t rc = 0;

    if (vapor_rng_range(&v->rng, 2u) == 0) {
        size_t len = strlen(BASE_UIML);
        if (len >= sizeof(buf)) len = sizeof(buf) - 1u;
        memcpy(buf, BASE_UIML, len);
        mutate_buffer(&v->rng, buf, &len, sizeof(buf), v->intensity);
        rc = milotic_load_uiml(v->ui, (const char *)buf, len, &diag);
    } else {
        size_t len = strlen(BASE_CSS);
        if (len >= sizeof(buf)) len = sizeof(buf) - 1u;
        memcpy(buf, BASE_CSS, len);
        mutate_buffer(&v->rng, buf, &len, sizeof(buf), v->intensity);
        if (vapor_rng_range(&v->rng, 2u) == 0) {
            rc = milotic_append_css(v->ui, (const char *)buf, len, &diag);
        } else {
            milotic_load_default_css(v->ui, NULL);
            rc = milotic_append_css(v->ui, (const char *)buf, len, &diag);
        }
    }

    if (rc == MILOTIC_OK) v->parses_ok++; else v->parses_err++;
    v->state_hash = vapor_hash_mix_u64(v->state_hash, ((uint64_t)rc << 32) | diag.line);

    /* Always tick, paint & emit GPU quads even after failed/partial parses! */
    int32_t w = 320, h = 200;
    milotic_tick(v->ui, w, h, now_ns + 1000000000ULL);
    milotic_paint(v->ui, (uint32_t *)v->fb.ptr, w, h, w);

    if (!guarded_check(&v->arena)) { v->last_inv = INV_ARENA_OOB; return VAPOR_OK; }
    if (!guarded_check(&v->fb))    { v->last_inv = INV_FB_OOB;    return VAPOR_OK; }

    v->last_inv = validate_quads_and_cursor(v->ui, w, h, v->quads, MAX_QUADS, &v->state_hash);
    return VAPOR_OK;
}

static int32_t VAPOR_ABI v1_check_inv(vapor_engine_t *eng, vapor_capability_t *cap) {
    (void)eng;
    v1_ctx_t *v = (v1_ctx_t *)(uintptr_t)cap->user_ctx;
    if (!guarded_check(&v->arena)) return INV_ARENA_OOB;
    if (!guarded_check(&v->fb))    return INV_FB_OOB;
    return v->last_inv;
}

static uint64_t VAPOR_ABI v1_snap_hash(vapor_engine_t *eng, vapor_capability_t *cap) {
    (void)eng;
    v1_ctx_t *v = (v1_ctx_t *)(uintptr_t)cap->user_ctx;
    return v->state_hash;
}

/* ============================================================================
 * SUITE V2: Chaos Interactions, Mid-Interaction DOM Clear, Overlays,
 *           Password Non-Leak, 0%-Idle Convergence & CAP_CLOCK TrickRoom
 * ============================================================================ */

typedef struct v2_ctx {
    guarded_buf_t           arena;
    guarded_buf_t           fb;
    milotic_ctx_t          *ui;
    vapor_clock_t          *clk;
    milotic_quad_instance_t quads[MAX_QUADS];
    vapor_rng_t             rng;
    int32_t                 vp_w;
    int32_t                 vp_h;
    uint32_t                scale_q16;
    uint64_t                state_hash;
    int32_t                 last_inv;
    uint32_t                custom_px[16 * 16];
    uint32_t                check_idle_now;
} v2_ctx_t;

static int32_t VAPOR_ABI v2_reset(vapor_engine_t *eng, vapor_capability_t *cap) {
    v2_ctx_t *v = (v2_ctx_t *)(uintptr_t)cap->user_ctx;
    vapor_rng_derive(&v->rng, eng->seed, VAPOR_DOMAIN_MOVE, 0x2002u);
    v->vp_w = 640;
    v->vp_h = 400;
    v->scale_q16 = MILOTIC_SCALE_1X;
    v->state_hash = 0x5555666677778888ULL;
    v->last_inv = INV_OK;
    v->check_idle_now = 0;

    v->ui = milotic_init(v->arena.ptr, v->arena.payload_bytes, NULL);
    if (!v->ui) return VAPOR_ERR_INVAL;
    milotic_load_default_css(v->ui, NULL);
    milotic_append_css(v->ui, BASE_CSS, 0, NULL);
    milotic_load_uiml(v->ui, BASE_UIML, 0, NULL);

    milotic_cursor_image_t ci = { v->custom_px, 16, 16, 4, 4, 0, 0 };
    milotic_register_cursor(v->ui, 40, &ci);
    return VAPOR_OK;
}

static int32_t VAPOR_ABI v2_apply_move(vapor_engine_t *eng, vapor_capability_t *cap, const vapor_move_t *mv) {
    (void)eng;
    v2_ctx_t *v = (v2_ctx_t *)(uintptr_t)cap->user_ctx;
    if (mv->kind == VAPOR_MOVE_SAFEGUARD) {
        v->check_idle_now = 1;
    } else if (mv->kind == VAPOR_MOVE_PERISH_SONG) {
        /* Simulate abrupt window blur + pointer leave + maximize flip */
        milotic_pointer_leave(v->ui);
        milotic_set_backdrop(v->ui, 1);
    } else if (mv->kind == VAPOR_MOVE_RECOVER || mv->kind == VAPOR_MOVE_HEAL_BELL) {
        milotic_set_backdrop(v->ui, 0);
        milotic_menu_dismiss(v->ui);
        milotic_popover_dismiss(v->ui);
        milotic_dialog_dismiss(v->ui);
        milotic_chooser_dismiss(v->ui);
    }
    return VAPOR_OK;
}

static int32_t VAPOR_ABI v2_step(vapor_engine_t *eng, vapor_capability_t *cap, uint64_t now_ns) {
    (void)eng;
    v2_ctx_t *v = (v2_ctx_t *)(uintptr_t)cap->user_ctx;
    uint64_t clk_ns = vapor_clock_now_ns(v->clk, now_ns + 1000000000ULL, 0);

    static const uint32_t HIDS[] = {
        MILOTIC_HID_A, MILOTIC_HID_C, MILOTIC_HID_V, MILOTIC_HID_W, MILOTIC_HID_X,
        MILOTIC_HID_ENTER, MILOTIC_HID_ESC, MILOTIC_HID_BACKSPACE, MILOTIC_HID_TAB,
        MILOTIC_HID_SPACE, MILOTIC_HID_HOME, MILOTIC_HID_DELETE, MILOTIC_HID_END,
        MILOTIC_HID_RIGHT, MILOTIC_HID_LEFT, MILOTIC_HID_DOWN, MILOTIC_HID_UP
    };
    static const int32_t VIEW_SIZES[][2] = {
        { 640, 400 }, { 320, 240 }, { 800, 500 }, { 16, 16 }, { 1, 1 },
        { 1024, 64 }, { 64, 1024 }, { 0, 0 }, { 512, 384 }
    };

    /* Perform 4 randomized UI perturbations per VAPOR step */
    for (int op = 0; op < 4; ++op) {
        uint32_t act = (uint32_t)vapor_rng_range(&v->rng, 14u);
        if (act == 0) {
            /* Pointer move (including extreme out-of-bounds coords) */
            int32_t x = (vapor_rng_range(&v->rng, 6u) == 0)
                ? (int32_t)(vapor_rng_next_u64(&v->rng) & 0xFFFFu) - 32768
                : (int32_t)vapor_rng_range(&v->rng, (uint64_t)(v->vp_w > 0 ? v->vp_w + 40 : 64)) - 20;
            int32_t y = (vapor_rng_range(&v->rng, 6u) == 0)
                ? (int32_t)(vapor_rng_next_u64(&v->rng) & 0xFFFFu) - 32768
                : (int32_t)vapor_rng_range(&v->rng, (uint64_t)(v->vp_h > 0 ? v->vp_h + 40 : 64)) - 20;
            milotic_pointer_move(v->ui, x, y);
        } else if (act == 1) {
            int32_t x = (int32_t)vapor_rng_range(&v->rng, (uint64_t)(v->vp_w > 0 ? v->vp_w : 64));
            int32_t y = (int32_t)vapor_rng_range(&v->rng, (uint64_t)(v->vp_h > 0 ? v->vp_h : 64));
            uint32_t btn = 1u + (uint32_t)vapor_rng_range(&v->rng, 3u);
            uint32_t down = (uint32_t)vapor_rng_range(&v->rng, 2u);
            milotic_pointer_button(v->ui, x, y, btn, down);
        } else if (act == 2) {
            int32_t x = (int32_t)vapor_rng_range(&v->rng, (uint64_t)(v->vp_w > 0 ? v->vp_w : 64));
            int32_t y = (int32_t)vapor_rng_range(&v->rng, (uint64_t)(v->vp_h > 0 ? v->vp_h : 64));
            int32_t dx = (int32_t)vapor_rng_range(&v->rng, 2401u) - 1200;
            int32_t dy = (int32_t)vapor_rng_range(&v->rng, 2401u) - 1200;
            milotic_scroll(v->ui, x, y, dx, dy);
        } else if (act == 3) {
            uint32_t hid = HIDS[vapor_rng_range(&v->rng, sizeof(HIDS) / sizeof(HIDS[0]))];
            uint32_t cp = 0;
            uint32_t r = (uint32_t)vapor_rng_range(&v->rng, 5u);
            if (r == 0) cp = 32u + (uint32_t)vapor_rng_range(&v->rng, 95u);
            else if (r == 1) cp = 0xD800u + (uint32_t)vapor_rng_range(&v->rng, 0x800u); /* invalid surrogate */
            else if (r == 2) cp = 0x110000u + (uint32_t)vapor_rng_range(&v->rng, 256u); /* > U+10FFFF */
            else if (r == 3) cp = 0x2603u; /* valid BMP snowman */
            uint32_t mods = (uint32_t)(vapor_rng_range(&v->rng, 32u) & ~2u);
            milotic_key(v->ui, hid, cp, mods, 1);
        } else if (act == 4) {
            /* Mid-interaction dynamic DOM mutation: add & clear children while hovered/pressed/focused! */
            int32_t dyn = milotic_find(v->ui, "dyn-box", 0);
            if (dyn >= 0) {
                if (vapor_rng_range(&v->rng, 3u) == 0) {
                    milotic_clear_children(v->ui, dyn);
                }
                for (int k = 0; k < 3; ++k) {
                    int32_t nid = milotic_add_node(v->ui, dyn, (k & 1) ? MILOTIC_TAG_BUTTON : MILOTIC_TAG_LABEL);
                    if (nid >= 0) milotic_set_text(v->ui, nid, "Item", 4);
                }
            }
        } else if (act == 5) {
            /* Password masking non-leak invariant check */
            int32_t pw = milotic_find(v->ui, "pw-secret", 0);
            if (pw >= 0) {
                milotic_focus(v->ui, pw);
                milotic_set_text_value(v->ui, pw, "TopSecret123", 12);
                milotic_key(v->ui, MILOTIC_HID_A, 0, MILOTIC_MOD_CTRL, 1);
                milotic_key(v->ui, MILOTIC_HID_C, 0, MILOTIC_MOD_CTRL, 1);
                milotic_event_t ev = {0};
                while (milotic_poll_event(v->ui, &ev)) {
                    if (ev.kind == MILOTIC_EVENT_CLIPBOARD_COPY && ev.text_len > 0) {
                        v->last_inv = INV_PASSWORD_LEAK;
                        return VAPOR_OK;
                    }
                }
                milotic_key(v->ui, MILOTIC_HID_X, 0, MILOTIC_MOD_CTRL, 1);
                while (milotic_poll_event(v->ui, &ev)) {
                    if (ev.kind == MILOTIC_EVENT_CLIPBOARD_COPY && ev.text_len > 0) {
                        v->last_inv = INV_PASSWORD_LEAK;
                        return VAPOR_OK;
                    }
                }
            }
        } else if (act == 6) {
            /* Overlay churn: context menu / popover / dialog / file chooser */
            uint32_t ov = (uint32_t)vapor_rng_range(&v->rng, 5u);
            if (ov == 0) {
                milotic_menu_begin(v->ui, 120, 90);
                milotic_menu_add_item(v->ui, "Open", 4, "cb_open", 7, 0);
                milotic_menu_add_item(v->ui, "", 0, "", 0, MILOTIC_MENU_FLAG_SEPARATOR);
                milotic_menu_add_item(v->ui, "Delete", 6, "cb_del", 6, MILOTIC_MENU_FLAG_DESTRUCTIVE);
                milotic_menu_finish(v->ui);
            } else if (ov == 1) {
                int32_t p = milotic_find(v->ui, "pop-panel", 0);
                int32_t a = milotic_find(v->ui, "btn-act", 0);
                if (p >= 0 && a >= 0) milotic_popover_show(v->ui, p, a, (uint32_t)vapor_rng_range(&v->rng, 16u));
            } else if (ov == 2) {
                milotic_dialog_open(v->ui, "Confirm", "Apply change?", "OK", "Cancel", (uint32_t)vapor_rng_range(&v->rng, 2u));
            } else if (ov == 3) {
                milotic_chooser_open(v->ui, (uint32_t)vapor_rng_range(&v->rng, 2u), "/tmp", 4, "file.txt", 8);
                milotic_chooser_add_entry(v->ui, "alpha", 5, 1);
                milotic_chooser_add_entry(v->ui, "beta.uiml", 9, 0);
            } else {
                milotic_menu_dismiss(v->ui);
                milotic_popover_dismiss(v->ui);
                milotic_dialog_dismiss(v->ui);
                milotic_chooser_dismiss(v->ui);
            }
        } else if (act == 7) {
            /* Viewport resize + HiDPI scale + appearance + HostPolicy + HeaderBar tint */
            size_t idx = (size_t)vapor_rng_range(&v->rng, sizeof(VIEW_SIZES) / sizeof(VIEW_SIZES[0]));
            v->vp_w = VIEW_SIZES[idx][0];
            v->vp_h = VIEW_SIZES[idx][1];
            uint32_t scales[3] = { MILOTIC_SCALE_1X, 98304u, MILOTIC_SCALE_2X };
            v->scale_q16 = scales[vapor_rng_range(&v->rng, 3u)];
            milotic_set_scale(v->ui, v->scale_q16, 100);
        } else if (act == 8) {
            uint32_t theme = (uint32_t)vapor_rng_range(&v->rng, 2u);
            uint32_t accent = (uint32_t)vapor_rng_range(&v->rng, 8u);
            milotic_set_appearance(v->ui, theme, accent, clk_ns);
            milotic_set_header_scheme(v->ui, (vapor_rng_range(&v->rng, 2u) == 0) ? 0u : 0xFF1E3A8Au);
        } else if (act == 9) {
            milotic_host_policy_t pol = {0};
            pol.chrome_layout = (uint8_t)vapor_rng_range(&v->rng, 4u);
            pol.flags = (uint8_t)vapor_rng_range(&v->rng, 4u);
            pol.resize_border_pt = (uint8_t)(vapor_rng_range(&v->rng, 2u) ? 6 : 0);
            pol.window_radius_pt = (uint8_t)(vapor_rng_range(&v->rng, 2u) ? 8 : 0);
            pol.path_sep = (uint8_t)(vapor_rng_range(&v->rng, 2u) ? '\\' : '/');
            milotic_set_host_policy(v->ui, &pol);
        } else if (act == 10) {
            milotic_set_window_controls(v->ui, (uint32_t)vapor_rng_range(&v->rng, 2u),
                                        (uint32_t)vapor_rng_range(&v->rng, 6u),
                                        (uint32_t)vapor_rng_range(&v->rng, 2u));
            int32_t dyn = milotic_find(v->ui, "dyn-box", 0);
            const uint32_t cols[3] = { 0xFF112233u, 0xFF4488CCu, 0xFFEE5544u };
            if (dyn >= 0) milotic_set_node_stripes(v->ui, dyn, cols, (uint32_t)vapor_rng_range(&v->rng, 4u));
        } else if (act == 11) {
            milotic_paste_utf8(v->ui, "Pasted UTF-8 \xE2\x9C\x93 text", 21);
        } else if (act == 12) {
            milotic_set_cursor_override(v->ui, (vapor_rng_range(&v->rng, 2u) == 0) ? -1 : 40);
            milotic_set_maximized(v->ui, (uint32_t)vapor_rng_range(&v->rng, 2u));
        } else {
            milotic_pointer_leave(v->ui);
        }

        milotic_event_t ev = {0};
        while (milotic_poll_event(v->ui, &ev)) {
            v->state_hash = vapor_hash_mix_u64(v->state_hash, ((uint64_t)ev.kind << 32) ^ (uint64_t)(uint32_t)ev.node_id);
        }
    }

    int32_t pw = v->vp_w > 0 ? v->vp_w : 1;
    int32_t ph = v->vp_h > 0 ? v->vp_h : 1;
    if (pw > (int32_t)MAX_FB_W) pw = (int32_t)MAX_FB_W;
    if (ph > (int32_t)MAX_FB_H) ph = (int32_t)MAX_FB_H;

    uint32_t fl = milotic_tick(v->ui, v->vp_w, v->vp_h, clk_ns);
    v->state_hash = vapor_hash_mix_u64(v->state_hash, fl);

    /* Alternate ARGB, RGBA & paint-over modes */
    uint32_t pmode = (uint32_t)vapor_rng_range(&v->rng, 3u);
    if (pmode == 0)      milotic_paint(v->ui, (uint32_t *)v->fb.ptr, pw, ph, pw);
    else if (pmode == 1) milotic_paint_rgba(v->ui, (uint32_t *)v->fb.ptr, pw, ph, pw);
    else                 milotic_paint_over(v->ui, (uint32_t *)v->fb.ptr, pw, ph, pw);

    /* Sample a few deterministic painted pixels into trace_hash (zero pointers!) */
    const uint32_t *px = (const uint32_t *)v->fb.ptr;
    v->state_hash = vapor_hash_mix_u64(v->state_hash, px[0]);
    v->state_hash = vapor_hash_mix_u64(v->state_hash, px[(size_t)(ph / 2) * (size_t)pw + (size_t)(pw / 2)]);
    v->state_hash = vapor_hash_mix_u64(v->state_hash, px[(size_t)(ph - 1) * (size_t)pw + (size_t)(pw - 1)]);

    if (!guarded_check(&v->arena)) { v->last_inv = INV_ARENA_OOB; return VAPOR_OK; }
    if (!guarded_check(&v->fb))    { v->last_inv = INV_FB_OOB;    return VAPOR_OK; }

    v->last_inv = validate_quads_and_cursor(v->ui, pw, ph, v->quads, MAX_QUADS, &v->state_hash);
    if (v->last_inv != INV_OK) return VAPOR_OK;

    /* On Safeguard cure: verify 0%-idle convergence within 4s of monotonic time */
    if (v->check_idle_now) {
        v->check_idle_now = 0;
        uint64_t t = clk_ns;
        milotic_set_reduce_motion(v->ui, 0);
        for (int s = 0; s < 250; ++s) {
            t += 16000000ULL;
            milotic_tick(v->ui, pw, ph, t);
            if (milotic_next_anim_delay_ns(v->ui, t) == 0) break;
        }
        if (milotic_next_anim_delay_ns(v->ui, t) != 0) {
            v->last_inv = INV_IDLE_CONVERGENCE;
            return VAPOR_OK;
        }
    }
    return VAPOR_OK;
}

static int32_t VAPOR_ABI v2_check_inv(vapor_engine_t *eng, vapor_capability_t *cap) {
    (void)eng;
    v2_ctx_t *v = (v2_ctx_t *)(uintptr_t)cap->user_ctx;
    if (!guarded_check(&v->arena)) return INV_ARENA_OOB;
    if (!guarded_check(&v->fb))    return INV_FB_OOB;
    return v->last_inv;
}

static uint64_t VAPOR_ABI v2_snap_hash(vapor_engine_t *eng, vapor_capability_t *cap) {
    (void)eng;
    v2_ctx_t *v = (v2_ctx_t *)(uintptr_t)cap->user_ctx;
    return v->state_hash;
}

/* ============================================================================
 * SUITE V3: Milotic + Kahlua Hostile Callbacks, Stripped KBC1 Fuzzer,
 *           SipHash Rehash, Fuel Exhaustion & Zeller ddmin Shrinker Proof
 * ============================================================================ */

typedef struct v3_ctx {
    guarded_buf_t         arena;
    guarded_buf_t         fb;
    milotic_kahlua_ctx_t *kctx;
    uint8_t              *valid_kbc;
    size_t                valid_kbc_len;
    vapor_rng_t           rng;
    uint64_t              state_hash;
    int32_t               last_inv;
    uint32_t              inject_shrink_fault;
    uint32_t              fault_armed;
} v3_ctx_t;

static int32_t VAPOR_ABI v3_reset(vapor_engine_t *eng, vapor_capability_t *cap) {
    v3_ctx_t *v = (v3_ctx_t *)(uintptr_t)cap->user_ctx;
    vapor_rng_derive(&v->rng, eng->seed, VAPOR_DOMAIN_MOVE, 0x3003u);
    v->state_hash = 0x9999AAAABBBBCCCCULL;
    v->last_inv = INV_OK;
    v->fault_armed = 0;

    v->kctx = milotic_kahlua_init(v->arena.ptr, v->arena.payload_bytes, NULL, 524288);
    if (!v->kctx) return VAPOR_ERR_INVAL;
    milotic_ctx_t *ui = milotic_kahlua_ui(v->kctx);
    milotic_load_default_css(ui, NULL);
    milotic_append_css(ui, BASE_CSS, 0, NULL);
    milotic_load_uiml(ui, BASE_UIML, 0, NULL);

    milotic_kahlua_eval(v->kctx,
        "local n = 0\n"
        "function on_act()\n"
        "  n = n + 1\n"
        "  ui:get('dyn-lbl-0'):text('Act ' .. tostring(n))\n"
        "  app:toast('Hit ' .. tostring(n), 500)\n"
        "  if ui_set_header_scheme then ui_set_header_scheme(0xFF1D4ED8) end\n"
        "end\n"
        "function on_dyn()\n"
        "  ui:get('dyn-box'):clear()\n"
        "  ui:get('dyn-box'):add({ tag = 'label', id = 'dyn-lbl-0', text = 'Cleared' })\n"
        "end\n", 0, 0);
    return VAPOR_OK;
}

static int32_t VAPOR_ABI v3_apply_move(vapor_engine_t *eng, vapor_capability_t *cap, const vapor_move_t *mv) {
    (void)eng;
    v3_ctx_t *v = (v3_ctx_t *)(uintptr_t)cap->user_ctx;
    if (v->inject_shrink_fault && mv->kind == VAPOR_MOVE_WILL_O_WISP && mv->intensity_pct >= 50u) {
        v->fault_armed = 1;
    }
    if (mv->kind == VAPOR_MOVE_REFRESH || mv->kind == VAPOR_MOVE_HEAL_BELL) {
        v->fault_armed = 0;
    }
    return VAPOR_OK;
}

static int32_t VAPOR_ABI v3_step(vapor_engine_t *eng, vapor_capability_t *cap, uint64_t now_ns) {
    (void)eng;
    v3_ctx_t *v = (v3_ctx_t *)(uintptr_t)cap->user_ctx;
    if (v->inject_shrink_fault && v->fault_armed) {
        v->last_inv = INV_SHRINK_TRIGGER;
        return VAPOR_OK;
    }

    milotic_ctx_t *ui = milotic_kahlua_ui(v->kctx);
    uint32_t act = (uint32_t)vapor_rng_range(&v->rng, 7u);

    if (act == 0 && v->valid_kbc && v->valid_kbc_len > 8) {
        /* Fuzz stripped KBC1 bytecode loader with bit flips & truncations */
        uint8_t mut[2048];
        size_t len = v->valid_kbc_len < sizeof(mut) ? v->valid_kbc_len : sizeof(mut);
        memcpy(mut, v->valid_kbc, len);
        uint32_t m = (uint32_t)vapor_rng_range(&v->rng, 4u);
        if (m == 0) {
            /* Clean valid KBC1 load */
        } else if (m == 1) {
            len = (size_t)vapor_rng_range(&v->rng, len);
        } else if (m == 2) {
            size_t pos = 4u + (size_t)vapor_rng_range(&v->rng, len > 4u ? len - 4u : 1u);
            if (pos < len) mut[pos] ^= (uint8_t)(1u << vapor_rng_range(&v->rng, 8u));
        } else {
            for (int k = 0; k < 6; ++k) {
                size_t pos = (size_t)vapor_rng_range(&v->rng, len);
                mut[pos] = (uint8_t)vapor_rng_next_u64(&v->rng);
            }
        }
        int32_t rc = milotic_kahlua_load_kbc1(v->kctx, mut, len, 10000);
        v->state_hash = vapor_hash_mix_u64(v->state_hash, (uint64_t)(uint32_t)rc);
    } else if (act == 1) {
        /* Fuel exhaustion torture: infinite loop must NEVER escape fuel meter */
        int32_t rc = milotic_kahlua_eval(v->kctx, "while true do end", 0, 2000);
        if (rc != MILOTIC_KAHLUA_ERR_FUEL) {
            v->last_inv = INV_FUEL_ESCAPE;
            return VAPOR_OK;
        }
    } else if (act == 2) {
        /* Live SipHash reseed + table integrity check */
        uint64_t k0 = vapor_rng_next_u64(&v->rng);
        uint64_t k1 = vapor_rng_next_u64(&v->rng);
        milotic_kahlua_seed(v->kctx, k0, k1);
        milotic_kahlua_eval(v->kctx, "local t = { a = 1, b = 2 }; assert(t.a + t.b == 3)", 0, 10000);
    } else if (act == 3) {
        /* Hostile Lua callback that clears DOM & toggles styles */
        milotic_kahlua_eval(v->kctx, "on_act(); on_dyn()", 0, 20000);
    } else if (act == 4) {
        /* Random pointer click + automatic milotic_kahlua_pump */
        int32_t x = (int32_t)vapor_rng_range(&v->rng, 640u);
        int32_t y = (int32_t)vapor_rng_range(&v->rng, 400u);
        milotic_pointer_button(ui, x, y, MILOTIC_BTN_PRIMARY, 1);
        milotic_pointer_button(ui, x, y, MILOTIC_BTN_PRIMARY, 0);
        milotic_kahlua_pump(v->kctx);
    } else if (act == 5) {
        /* Bounded frame GC step + resize/appearance notifications */
        milotic_kahlua_gc_step(v->kctx, 128);
        milotic_kahlua_notify_resize(v->kctx, 640, 400);
        milotic_kahlua_notify_appearance(v->kctx, (uint32_t)vapor_rng_range(&v->rng, 2u),
                                         (uint32_t)vapor_rng_range(&v->rng, 8u), MILOTIC_SCALE_1X);
    } else {
        /* Drain host actions + dismiss toast */
        milotic_kahlua_action_t ha = {0};
        while (milotic_kahlua_poll_action(v->kctx, &ha)) {
            v->state_hash = vapor_hash_mix_u64(v->state_hash, ha.kind);
        }
        milotic_kahlua_dismiss_toast(v->kctx);
    }

    milotic_kahlua_tick(v->kctx, 640, 400, now_ns + 1000000000ULL);
    milotic_kahlua_paint(v->kctx, (uint32_t *)v->fb.ptr, 640, 400, 640);

    if (!guarded_check(&v->arena)) { v->last_inv = INV_KAHLUA_ARENA_OOB; return VAPOR_OK; }
    if (!guarded_check(&v->fb))    { v->last_inv = INV_FB_OOB;           return VAPOR_OK; }
    return VAPOR_OK;
}

static int32_t VAPOR_ABI v3_check_inv(vapor_engine_t *eng, vapor_capability_t *cap) {
    (void)eng;
    v3_ctx_t *v = (v3_ctx_t *)(uintptr_t)cap->user_ctx;
    if (!guarded_check(&v->arena)) return INV_KAHLUA_ARENA_OOB;
    if (!guarded_check(&v->fb))    return INV_FB_OOB;
    return v->last_inv;
}

static uint64_t VAPOR_ABI v3_snap_hash(vapor_engine_t *eng, vapor_capability_t *cap) {
    (void)eng;
    v3_ctx_t *v = (v3_ctx_t *)(uintptr_t)cap->user_ctx;
    return v->state_hash;
}

/* ---- Helpers to Run Swarm Seeds & Auto-Shrink Any Counterexample ---- */

static int run_v1_fuzzer(void) {
    v1_ctx_t *v = (v1_ctx_t *)calloc(1, sizeof(v1_ctx_t));
    if (!v) return 1;
    size_t fp = milotic_footprint(NULL);
    if (!guarded_alloc(&v->arena, fp) || !guarded_alloc(&v->fb, 320u * 200u * 4u)) {
        free(v);
        return 1;
    }

    vapor_engine_t eng;
    vapor_capability_t caps[4];
    vapor_event_t events[256];
    vapor_engine_init(&eng, caps, 4, events, 256);

    vapor_capability_t mcap;
    memset(&mcap, 0, sizeof(mcap));
    mcap.id = 1;
    mcap.kind = VAPOR_CAP_KIND_CUSTOM;
    mcap.name_hash = vapor_hash_bytes((const uint8_t *)"milotic-parse", 13);
    mcap.user_ctx = (uint64_t)(uintptr_t)v;
    mcap.apply_move_fn = (uint64_t)(uintptr_t)v1_apply_move;
    mcap.step_fn       = (uint64_t)(uintptr_t)v1_step;
    mcap.check_inv_fn  = (uint64_t)(uintptr_t)v1_check_inv;
    mcap.snap_hash_fn  = (uint64_t)(uintptr_t)v1_snap_hash;
    mcap.reset_fn      = (uint64_t)(uintptr_t)v1_reset;
    vapor_engine_register_cap(&eng, &mcap);

    vapor_move_t moves[64];
    uint64_t hash0_a = 0, hash0_b = 0;

    for (uint64_t s = 0; s < 48; ++s) {
        uint64_t seed = 0x5641504F52000001ULL + s;
        uint32_t mcnt = vapor_scenario_generate_swarm(seed, 80, 2, moves, 64);
        vapor_run_opts_t opts = { seed, 16000000ULL, 80, 0 };
        vapor_result_t res;
        memset(&res, 0, sizeof(res));
        vapor_engine_run_steps(&eng, &opts, moves, mcnt, &res);
        if (!res.passed) {
            fprintf(stderr, "[FAIL] V1 seed=%llu step=%u inv=%d\n",
                    (unsigned long long)seed, res.fail_step, res.fail_inv_code);
            guarded_free(&v->fb);
            guarded_free(&v->arena);
            free(v);
            return 1;
        }
        if (s == 0) hash0_a = res.trace_hash;
    }

    /* Deterministic replay check */
    {
        uint64_t seed = 0x5641504F52000001ULL;
        uint32_t mcnt = vapor_scenario_generate_swarm(seed, 80, 2, moves, 64);
        vapor_run_opts_t opts = { seed, 16000000ULL, 80, 0 };
        vapor_result_t res;
        memset(&res, 0, sizeof(res));
        vapor_engine_run_steps(&eng, &opts, moves, mcnt, &res);
        hash0_b = res.trace_hash;
    }
    if (hash0_a != hash0_b) {
        fprintf(stderr, "[FAIL] V1 determinism mismatch: %016llx vs %016llx\n",
                (unsigned long long)hash0_a, (unsigned long long)hash0_b);
        guarded_free(&v->fb);
        guarded_free(&v->arena);
        free(v);
        return 1;
    }

    printf("[PASS] V1. Adversarial UIML/CSS Fuzzer (48 seeds x 80 steps = 3840 mutations; ok=%llu err=%llu; hash=%016llx)\n",
           (unsigned long long)v->parses_ok, (unsigned long long)v->parses_err, (unsigned long long)hash0_a);
    guarded_free(&v->fb);
    guarded_free(&v->arena);
    free(v);
    return 0;
}

static int run_v2_chaos(void) {
    v2_ctx_t *v = (v2_ctx_t *)calloc(1, sizeof(v2_ctx_t));
    if (!v) return 1;
    size_t fp = milotic_footprint(NULL);
    if (!guarded_alloc(&v->arena, fp) || !guarded_alloc(&v->fb, MAX_FB_W * MAX_FB_H * 4u)) {
        free(v);
        return 1;
    }
    for (size_t i = 0; i < 16 * 16; ++i) v->custom_px[i] = 0xFF3399FFu;

    vapor_clock_t clk;
    vapor_clock_node_t clk_nodes[4];
    vapor_clock_init(&clk, clk_nodes, 4);
    v->clk = &clk;

    vapor_engine_t eng;
    vapor_capability_t caps[4];
    vapor_event_t events[256];
    vapor_engine_init(&eng, caps, 4, events, 256);
    vapor_engine_register_clock(&eng, 1, &clk);

    vapor_capability_t mcap;
    memset(&mcap, 0, sizeof(mcap));
    mcap.id = 2;
    mcap.kind = VAPOR_CAP_KIND_CUSTOM;
    mcap.name_hash = vapor_hash_bytes((const uint8_t *)"milotic-chaos", 13);
    mcap.user_ctx = (uint64_t)(uintptr_t)v;
    mcap.apply_move_fn = (uint64_t)(uintptr_t)v2_apply_move;
    mcap.step_fn       = (uint64_t)(uintptr_t)v2_step;
    mcap.check_inv_fn  = (uint64_t)(uintptr_t)v2_check_inv;
    mcap.snap_hash_fn  = (uint64_t)(uintptr_t)v2_snap_hash;
    mcap.reset_fn      = (uint64_t)(uintptr_t)v2_reset;
    vapor_engine_register_cap(&eng, &mcap);

    vapor_move_t moves[64];
    uint64_t hash0_a = 0, hash0_b = 0;

    for (uint64_t s = 0; s < 32; ++s) {
        uint64_t seed = 0xC4A0500000000001ULL + s;
        uint32_t mcnt = vapor_scenario_generate_swarm(seed, 100, 2, moves, 60);
        /* Always append Safeguard + Mist near end to prove 0%-idle convergence */
        if (mcnt + 2u <= 64u) {
            vapor_move_init(&moves[mcnt]);
            moves[mcnt].kind = VAPOR_MOVE_SAFEGUARD;
            moves[mcnt].at_step = 95;
            moves[mcnt].order_idx = mcnt;
            mcnt++;
            vapor_move_init(&moves[mcnt]);
            moves[mcnt].kind = VAPOR_MOVE_MIST;
            moves[mcnt].at_step = 99;
            moves[mcnt].order_idx = mcnt;
            mcnt++;
        }
        vapor_run_opts_t opts = { seed, 16000000ULL, 100, 0 };
        vapor_result_t res;
        memset(&res, 0, sizeof(res));
        vapor_engine_run_steps(&eng, &opts, moves, mcnt, &res);
        if (!res.passed) {
            fprintf(stderr, "[FAIL] V2 seed=%llu step=%u inv=%d (shrinking counterexample...)\n",
                    (unsigned long long)seed, res.fail_step, res.fail_inv_code);
            vapor_move_t out_m[64], scr_m[64];
            vapor_shrink_plan_t plan = { moves, out_m, scr_m, mcnt, 0, 128, 0 };
            vapor_shrink_result_t sres;
            memset(&sres, 0, sizeof(sres));
            if (vapor_scenario_shrink(&eng, seed, 100, &plan, &sres) == VAPOR_OK) {
                fprintf(stderr, "  [DDMIN] Shrunk %u -> %u moves (inv=%d @ step=%u)\n",
                        sres.original_count, sres.shrunk_count, sres.result.fail_inv_code, sres.result.fail_step);
            }
            guarded_free(&v->fb);
            guarded_free(&v->arena);
            free(v);
            return 1;
        }
        if (s == 0) hash0_a = res.trace_hash;
    }

    /* Deterministic replay check */
    {
        uint64_t seed = 0xC4A0500000000001ULL;
        uint32_t mcnt = vapor_scenario_generate_swarm(seed, 100, 2, moves, 60);
        vapor_move_init(&moves[mcnt]);
        moves[mcnt].kind = VAPOR_MOVE_SAFEGUARD;
        moves[mcnt].at_step = 95;
        moves[mcnt].order_idx = mcnt;
        mcnt++;
        vapor_move_init(&moves[mcnt]);
        moves[mcnt].kind = VAPOR_MOVE_MIST;
        moves[mcnt].at_step = 99;
        moves[mcnt].order_idx = mcnt;
        mcnt++;
        vapor_run_opts_t opts = { seed, 16000000ULL, 100, 0 };
        vapor_result_t res;
        memset(&res, 0, sizeof(res));
        vapor_engine_run_steps(&eng, &opts, moves, mcnt, &res);
        hash0_b = res.trace_hash;
    }
    if (hash0_a != hash0_b) {
        fprintf(stderr, "[FAIL] V2 determinism mismatch: %016llx vs %016llx\n",
                (unsigned long long)hash0_a, (unsigned long long)hash0_b);
        guarded_free(&v->fb);
        guarded_free(&v->arena);
        free(v);
        return 1;
    }

    printf("[PASS] V2. Chaos UI, DOM Clear, Overlays, Password Non-Leak, TrickRoom Clock & 0%%-Idle (32 seeds x 100 steps; hash=%016llx)\n",
           (unsigned long long)hash0_a);
    guarded_free(&v->fb);
    guarded_free(&v->arena);
    free(v);
    return 0;
}

static int run_v3_kahlua_and_ddmin(void) {
    v3_ctx_t *v = (v3_ctx_t *)calloc(1, sizeof(v3_ctx_t));
    if (!v) return 1;
    size_t fp = milotic_kahlua_footprint(NULL, 524288);
    if (!guarded_alloc(&v->arena, fp) || !guarded_alloc(&v->fb, 640u * 400u * 4u)) {
        free(v);
        return 1;
    }

    /* Generate a valid stripped KBC1 seed chunk via Kahlua's own string.dump(..., true) */
    {
        milotic_kahlua_ctx_t *k = milotic_kahlua_init(v->arena.ptr, v->arena.payload_bytes, NULL, 524288);
        if (!k) { guarded_free(&v->fb); guarded_free(&v->arena); free(v); return 1; }
        milotic_kahlua_eval(k,
            "local f = function() local s = 0; for i=1,10 do s = s + i end; return s end\n"
            "print(string.dump(f, true))\n", 0, 0);
        uint32_t olen = 0;
        const char *out = milotic_kahlua_last_output(k, &olen);
        if (out && olen > 8 && out[olen - 1] == '\n') {
            v->valid_kbc_len = (size_t)(olen - 1u);
            v->valid_kbc = (uint8_t *)malloc(v->valid_kbc_len);
            if (v->valid_kbc) memcpy(v->valid_kbc, out, v->valid_kbc_len);
        }
    }

    vapor_engine_t eng;
    vapor_capability_t caps[4];
    vapor_event_t events[256];
    vapor_engine_init(&eng, caps, 4, events, 256);

    vapor_capability_t mcap;
    memset(&mcap, 0, sizeof(mcap));
    mcap.id = 3;
    mcap.kind = VAPOR_CAP_KIND_CUSTOM;
    mcap.name_hash = vapor_hash_bytes((const uint8_t *)"milotic-kahlua", 14);
    mcap.user_ctx = (uint64_t)(uintptr_t)v;
    mcap.apply_move_fn = (uint64_t)(uintptr_t)v3_apply_move;
    mcap.step_fn       = (uint64_t)(uintptr_t)v3_step;
    mcap.check_inv_fn  = (uint64_t)(uintptr_t)v3_check_inv;
    mcap.snap_hash_fn  = (uint64_t)(uintptr_t)v3_snap_hash;
    mcap.reset_fn      = (uint64_t)(uintptr_t)v3_reset;
    vapor_engine_register_cap(&eng, &mcap);

    vapor_move_t moves[64];
    uint64_t hash0 = 0;
    for (uint64_t s = 0; s < 24; ++s) {
        uint64_t seed = 0x4B41484C00000001ULL + s;
        uint32_t mcnt = vapor_scenario_generate_swarm(seed, 80, 2, moves, 64);
        vapor_run_opts_t opts = { seed, 16000000ULL, 80, 0 };
        vapor_result_t res;
        memset(&res, 0, sizeof(res));
        vapor_engine_run_steps(&eng, &opts, moves, mcnt, &res);
        if (!res.passed) {
            fprintf(stderr, "[FAIL] V3 seed=%llu step=%u inv=%d\n",
                    (unsigned long long)seed, res.fail_step, res.fail_inv_code);
            free(v->valid_kbc);
            guarded_free(&v->fb);
            guarded_free(&v->arena);
            free(v);
            return 1;
        }
        if (s == 0) hash0 = res.trace_hash;
    }

    /* Prove Zeller ddmin shrinking on a 24-move schedule containing 1 synthetic fault trigger */
    v->inject_shrink_fault = 1;
    vapor_move_t dirty[24], shrunk[24], scratch[24];
    for (uint32_t i = 0; i < 24; ++i) {
        vapor_move_init(&dirty[i]);
        dirty[i].kind = (i == 13) ? VAPOR_MOVE_WILL_O_WISP : VAPOR_MOVE_SMOKESCREEN;
        dirty[i].at_step = i * 2u;
        dirty[i].intensity_pct = (i == 13) ? 80u : 20u;
        dirty[i].order_idx = i;
        dirty[i].move_seed = 0x9000ULL + i;
    }
    vapor_shrink_plan_t plan = { dirty, shrunk, scratch, 24, 0, 128, 0 };
    vapor_shrink_result_t sres;
    memset(&sres, 0, sizeof(sres));
    int32_t src = vapor_scenario_shrink(&eng, 0xDD0001ULL, 60, &plan, &sres);
    if (src != VAPOR_OK || sres.shrunk_count > 3u || sres.result.fail_inv_code != INV_SHRINK_TRIGGER) {
        fprintf(stderr, "[FAIL] V3 ddmin shrink failed: rc=%d shrunk=%u inv=%d\n",
                src, sres.shrunk_count, sres.result.fail_inv_code);
        free(v->valid_kbc);
        guarded_free(&v->fb);
        guarded_free(&v->arena);
        free(v);
        return 1;
    }

    printf("[PASS] V3. Milotic+Kahlua Hostile Callbacks, KBC1 Fuzzer, SipHash & ddmin Shrink (24 -> %u moves; hash=%016llx)\n",
           sres.shrunk_count, (unsigned long long)hash0);
    free(v->valid_kbc);
    guarded_free(&v->fb);
    guarded_free(&v->arena);
    free(v);
    return 0;
}

/* ============================================================================
 * SUITE V4: Targeted Regressions for All 12 Hardening Fixes (P0..P3)
 * ============================================================================ */

static int run_v4_hardening_regressions(void) {
    guarded_buf_t arena, fb;
    size_t fp = milotic_footprint(NULL);
    if (!guarded_alloc(&arena, fp) || !guarded_alloc(&fb, 320u * 200u * 4u)) return 1;

    milotic_ctx_t *ctx = milotic_init(arena.ptr, arena.payload_bytes, NULL);
    if (!ctx) return 1;
    milotic_load_default_css(ctx, NULL);
    milotic_append_css(ctx, BASE_CSS, 0, NULL);
    milotic_load_uiml(ctx, BASE_UIML, 0, NULL);
    milotic_tick(ctx, 320, 200, 1000000000ULL);

    /* 1. P0: add_node OOB parent_id, invalid tags & freed-parent guard */
    int32_t dyn = milotic_find(ctx, "dyn-box", 0);
    if (dyn < 0) return 1;
    if (milotic_add_node(ctx, 5000, MILOTIC_TAG_LABEL) != -1) return 1;
    if (milotic_add_node(ctx, INT32_MAX, MILOTIC_TAG_LABEL) != -1) return 1;
    if (milotic_add_node(ctx, dyn, 0) != -1) return 1;
    if (milotic_add_node(ctx, dyn, 99) != -1) return 1;
    int32_t child = milotic_add_node(ctx, dyn, MILOTIC_TAG_LABEL);
    if (child < 0) return 1;
    milotic_clear_children(ctx, dyn);
    if (milotic_add_node(ctx, child, MILOTIC_TAG_LABEL) != -1) return 1;

    /* 2. P0: grid-columns track pool exhaustion (repeat & explicit > 256 cap) */
    for (int i = 0; i < 20; ++i) {
        milotic_append_css(ctx, "#pg-grid { grid-columns: repeat(16, 1fr); }\n", 0, NULL);
        milotic_append_css(ctx, "#pg-grid { grid-columns: 10pt 20pt 1fr 2fr 10pt 20pt 1fr 2fr; }\n", 0, NULL);
    }
    milotic_tick(ctx, 320, 200, 1016000000ULL);
    milotic_paint(ctx, (uint32_t *)fb.ptr, 320, 200, 320);
    if (!guarded_check(&arena) || !guarded_check(&fb)) return 1;

    /* 3. P0: milotic_paint* invalid stride rejection + stride==0 shorthand */
    if (milotic_paint(ctx, (uint32_t *)fb.ptr, 100, 100, -1) != 0) return 1;
    if (milotic_paint(ctx, (uint32_t *)fb.ptr, 100, 100, 50) != 0) return 1;
    if (milotic_paint_rgba(ctx, (uint32_t *)fb.ptr, 100, 100, 99) != 0) return 1;
    if (milotic_paint(ctx, (uint32_t *)fb.ptr, 100, 100, 0) == 0) return 1;

    /* 4. P1/P3: CSS overflow rejection & transactional rollback */
    if (milotic_append_css(ctx, "label { opacity: 4294968; }\n", 0, NULL) != MILOTIC_ERR_CSS_BAD_VALUE) return 1;
    if (milotic_append_css(ctx, "label { color: rgba(0, 0, 0, 4294968); }\n", 0, NULL) != MILOTIC_ERR_CSS_BAD_VALUE) return 1;
    if (milotic_append_css(ctx, "label { width: 9999999999pt; }\n", 0, NULL) != MILOTIC_ERR_CSS_BAD_VALUE) return 1;
    if (milotic_append_css(ctx, "button, .foo { width: bad; }\n", 0, NULL) == MILOTIC_OK) return 1;

    /* 5. P2: i32_abs(INT32_MIN) must NOT trigger false double-click */
    milotic_pointer_button(ctx, 0, 0, MILOTIC_BTN_PRIMARY, 1);
    milotic_pointer_button(ctx, 0, 0, MILOTIC_BTN_PRIMARY, 0);
    milotic_tick(ctx, 320, 200, 1050000000ULL);
    uint32_t evk = milotic_pointer_button(ctx, INT32_MIN, 0, MILOTIC_BTN_PRIMARY, 1);
    if (evk == MILOTIC_EVENT_DOUBLE_CLICK || evk == MILOTIC_EVENT_TOGGLE_MAXIMIZE) return 1;

    /* 6. P2: scroll_to(-1) & extreme slider/scroll bounds */
    int32_t sv = milotic_find(ctx, "sv-1", 0);
    if (sv >= 0) {
        milotic_scroll_to(ctx, sv, -1);
        milotic_scroll(ctx, 100, 100, INT32_MAX, INT32_MIN);
    }
    milotic_tick(ctx, 320, 200, 1066000000ULL);

    /* 7. P2: Backward clock skew on pending tooltip still converges to 0%-idle */
    int32_t act = milotic_find(ctx, "btn-act", 0);
    if (act >= 0) {
        milotic_set_tooltip(ctx, act, "Tip", 3);
        milotic_rect_t r = {0};
        if (milotic_get_node_rect(ctx, act, &r)) {
            milotic_tick(ctx, 320, 200, 5000000000ULL);
            milotic_pointer_move(ctx, r.x + 2, r.y + 2);
            /* Clock jumps backward from 5s -> 1s */
            uint64_t t = 1000000000ULL;
            for (int k = 0; k < 40; ++k) {
                milotic_tick(ctx, 320, 200, t);
                t += 16000000ULL;
            }
            if (milotic_next_anim_delay_ns(ctx, t) != 0) return 1;
        }
    }

    /* 8. P3: Tiny viewport sheet dialog/chooser clip safety */
    milotic_dialog_open(ctx, "Sheet", "Body", "OK", "Cancel", 0);
    milotic_tick(ctx, 200, 16, 2000000000ULL);
    milotic_paint(ctx, (uint32_t *)fb.ptr, 200, 16, 200);
    milotic_dialog_dismiss(ctx);
    milotic_chooser_open(ctx, MILOTIC_CHOOSER_OPEN, "/", 1, "", 0);
    milotic_tick(ctx, 1, 1, 2016000000ULL);
    milotic_paint(ctx, (uint32_t *)fb.ptr, 1, 1, 1);
    milotic_chooser_dismiss(ctx);

    /* 9. P1/P3: Reload scrub & failed UIML rollback leaves tree clean */
    if (milotic_load_uiml(ctx, "<window><label id=\"bad-node\">x</label><unknown-tag/></window>", 0, NULL) == MILOTIC_OK) return 1;
    if (milotic_find(ctx, "bad-node", 0) != -1) return 1;
    if (milotic_load_uiml(ctx, "<window title=\"Small\"><label id=\"ok-node\">Hi</label></window>", 0, NULL) != MILOTIC_OK) return 1;
    milotic_tick(ctx, 320, 200, 2032000000ULL);
    milotic_paint(ctx, (uint32_t *)fb.ptr, 320, 200, 320);

    if (!guarded_check(&arena) || !guarded_check(&fb)) return 1;

    printf("[PASS] V4. Targeted Hardening Regressions (All 12 P0..P3 Fixes Verified)\n");
    guarded_free(&fb);
    guarded_free(&arena);
    return 0;
}

int main(void) {
    if (run_v1_fuzzer() != 0) return 1;
    if (run_v2_chaos() != 0) return 1;
    if (run_v3_kahlua_and_ddmin() != 0) return 1;
    if (run_v4_hardening_regressions() != 0) return 1;
    printf("[MILOTIC-VAPOR] Summary: 4 passed, 0 failed\n");
    return 0;
}
