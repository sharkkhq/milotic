/* ============================================================================
 * milotic.h — Portable, Zero-Malloc, OS-Agnostic C ABI for Milotic UI Toolkit
 *
 * Milotic provides:
 *   - Strict single-pass UIML v1 parser (zero HTML5 quirks)
 *   - Scoped Flex/Grid CSS v1 engine + 12-bit linear-light Pantheon tokens
 *   - Embedded canonical Pantheon default stylesheet (milotic_load_default_css)
 *   - Deterministic 2-phase (4 linear O(N) sweeps) height-for-width layout
 *   - 12-bit linear-light SDF/shadow/font/VEX renderer with MIT icon fallbacks
 *   - AppKit press-tracking, smooth scroller, 2D wheel, clipboard & overlays
 *
 * Freestanding: zero libc calls, zero OS syscalls, zero global mutable state.
 * License: MIT
 * ============================================================================ */

#ifndef MILOTIC_H
#define MILOTIC_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_WIN32) && defined(__x86_64__)
#define MILOTIC_ABI __attribute__((sysv_abi))
#else
#define MILOTIC_ABI
#endif

typedef struct milotic_ctx milotic_ctx_t;

/* ---- Status / Error Codes ---- */
enum {
    MILOTIC_OK                 = 0,
    MILOTIC_ERR_INVALID_ARG    = 1,
    MILOTIC_ERR_SIZE_LIMIT     = 2,
    MILOTIC_ERR_BOM            = 3,
    MILOTIC_ERR_BARE_CR        = 4,
    MILOTIC_ERR_SYNTAX         = 5,
    MILOTIC_ERR_UNKNOWN_TAG    = 6,
    MILOTIC_ERR_UNCLOSED_TAG   = 7,
    MILOTIC_ERR_MISMATCHED_TAG = 8,
    MILOTIC_ERR_UNQUOTED_ATTR  = 9,
    MILOTIC_ERR_DUPLICATE_ATTR = 10,
    MILOTIC_ERR_INVALID_ENTITY = 11,
    MILOTIC_ERR_UNEXPECTED_TXT = 12,
    MILOTIC_ERR_MAX_DEPTH      = 13,
    MILOTIC_ERR_MAX_NODES      = 14,
    MILOTIC_ERR_MAX_CLASSES    = 15, /* reserved; no per-node class limit */
    MILOTIC_ERR_TRAILING       = 16,
    MILOTIC_ERR_OUT_OF_STRINGS = 17,
    MILOTIC_ERR_CSS_FORB_SEL   = 18,
    MILOTIC_ERR_CSS_FORB_AT    = 19,
    MILOTIC_ERR_CSS_UNK_PROP   = 20,
    MILOTIC_ERR_CSS_BAD_VALUE  = 21,
    MILOTIC_ERR_CSS_MAX_RULES  = 22,
    MILOTIC_ERR_CSS_MAX_DECLS  = 23,
    MILOTIC_ERR_CSS_MAX_TOKENS = 24,
    MILOTIC_ERR_NOT_FOUND      = 25,
    MILOTIC_ERR_DUPLICATE_ID   = 26,
    MILOTIC_ERR_CSS_NAMES      = 27,
    MILOTIC_ERR_REACTION       = 28,
    MILOTIC_ERR_DUPLICATE_HANDLER = 29,
    MILOTIC_ERR_SKIN_MAP       = 30,
    MILOTIC_ERR_DUPLICATE_SKIN = 31,
    MILOTIC_ERR_UNKNOWN_SKIN   = 32,
    MILOTIC_ERR_DUPLICATE_KEY  = 33,
    MILOTIC_ERR_ROW_BINDING    = 34
};

/* ---- Themes & 8 Aqua Accents ---- */
enum {
    MILOTIC_THEME_LIGHT = 0,
    MILOTIC_THEME_DARK  = 1
};

enum {
    MILOTIC_ACCENT_BLUE     = 0,
    MILOTIC_ACCENT_PURPLE   = 1,
    MILOTIC_ACCENT_PINK     = 2,
    MILOTIC_ACCENT_RED      = 3,
    MILOTIC_ACCENT_ORANGE   = 4,
    MILOTIC_ACCENT_YELLOW   = 5,
    MILOTIC_ACCENT_GREEN    = 6,
    MILOTIC_ACCENT_GRAPHITE = 7
};

/* ---- Q16.16 Scale & Text Scale ---- */
enum {
    MILOTIC_SCALE_1X = 65536u,
    MILOTIC_SCALE_2X = 131072u
};

/* ---- Frame Tick Status Flags (returned by milotic_tick) ---- */
enum {
    MILOTIC_FRAME_REDRAW         = 1u << 0,
    MILOTIC_FRAME_ANIMATING      = 1u << 1,
    MILOTIC_FRAME_CURSOR_CHANGED = 1u << 2
};

/* ---- Host Platform Policy ---- */
enum {
    MILOTIC_HOST_SUPER_PRIMARY   = 1u << 0, /* macOS: Cmd+X/C/V/A & Cmd+W shortcuts */
    MILOTIC_HOST_NO_HEADER_DRAG  = 1u << 1, /* Suppress EVENT_BEGIN_MOVE / HeaderBar dblclick */
    MILOTIC_HOST_CLICK_THROUGH   = 1u << 2, /* Windows/KDE: activating click delivers to non-destructive controls */
    MILOTIC_HOST_SELECT_ON_FOCUS = 1u << 3, /* Windows/KDE: Tab-focusing text/search fields selects all text */
    MILOTIC_HOST_NATURAL_SCROLL  = 1u << 4  /* macOS: invert wheel scroll deltas */
};

enum {
    MILOTIC_CHROME_PANTHEON = 0, /* Close left, Maximize right (default) */
    MILOTIC_CHROME_NONE     = 1, /* Native OS titlebar: zero CSD window buttons */
    MILOTIC_CHROME_END      = 2, /* Right cluster: Minimize + Maximize + Close by default */
    MILOTIC_CHROME_START    = 3  /* macOS CSD: Close + Maximize on left */
};

/* Window control button ordering (for milotic_set_window_controls; matches types.WINCTRL_ORDER_*) */
enum {
    MILOTIC_WINCTRL_ORDER_CMM = 0, /* close, minimize, maximize */
    MILOTIC_WINCTRL_ORDER_MMC = 1, /* minimize, maximize, close */
    MILOTIC_WINCTRL_ORDER_CXM = 2, /* close, maximize, minimize */
    MILOTIC_WINCTRL_ORDER_XMC = 3, /* maximize, minimize, close */
    MILOTIC_WINCTRL_ORDER_MCM = 4, /* minimize, close, maximize */
    MILOTIC_WINCTRL_ORDER_XCM = 5  /* maximize, close, minimize */
};

/* ---- Input ABI: Pointer Buttons, Modifiers, Resize Edges, USB HID Page 0x07 ---- */
enum {
    MILOTIC_BTN_PRIMARY        = 1,
    MILOTIC_BTN_SECONDARY      = 2,
    MILOTIC_BTN_MIDDLE         = 3,
    MILOTIC_SCROLL_NOTCH_UNITS = 120
};

enum {
    MILOTIC_MOD_SHIFT = 0x01u,
    MILOTIC_MOD_CTRL  = 0x04u,
    MILOTIC_MOD_ALT   = 0x08u,
    MILOTIC_MOD_SUPER = 0x10u
};

enum {
    MILOTIC_EDGE_TOP    = 0x01u,
    MILOTIC_EDGE_BOTTOM = 0x02u,
    MILOTIC_EDGE_LEFT   = 0x04u,
    MILOTIC_EDGE_RIGHT  = 0x08u
};

enum {
    MILOTIC_HID_A         = 0x04u,
    MILOTIC_HID_C         = 0x06u,
    MILOTIC_HID_V         = 0x19u,
    MILOTIC_HID_W         = 0x1Au,
    MILOTIC_HID_X         = 0x1Bu,
    MILOTIC_HID_ENTER     = 0x28u,
    MILOTIC_HID_ESC       = 0x29u,
    MILOTIC_HID_BACKSPACE = 0x2Au,
    MILOTIC_HID_TAB       = 0x2Bu,
    MILOTIC_HID_SPACE     = 0x2Cu,
    MILOTIC_HID_HOME      = 0x4Au,
    MILOTIC_HID_DELETE    = 0x4Cu,
    MILOTIC_HID_END       = 0x4Du,
    MILOTIC_HID_RIGHT     = 0x4Fu,
    MILOTIC_HID_LEFT      = 0x50u,
    MILOTIC_HID_DOWN      = 0x51u,
    MILOTIC_HID_UP        = 0x52u
};

/* ---- Cursor IDs (returned by milotic_cursor) ---- */
enum {
    MILOTIC_CURSOR_DEFAULT       = 0,
    MILOTIC_CURSOR_POINTER       = 1,
    MILOTIC_CURSOR_TEXT          = 2,
    MILOTIC_CURSOR_MOVE          = 3,
    MILOTIC_CURSOR_RESIZE_EW     = 4,
    MILOTIC_CURSOR_RESIZE_NS     = 5,
    MILOTIC_CURSOR_RESIZE_NW     = 6,
    MILOTIC_CURSOR_RESIZE_NE     = 7,
    MILOTIC_CURSOR_GRAB          = 8,
    MILOTIC_CURSOR_GRABBING      = 9,
    MILOTIC_CURSOR_CROSSHAIR     = 10,
    MILOTIC_CURSOR_COPY          = 11,
    MILOTIC_CURSOR_NOT_ALLOWED   = 12,
    MILOTIC_CURSOR_WAIT          = 13,
    MILOTIC_CURSOR_PROGRESS      = 14,
    MILOTIC_CURSOR_HELP          = 15,
    MILOTIC_CURSOR_ALIAS         = 16,
    MILOTIC_CURSOR_CELL          = 17,
    MILOTIC_CURSOR_CONTEXT_MENU  = 18,
    MILOTIC_CURSOR_NO_DROP       = 19,
    MILOTIC_CURSOR_ALL_SCROLL    = 20,
    MILOTIC_CURSOR_VERTICAL_TEXT = 21,
    MILOTIC_CURSOR_ZOOM_IN       = 22,
    MILOTIC_CURSOR_ZOOM_OUT      = 23,
    MILOTIC_CURSOR_CUSTOM_BASE   = 32,
    MILOTIC_CURSOR_MAX_SLOTS     = 128
};

/* Custom hardware cursor image descriptor (32 bytes, layout=c; premultiplied ARGB8888) */
typedef struct milotic_cursor_image {
    const uint32_t *pixels;
    uint32_t        width;
    uint32_t        height;
    int32_t         hot_x;
    int32_t         hot_y;
    uint32_t        cursor_id;
    uint32_t        _pad0;
} milotic_cursor_image_t;

/* ---- UIML Widget Tags (for milotic_add_node) ---- */
enum {
    MILOTIC_TAG_NONE         = 0,
    MILOTIC_TAG_WINDOW       = 1,
    MILOTIC_TAG_HEADER_BAR   = 2,
    MILOTIC_TAG_BACK_BUTTON  = 3,
    MILOTIC_TAG_BOX          = 4,
    MILOTIC_TAG_GRID         = 5,
    MILOTIC_TAG_SPLIT_PANE   = 6,
    MILOTIC_TAG_STACK        = 7,
    MILOTIC_TAG_SCROLL_VIEW  = 8,
    MILOTIC_TAG_LIST_BOX     = 9,
    MILOTIC_TAG_OVERLAY      = 10,
    MILOTIC_TAG_BUTTON       = 11,
    MILOTIC_TAG_MODE_BUTTONS = 12,
    MILOTIC_TAG_SWITCH       = 13,
    MILOTIC_TAG_CHECK_BOX    = 14,
    MILOTIC_TAG_RADIO_BUTTON = 15,
    MILOTIC_TAG_TEXT_FIELD   = 16,
    MILOTIC_TAG_SEARCH_FIELD = 17,
    MILOTIC_TAG_SLIDER       = 18,
    MILOTIC_TAG_SPIN_BUTTON  = 19,
    MILOTIC_TAG_LABEL        = 20,
    MILOTIC_TAG_PROGRESS_BAR = 21,
    MILOTIC_TAG_ICON         = 22,
    MILOTIC_TAG_VECTOR       = 23,
    MILOTIC_TAG_CANVAS       = 24,
    MILOTIC_TAG_VIEWPORT_3D  = 25,
    MILOTIC_TAG_MAIN         = 26,
    MILOTIC_TAG_NAV          = 27,
    MILOTIC_TAG_SECTION      = 28,
    MILOTIC_TAG_ASIDE        = 29,
    MILOTIC_TAG_FOOTER       = 30,
    MILOTIC_TAG_RANGE_2D     = 31
};

/* ---- <viewport-3d> Present Modes (matches types.PRESENT_MODE_*) ---- */
enum {
    MILOTIC_PRESENT_MODE_VSYNC   = 0,
    MILOTIC_PRESENT_MODE_MAILBOX = 1
};

/* Input was applied but its notification did not fit. Drain pending events before sending more. */
#define MILOTIC_EVENT_QUEUE_FULL UINT32_MAX
#define MILOTIC_EVENT_BINDING_ERROR (UINT32_MAX - 1u)

/* ---- Event Kinds (returned by input calls & milotic_poll_event) ---- */
enum {
    MILOTIC_EVENT_FOCUS = 32,
    MILOTIC_EVENT_BLUR = 33,
    MILOTIC_EVENT_MOUNT = 34,
    MILOTIC_EVENT_UNMOUNT = 35,
    MILOTIC_EVENT_KEY_DOWN = 36,
    MILOTIC_EVENT_KEY_UP = 37,
    MILOTIC_EVENT_POINTER_DOWN = 38,
    MILOTIC_EVENT_POINTER_UP = 39,
    MILOTIC_EVENT_POINTER_MOVE = 40,
    MILOTIC_EVENT_POINTER_ENTER = 41,
    MILOTIC_EVENT_POINTER_LEAVE = 42,
    MILOTIC_EVENT_SCROLL = 43,
    MILOTIC_EVENT_RESIZE = 44,
    MILOTIC_EVENT_DRAG_START = 45,
    MILOTIC_EVENT_DRAG_OVER = 46,
    MILOTIC_EVENT_SELECT = 47,
    MILOTIC_EVENT_DROP = 48,
    MILOTIC_EVENT_NONE            = 0,
    MILOTIC_EVENT_CLICK           = 1,
    MILOTIC_EVENT_TOGGLE          = 2,
    MILOTIC_EVENT_CHANGE          = 3,
    MILOTIC_EVENT_INPUT           = 4,
    MILOTIC_EVENT_SUBMIT          = 5,
    MILOTIC_EVENT_CLOSE_REQUESTED = 6,
    MILOTIC_EVENT_TOGGLE_MAXIMIZE = 7,
    MILOTIC_EVENT_BEGIN_MOVE      = 8,
    MILOTIC_EVENT_BEGIN_RESIZE    = 9,
    MILOTIC_EVENT_DOUBLE_CLICK    = 10,
    MILOTIC_EVENT_CONTEXT_MENU    = 11,
    MILOTIC_EVENT_MENU_ITEM       = 12,
    MILOTIC_EVENT_DIALOG_CONFIRM  = 13,
    MILOTIC_EVENT_MINIMIZE_REQ    = 14,
    MILOTIC_EVENT_CLIPBOARD_COPY  = 15,
    MILOTIC_EVENT_CLIPBOARD_PASTE = 16,
    MILOTIC_EVENT_KEY_ACCEL       = 17,
    MILOTIC_EVENT_CHOOSER_NAV     = 18,
    MILOTIC_EVENT_CHOOSER_CONFIRM   = 19,
    MILOTIC_EVENT_CHOOSER_CANCEL    = 20,
    MILOTIC_EVENT_DIALOG_CANCEL     = 21,
    MILOTIC_EVENT_IME_PREEDIT       = 22,
    MILOTIC_EVENT_IME_COMMIT        = 23,
    MILOTIC_EVENT_DROP_FILES        = 24,
    MILOTIC_EVENT_FILE_DIALOG_REQ   = 25,
    MILOTIC_EVENT_FILE_DIALOG_DONE  = 26
};

/* ---- Accessibility (A11y) Roles, States & Actions (matches types.A11Y_*) ---- */
enum {
    MILOTIC_A11Y_STATE_FOCUSED  = 1u << 0,
    MILOTIC_A11Y_STATE_CHECKED  = 1u << 1,
    MILOTIC_A11Y_STATE_DISABLED = 1u << 2,
    MILOTIC_A11Y_STATE_SELECTED = 1u << 3,
    MILOTIC_A11Y_STATE_PASSWORD = 1u << 4,
    MILOTIC_A11Y_STATE_HIDDEN   = 1u << 5,
    MILOTIC_A11Y_STATE_PRESSED  = 1u << 6,
    MILOTIC_A11Y_STATE_HOVERED  = 1u << 7,
    MILOTIC_A11Y_STATE_EXPANDED = 1u << 8,
    MILOTIC_A11Y_STATE_RTL      = 1u << 9
};

enum {
    MILOTIC_A11Y_ACTION_PRESS            = 1,
    MILOTIC_A11Y_ACTION_FOCUS            = 2,
    MILOTIC_A11Y_ACTION_INCREMENT        = 3,
    MILOTIC_A11Y_ACTION_DECREMENT        = 4,
    MILOTIC_A11Y_ACTION_SCROLL_INTO_VIEW = 5
};

enum {
    MILOTIC_FILE_DIALOG_OPEN   = 0,
    MILOTIC_FILE_DIALOG_SAVE   = 1,
    MILOTIC_FILE_DIALOG_FOLDER = 2
};

/* 88-byte accessibility node snapshot (matches types.A11yNodeInfo byte-for-byte) */
typedef struct milotic_a11y_node {
    int32_t     node_id;
    int32_t     parent_id;
    uint32_t    role;
    uint32_t    states;
    int32_t     x_pt;
    int32_t     y_pt;
    int32_t     w_pt;
    int32_t     h_pt;
    uint32_t    child_count;
    int32_t     num_value;
    int32_t     min_value;
    int32_t     max_value;
    const char *name_ptr;
    uint32_t    name_len;
    uint32_t    desc_len;
    const char *desc_ptr;
    const char *value_ptr;
    uint32_t    value_len;
    uint32_t    _pad0;
} milotic_a11y_node_t;

/* ---- Menu Flags & File Chooser Modes ---- */
enum {
    MILOTIC_MENU_FLAG_DISABLED    = 1u << 0,
    MILOTIC_MENU_FLAG_DESTRUCTIVE = 1u << 1,
    MILOTIC_MENU_FLAG_SEPARATOR   = 0x8000u
};

enum {
    MILOTIC_CHOOSER_OPEN = 0,
    MILOTIC_CHOOSER_SAVE = 1
};

/* ---- Event Handler Slots (for milotic_set_handler; matches types.HANDLER_*) ---- */
enum {
    MILOTIC_HANDLER_PRIMARY   = 0, /* legacy: widget's default action */
    MILOTIC_HANDLER_SECONDARY = 1, /* legacy: submit for text entries, drop otherwise */
    MILOTIC_HANDLER_DBLCLICK  = 2,
    MILOTIC_HANDLER_CONTEXT   = 3,
    MILOTIC_HANDLER_CLICK     = 4,
    MILOTIC_HANDLER_CHANGE    = 5,
    MILOTIC_HANDLER_TOGGLE    = 6,
    MILOTIC_HANDLER_INPUT     = 7,
    MILOTIC_HANDLER_CLOSE     = 8,
    MILOTIC_HANDLER_SUBMIT    = 9,
    MILOTIC_HANDLER_DROP      = 10,
    MILOTIC_HANDLER_FOCUS = 11,
    MILOTIC_HANDLER_BLUR = 12,
    MILOTIC_HANDLER_MOUNT = 13,
    MILOTIC_HANDLER_UNMOUNT = 14,
    MILOTIC_HANDLER_KEY_DOWN = 15,
    MILOTIC_HANDLER_KEY_UP = 16,
    MILOTIC_HANDLER_POINTER_DOWN = 17,
    MILOTIC_HANDLER_POINTER_UP = 18,
    MILOTIC_HANDLER_POINTER_MOVE = 19,
    MILOTIC_HANDLER_POINTER_ENTER = 20,
    MILOTIC_HANDLER_POINTER_LEAVE = 21,
    MILOTIC_HANDLER_SCROLL = 22,
    MILOTIC_HANDLER_RESIZE = 23,
    MILOTIC_HANDLER_DRAG_START = 24,
    MILOTIC_HANDLER_DRAG_OVER = 25,
    MILOTIC_HANDLER_SELECT = 26
};

/* ---- Placement Constants (for milotic_popover_show; matches types.PLACE_*) ---- */
enum {
    MILOTIC_PLACE_TOP          = 0,
    MILOTIC_PLACE_TOP_START    = 1,
    MILOTIC_PLACE_TOP_END      = 2,
    MILOTIC_PLACE_BOTTOM       = 3,
    MILOTIC_PLACE_BOTTOM_START = 4,
    MILOTIC_PLACE_BOTTOM_END   = 5,
    MILOTIC_PLACE_LEFT         = 6,
    MILOTIC_PLACE_LEFT_START   = 7,
    MILOTIC_PLACE_LEFT_END     = 8,
    MILOTIC_PLACE_RIGHT        = 9,
    MILOTIC_PLACE_RIGHT_START  = 10,
    MILOTIC_PLACE_RIGHT_END    = 11,
    MILOTIC_PLACE_AUTO         = 12,
    MILOTIC_PLACE_AUTO_START   = 13,
    MILOTIC_PLACE_AUTO_END     = 14,
    MILOTIC_PLACE_CENTER       = 15
};

/* ---- Stable C ABI Structs ---- */

typedef struct milotic_node_spec {
    const char *id_ptr;
    size_t id_len;
    const char *classes;
    size_t classes_len;
} milotic_node_spec_t;

typedef struct milotic_limits {
    uint32_t max_nodes;        /* 0 -> default (1024) */
    uint32_t string_arena_cap; /* 0 -> default (65536) */
    uint32_t max_rules;        /* 0 -> default (640) */
    uint32_t max_decls;        /* 0 -> default (2048) */
    uint32_t max_grid_tracks;  /* 0 -> default (256) */
    uint32_t max_graphs;       /* 0 -> default (16) */
    uint32_t font_cache_bytes; /* 0 -> default (262144) */
    uint32_t icon_scratch_cap; /* 0 -> default (131072) */
} milotic_limits_t;

typedef struct milotic_rect {
    int32_t x;
    int32_t y;
    int32_t w;
    int32_t h;
} milotic_rect_t;

/* 32-byte native pixel rect & swapchain metadata for <viewport-3d> (matches types.Viewport3DRect) */
typedef struct milotic_viewport_rect {
    int32_t  x;            /* +0x00 native pixel content left */
    int32_t  y;            /* +0x04 native pixel content top */
    int32_t  w;            /* +0x08 native pixel content width */
    int32_t  h;            /* +0x0C native pixel content height */
    uint32_t viewport_id;  /* +0x10 swapchain / viewport identifier */
    uint32_t present_mode; /* +0x14 MILOTIC_PRESENT_MODE_* */
    uint32_t visible;      /* +0x18 1 if visible & non-empty, 0 if hidden */
    uint32_t radius_px;    /* +0x1C inner corner radius in physical px */
} milotic_viewport_rect_t;

typedef struct milotic_diagnostic {
    uint32_t error_code;
    uint32_t line;
    uint32_t column;
    uint32_t byte_off;
} milotic_diagnostic_t;

typedef struct milotic_host_policy {
    uint8_t  flags;            /* MILOTIC_HOST_* bitmask (0 = Emerald/Pantheon default) */
    uint8_t  chrome_layout;    /* MILOTIC_CHROME_* (0 = Pantheon) */
    uint8_t  resize_border_pt; /* 0 = compositor outer halo; >0 = inner-border resize */
    uint8_t  window_radius_pt; /* 0 = square/compositor-masked; >0 = SDF corner alpha mask */
    uint8_t  path_sep;         /* 0 or '/' = POSIX; '\\' = Windows */
    uint8_t  _reserved0;
    uint16_t _reserved1;
} milotic_host_policy_t;

typedef struct milotic_event {
    uint32_t    kind;        /* MILOTIC_EVENT_* */
    int32_t     node_id;     /* target node id, or -1 */
    int32_t     value;       /* widget value / menu item index / byte length */
    uint32_t    aux;         /* resize EDGE_* / cut flag / modifiers */
    const char *handler_ptr; /* non-NUL-terminated handler name slice (or NULL) */
    uint32_t    handler_len;
    uint32_t    text_len;
    const char *text_ptr;    /* clipboard / input / chooser path / menu label slice (or NULL) */
} milotic_event_t;

/* ---- Multi-Slot Media Kinds & Fit Modes (matches types.MEDIA_*) ---- */
enum {
    MILOTIC_MEDIA_SLOT_NONE = 0,
    MILOTIC_MEDIA_SLOT_RGBA = 1,
    MILOTIC_MEDIA_SLOT_VEX  = 2
};

enum {
    MILOTIC_MEDIA_FIT_CONTAIN     = 0,
    MILOTIC_MEDIA_FIT_COVER       = 1,
    MILOTIC_MEDIA_FIT_CENTERED    = 2,
    MILOTIC_MEDIA_FIT_MASK        = 0x0F,
    MILOTIC_MEDIA_FIT_FLAG_FRAMED = 0x80
};

typedef struct milotic_media_slot {
    int32_t        node_id;    /* target <vector> node id */
    uint8_t        kind;       /* MILOTIC_MEDIA_SLOT_* */
    uint8_t        fit_mode;   /* MILOTIC_MEDIA_FIT_* | optional MILOTIC_MEDIA_FIT_FLAG_FRAMED */
    int16_t        tilt_deg10; /* signed tenths of a degree (-450..+450; 0 = straight) */
    uint32_t       w;          /* RGBA width in px (0 for VEX) */
    uint32_t       h;          /* RGBA height in px (0 for VEX) */
    const uint8_t *data;       /* premultiplied ARGB8888 pixels or VEX bytes */
    uint64_t       len;        /* byte length */
} milotic_media_slot_t;

typedef struct milotic_folder_peek_spec {
    uint32_t       *dst_pixels;    /* premultiplied ARGB8888 destination buffer */
    uint32_t        dst_w;         /* destination width in px */
    uint32_t        dst_h;         /* destination height in px */
    uint32_t        dst_stride_px; /* destination stride in px (>= dst_w) */
    uint32_t        dark;          /* 0 = Light, 1 = Dark */
    const uint32_t *img1_px;       /* primary photo premultiplied ARGB8888 */
    uint32_t        img1_w;
    uint32_t        img1_h;
    const uint32_t *img2_px;       /* optional secondary photo (NULL if 1-photo folder) */
    uint32_t        img2_w;
    uint32_t        img2_h;
} milotic_folder_peek_spec_t;

/* ---- First-Class Atlas Table & Declarative CSS `skin: <id>;` Skinning ---- */
enum {
    MILOTIC_ATLAS_FMT_ARGB8 = 0,
    MILOTIC_ATLAS_FMT_RGBA8 = 1
};

enum {
    MILOTIC_SKIN_NONE     = 0,
    MILOTIC_SKIN_STRETCH  = 1,
    MILOTIC_SKIN_SLICE_3H = 2,
    MILOTIC_SKIN_SLICE_9  = 3,
    MILOTIC_SKIN_SLICE_3V = 4
};

/* SkinFrame behavior flags (matches types.SKIN_F_*) */
enum {
    MILOTIC_SKIN_F_CIRCLE_CLIP = 1,
    MILOTIC_SKIN_F_UV_WRAP_X   = 2,
    MILOTIC_SKIN_F_UV_WRAP_Y   = 4,
    MILOTIC_SKIN_F_OVERLAY     = 8,
    MILOTIC_SKIN_F_ROTATE      = 16,
    MILOTIC_SKIN_REPEAT_TOP    = 32,
    MILOTIC_SKIN_REPEAT_BOTTOM = 64,
    MILOTIC_SKIN_REPEAT_LEFT   = 128,
    MILOTIC_SKIN_REPEAT_RIGHT  = 256,
    MILOTIC_SKIN_REPEAT_CENTER_X = 512,
    MILOTIC_SKIN_REPEAT_CENTER_Y = 1024,
    MILOTIC_SKIN_OMIT_CENTER   = 2048,
    MILOTIC_SKIN_F_COMPACT     = 4096 /* opt into Bifrost atlas nine-slice commands */
};

/* 24-byte atlas texture slot descriptor (matches types.AtlasSlot byte-for-byte) */
typedef struct milotic_atlas_slot {
    const uint32_t *pixels;    /* +0x00 ARGB8888 or RGBA8888 pixel buffer */
    uint32_t        width;     /* +0x08 atlas width in px */
    uint32_t        height;    /* +0x0C atlas height in px */
    uint32_t        stride_px; /* +0x10 row stride in px (>= width) */
    uint32_t        fmt;       /* +0x14 MILOTIC_ATLAS_FMT_* */
} milotic_atlas_slot_t;

/* 32-byte 9-slice / 3-slice / stretch skin descriptor (matches types.SkinFrame byte-for-byte) */
typedef struct milotic_skin_frame {
    uint16_t atlas_idx; /* +0x00 index into caller's atlases[] */
    uint8_t  mode;      /* +0x02 MILOTIC_SKIN_* */
    uint8_t  alpha;     /* +0x03 0 or 255 = opaque; 1..254 = partial alpha */
    uint16_t sx;        /* +0x04 source sub-rect X in px */
    uint16_t sy;        /* +0x06 source sub-rect Y in px */
    uint16_t sw;        /* +0x08 source sub-rect width in px */
    uint16_t sh;        /* +0x0A source sub-rect height in px */
    uint16_t inset_l;   /* +0x0C source left slice inset in px */
    uint16_t inset_t;   /* +0x0E source top slice inset in px */
    uint16_t inset_r;   /* +0x10 source right slice inset in px */
    uint16_t inset_b;   /* +0x12 source bottom slice inset in px */
    uint16_t dst_inset; /* +0x14 0 = use source insets; >0 = override destination inset px */
    uint16_t flags;     /* +0x16 MILOTIC_SKIN_F_* bitmask */
    uint32_t tint_argb; /* +0x18 optional scrim ARGB8888 drawn over skin if alpha > 0 */
    int16_t  uv_off_x;  /* +0x1C horizontal UV scroll offset in atlas px */
    int16_t  uv_off_y;  /* +0x1E vertical UV scroll offset in atlas px */
} milotic_skin_frame_t;

typedef struct milotic_skin_name {
    const char *ptr;
    uint32_t len; /* exact byte length */
    uint32_t id;  /* one-based frame index */
} milotic_skin_name_t;

/* ---- GPU Quad-Batch Primitive Kinds & Flags (matches types.QUAD_*) ---- */
enum {
    MILOTIC_QUAD_SOLID       = 0,
    MILOTIC_QUAD_ROUNDED_BOX = 1,
    MILOTIC_QUAD_TEXTURED    = 2,
    MILOTIC_QUAD_GLYPH       = 3,
    MILOTIC_QUAD_NINE_SLICE  = 4,
    MILOTIC_QUAD_SHADOW      = 5,
    MILOTIC_QUAD_CLIP_PUSH   = 6,
    MILOTIC_QUAD_CLIP_POP    = 7,
    MILOTIC_QUAD_VIEWPORT_3D = 8,
    MILOTIC_QUAD_GRADIENT_H  = 9,
    MILOTIC_QUAD_LINE        = 10
};

enum {
    MILOTIC_TEX_ID_GLYPH_ATLAS = 1u,
    MILOTIC_TEX_ID_ICON_ATLAS  = 2u,
    MILOTIC_TEX_ID_MEDIA_BASE  = 16u,
    MILOTIC_TEX_ID_ATLAS_BASE  = 256u
};

enum {
    MILOTIC_QUAD_FLAG_PREMUL     = 1u << 0,
    MILOTIC_QUAD_FLAG_BILINEAR   = 1u << 1,
    MILOTIC_QUAD_FLAG_BORDER     = 1u << 2,
    MILOTIC_QUAD_FLAG_BEVEL      = 1u << 3,
    MILOTIC_QUAD_FLAG_CATCHLIGHT = 1u << 4,
    MILOTIC_QUAD_FLAG_ROTATED    = 1u << 5,
    MILOTIC_QUAD_FLAG_SKIN_TURN  = 1u << 6, /* aux: clockwise Q16 turns */
    MILOTIC_QUAD_FLAG_DISC       = 1u << 7,
    MILOTIC_QUAD_FLAG_ATLAS_SLICE = 1u << 8
};

/* 64-byte GPU instanced quad descriptor (matches types.UiQuadInstance byte-for-byte) */
typedef struct milotic_quad_instance {
    uint32_t kind;        /* +0x00 MILOTIC_QUAD_* */
    uint32_t flags;       /* +0x04 MILOTIC_QUAD_FLAG_* */
    int32_t  dst_x;       /* +0x08 destination left (or line x0) in physical px */
    int32_t  dst_y;       /* +0x0C destination top (or line y0) in physical px */
    int32_t  dst_w;       /* +0x10 destination width (or line dx) in physical px */
    int32_t  dst_h;       /* +0x14 destination height (or line dy) in physical px */
    uint16_t uv_x0;       /* +0x18 UV 0..65535 (or 9-slice left inset) */
    uint16_t uv_y0;       /* +0x1A UV 0..65535 (or 9-slice top inset) */
    uint16_t uv_x1;       /* +0x1C UV 0..65535 (or 9-slice right inset) */
    uint16_t uv_y1;       /* +0x1E UV 0..65535 (or 9-slice bottom inset) */
    uint32_t color_argb;  /* +0x20 primary fill / tint / shadow ARGB8888 */
    uint32_t color2_argb; /* +0x24 border / secondary gradient ARGB8888 */
    uint32_t tex_id;      /* +0x28 0 = untextured, atlas id, media slot id, or viewport_3d id */
    uint32_t radius_px;   /* +0x2C packed 4x u8: tl | (tr<<8) | (br<<16) | (bl<<24) */
    uint16_t border_px;   /* +0x30 border width in px */
    uint16_t blur_px;     /* +0x32 shadow blur/spread or line stroke width in px */
    int16_t  clip_x0;     /* +0x34 active scissor left (saturating-clamped [0, 32767]) */
    int16_t  clip_y0;     /* +0x36 active scissor top (saturating-clamped [0, 32767]) */
    int16_t  clip_x1;     /* +0x38 active scissor right (saturating-clamped [0, 32767]) */
    int16_t  clip_y1;     /* +0x3A active scissor bottom (saturating-clamped [0, 32767]) */
    uint32_t aux;         /* +0x3C codepoint, FNV-1a icon hash, packed shadow (ox|oy<<16), or viewport_3d */
} milotic_quad_instance_t;
typedef milotic_quad_instance_t MiloticQuadInstance;

/* ---- 1. Lifecycle & Embedded Default Stylesheet ---- */
MILOTIC_ABI size_t         milotic_footprint(const milotic_limits_t *limits);
MILOTIC_ABI milotic_ctx_t *milotic_init(void *arena_mem, size_t arena_bytes, const milotic_limits_t *limits);
MILOTIC_ABI const char    *milotic_default_css(size_t *out_len);
MILOTIC_ABI uint32_t       milotic_load_default_css(milotic_ctx_t *ctx, milotic_diagnostic_t *out_diag);

/* ---- 2. Host Policy, Assets & Appearance ---- */
MILOTIC_ABI void     milotic_set_host_policy(milotic_ctx_t *ctx, const milotic_host_policy_t *policy);
MILOTIC_ABI void     milotic_get_host_policy(const milotic_ctx_t *ctx, milotic_host_policy_t *out_policy);
MILOTIC_ABI void     milotic_set_window_controls(milotic_ctx_t *ctx, uint32_t side_right, uint32_t order, uint32_t traffic_lights);
MILOTIC_ABI void     milotic_set_header_scheme(milotic_ctx_t *ctx, uint32_t bg_argb);
/* Cooldown/duration sweep overlay modes (matches types.SWEEP_*) */
enum {
    MILOTIC_SWEEP_VERTICAL = 0,
    MILOTIC_SWEEP_RADIAL   = 1
};

MILOTIC_ABI void     milotic_set_node_stripes(milotic_ctx_t *ctx, int32_t node_id, const uint32_t *colors, uint32_t count);
/* Clockwise Q16 turns on ROTATE stretch frames (16384 = 90 degrees).
 * Zero resets. Uses the original atlas rect, not UV offsets. Use a one-texel
 * extruded gutter for GPU bilinear filtering. Shares the sweep/badge record.
 * Returns 0 on invalid node or exhausted decoration budget. */
MILOTIC_ABI uint32_t milotic_set_node_rotation(milotic_ctx_t *ctx, int32_t node_id, int32_t turns_q16);
/* Add signed atlas pixels to the frame offset on wrapped axes. (0,0) resets.
 * Applies to stretch and the middle of 3H; returns 1 on success, 0 for invalid targets. */
MILOTIC_ABI uint32_t milotic_set_node_uv(milotic_ctx_t *ctx, int32_t node_id, int32_t x, int32_t y);
enum { MILOTIC_ANCHOR_FLIP = 1, MILOTIC_ANCHOR_CLAMP = 2 };
typedef struct milotic_overlay_anchor {
    milotic_rect_t rect; /* viewport logical points; w=h=0 for a point */
    int32_t gap;
    uint8_t placement; /* MILOTIC_PLACE_* */
    uint8_t opts;      /* MILOTIC_ANCHOR_* bitmask */
    uint16_t padding;  /* viewport margin in points (0..64) */
} milotic_overlay_anchor_t;
/* Non-base overlay children only. Copies spec; NULL restores ordinary placement.
 * Returns MILOTIC_OK, MILOTIC_ERR_INVALID_ARG or MILOTIC_ERR_OUT_OF_STRINGS. */
MILOTIC_ABI uint32_t milotic_set_node_anchor(milotic_ctx_t *ctx, int32_t node_id, const milotic_overlay_anchor_t *spec);
/* Signed logical points from the overlay content origin. Already arranged
 * floating subtrees move immediately if no layout/style work is pending. */
MILOTIC_ABI uint32_t milotic_set_node_pos(milotic_ctx_t *ctx, int32_t node_id, int32_t x_pt, int32_t y_pt);
MILOTIC_ABI uint32_t milotic_set_node_size(milotic_ctx_t *ctx, int32_t node_id, int32_t w_pt, int32_t h_pt);
MILOTIC_ABI uint32_t milotic_raise_node(milotic_ctx_t *ctx, int32_t node_id);
/* Checked setters return 1 on success, 0 for invalid node/context or arena exhaustion.
 * Both effects share 28 bytes per decorated node from string_arena_cap. Clear
 * with zero permille and NULL badge to release it. Badges retain up to 15 bytes. */
MILOTIC_ABI uint32_t milotic_try_set_node_sweep(milotic_ctx_t *ctx, int32_t node_id, uint32_t permille, uint32_t mode, uint32_t tint_argb);
MILOTIC_ABI uint32_t milotic_try_set_node_badge(milotic_ctx_t *ctx, int32_t node_id, const char *utf8, size_t len);
MILOTIC_ABI void     milotic_set_node_sweep(milotic_ctx_t *ctx, int32_t node_id, uint32_t permille, uint32_t mode, uint32_t tint_argb);
MILOTIC_ABI void     milotic_set_node_badge(milotic_ctx_t *ctx, int32_t node_id, const char *utf8, size_t len);
MILOTIC_ABI uint32_t milotic_load_fonts_glyf(milotic_ctx_t *ctx, const void *data, size_t len);
MILOTIC_ABI uint32_t milotic_load_fallback_fonts_glyf(milotic_ctx_t *ctx, const void *data, size_t len);
/* Attach a borrowed GLYF pack after loading the primary. NULL, 0 detaches it.
 * Loading another primary also detaches the fallback. Invalid packs leave it intact. */
MILOTIC_ABI uint32_t milotic_set_font_fallback(milotic_ctx_t *ctx, const void *data, size_t len);
typedef struct milotic_font_stats {
    uint32_t hits, misses, outlines, mtsdf, resets;
    uint32_t used, capacity; /* coverage arena bytes */
    uint32_t fallback_faces;
} milotic_font_stats_t;
/* Returns zero without a loaded GLYF service. Counters wrap at 32 bits. */
MILOTIC_ABI uint32_t milotic_inspect_fonts(const milotic_ctx_t *ctx, milotic_font_stats_t *out);
MILOTIC_ABI uint32_t milotic_load_icons_vpk(milotic_ctx_t *ctx, const void *data, size_t len);
MILOTIC_ABI void     milotic_set_media_slots(milotic_ctx_t *ctx, const milotic_media_slot_t *slots, uint32_t count);
MILOTIC_ABI void     milotic_set_atlases(milotic_ctx_t *ctx, const milotic_atlas_slot_t *atlases, uint32_t count);
/* Names must be strictly byte-sorted. Frames, names and strings are borrowed
 * and immutable until successfully replaced. A map error reports the zero-based
 * entry in byte_off; unresolved names report the CSS location. Replace a named
 * table with this API; the legacy setter assumes stable index assignments. */
MILOTIC_ABI uint32_t milotic_set_named_skins(milotic_ctx_t *ctx, const milotic_skin_frame_t *skins, uint32_t count,
                                            const milotic_skin_name_t *names, uint32_t name_count, milotic_diagnostic_t *diag);
typedef struct milotic_skin_borders {
    uint16_t left, top, right, bottom; /* destination pixels; 0 uses frame default */
} milotic_skin_borders_t;
/* Optional borrowed table parallel to frames. Register after set_skins or
 * set_named_skins; replacing frames or passing NULL,0 resets the overrides. */
MILOTIC_ABI uint32_t milotic_set_skin_borders(milotic_ctx_t *ctx, const milotic_skin_borders_t *borders, uint32_t count);
MILOTIC_ABI void     milotic_set_skins(milotic_ctx_t *ctx, const milotic_skin_frame_t *skins, uint32_t count);
MILOTIC_ABI void     milotic_compose_folder_peek_rgba(const milotic_folder_peek_spec_t *spec);
MILOTIC_ABI void     milotic_set_appearance(milotic_ctx_t *ctx, uint32_t theme, uint32_t accent, uint64_t now_ns);
/* text_scale is a preset index: 0 = 100%, 1 = 115%, 2 = 130% (clamped to 2). */
MILOTIC_ABI void     milotic_set_scale(milotic_ctx_t *ctx, uint32_t scale_q16, uint32_t text_scale);
MILOTIC_ABI void     milotic_set_reduce_motion(milotic_ctx_t *ctx, uint32_t enabled);

/* ---- 3. UIML & CSS Loading (len == 0 accepts NUL-terminated C strings) ---- */
MILOTIC_ABI uint32_t milotic_load_uiml(milotic_ctx_t *ctx, const char *src, size_t len, milotic_diagnostic_t *out_diag);
MILOTIC_ABI uint32_t milotic_load_css(milotic_ctx_t *ctx, const char *src, size_t len, milotic_diagnostic_t *out_diag);
MILOTIC_ABI uint32_t milotic_append_css(milotic_ctx_t *ctx, const char *src, size_t len, milotic_diagnostic_t *out_diag);

/* Atomically replace base + optional app overlay. Unlike load_css, failure keeps
 * the previous cascade. The scratch byte range must not overlap the arena or sources;
 * release it immediately after return. Tick before reading updated geometry. */
typedef struct milotic_css_sources {
    const char *base;
    size_t base_len;
    const char *app;
    size_t app_len;
} milotic_css_sources_t;
MILOTIC_ABI size_t milotic_reload_css_bytes(const milotic_ctx_t *ctx);
MILOTIC_ABI uint32_t milotic_reload_css(milotic_ctx_t *ctx, const milotic_css_sources_t *src, void *scratch, size_t bytes, milotic_diagnostic_t *out_diag);

/* ---- 4. 0%-Idle Tick, Damage Rects & Painting ---- */
MILOTIC_ABI uint32_t milotic_tick(milotic_ctx_t *ctx, int32_t viewport_w_pt, int32_t viewport_h_pt, uint64_t now_ns);
MILOTIC_ABI uint64_t milotic_next_anim_delay_ns(const milotic_ctx_t *ctx, uint64_t now_ns);
MILOTIC_ABI uint32_t milotic_dirty_rects(const milotic_ctx_t *ctx, milotic_rect_t *out_rects, uint32_t cap, uint32_t *out_full);
MILOTIC_ABI uint32_t milotic_paint(milotic_ctx_t *ctx, uint32_t *argb_pixels, int32_t width_px, int32_t height_px, int32_t stride_px);
MILOTIC_ABI uint32_t milotic_paint_rgba(milotic_ctx_t *ctx, uint32_t *rgba_pixels, int32_t width_px, int32_t height_px, int32_t stride_px);
/* Opt-in retained straight ARGB layer. After tick, returns rasterized region count,
 * 0 for idle, -1 for invalid arguments, -2 for backdrop filters (use paint_over).
 * damage is the clipped upload envelope in pixels; a zero stride means width.
 * Keep the buffer alive and unchanged until replacement or direct painting.
 * Invalidate after external edits/reallocation at the same address. */
MILOTIC_ABI int32_t milotic_paint_layer(milotic_ctx_t *ctx, uint32_t *pixels, int32_t width, int32_t height, int32_t stride, milotic_rect_t *damage);
MILOTIC_ABI void milotic_invalidate_layer(milotic_ctx_t *ctx);
/* Composite the last retained layer over a fresh, disjoint ARGB scene. Returns 1 on success. */
MILOTIC_ABI uint32_t milotic_composite_layer(const milotic_ctx_t *ctx, uint32_t *dst, int32_t width, int32_t height, int32_t stride);
MILOTIC_ABI uint32_t milotic_paint_over(milotic_ctx_t *ctx, uint32_t *argb_pixels, int32_t width_px, int32_t height_px, int32_t stride_px);
MILOTIC_ABI uint32_t milotic_paint_over_rgba(milotic_ctx_t *ctx, uint32_t *rgba_pixels, int32_t width_px, int32_t height_px, int32_t stride_px);
MILOTIC_ABI uint32_t milotic_paint_quads(milotic_ctx_t *ctx, int32_t vp_w, int32_t vp_h, milotic_quad_instance_t *out_quads, uint32_t cap, uint32_t *out_count, uint32_t *out_overflow);

/* ---- 5. Input & Event Dispatch ---- */
enum {
    MILOTIC_POINTER_FLAG_ACTIVATING = 1u << 0 /* Click also activates an unfocused window */
};
MILOTIC_ABI uint32_t milotic_pointer_move(milotic_ctx_t *ctx, int32_t x_pt, int32_t y_pt);
MILOTIC_ABI uint32_t milotic_pointer_leave(milotic_ctx_t *ctx);
MILOTIC_ABI uint32_t milotic_pointer_button(milotic_ctx_t *ctx, int32_t x_pt, int32_t y_pt, uint32_t button, uint32_t is_down);
MILOTIC_ABI uint32_t milotic_pointer_button_ex(milotic_ctx_t *ctx, int32_t x_pt, int32_t y_pt, uint32_t button, uint32_t is_down, uint32_t flags);
MILOTIC_ABI uint32_t milotic_scroll(milotic_ctx_t *ctx, int32_t x_pt, int32_t y_pt, int32_t delta_x, int32_t delta_y);
MILOTIC_ABI uint32_t milotic_key(milotic_ctx_t *ctx, uint32_t hid_code, uint32_t utf32, uint32_t modifiers, uint32_t is_down);
MILOTIC_ABI uint32_t milotic_paste_utf8(milotic_ctx_t *ctx, const char *ptr, size_t len);
MILOTIC_ABI void     milotic_set_backdrop(milotic_ctx_t *ctx, uint32_t is_backdrop);
MILOTIC_ABI void     milotic_set_maximized(milotic_ctx_t *ctx, uint32_t is_maximized);
MILOTIC_ABI uint32_t milotic_cursor(const milotic_ctx_t *ctx);
MILOTIC_ABI uint32_t milotic_register_cursor(milotic_ctx_t *ctx, uint32_t cursor_id, const milotic_cursor_image_t *img);
MILOTIC_ABI void     milotic_set_cursor_override(milotic_ctx_t *ctx, int32_t cursor_id);
MILOTIC_ABI uint32_t milotic_cursor_image(const milotic_ctx_t *ctx, milotic_cursor_image_t *out_img);
/* Inspect immediately after move/button/scroll. Forward only IGNORED to the host.
 * Capture reports the state after dispatch, so an outside release can be handled
 * while leaving capture clear. Neither query dispatches or hit-tests. */
enum { MILOTIC_POINTER_IGNORED = 0, MILOTIC_POINTER_HANDLED = 1, MILOTIC_POINTER_BLOCKED = 2 };
MILOTIC_ABI uint32_t milotic_pointer_disposition(const milotic_ctx_t *ctx);
MILOTIC_ABI uint32_t milotic_has_pointer_capture(const milotic_ctx_t *ctx);
/* Return and clear sticky MILOTIC_EVENT_QUEUE_FULL, including notifications from void operations. */
MILOTIC_ABI uint32_t milotic_take_event_error(milotic_ctx_t *ctx);
/* FIFO snapshots. Peek leaves the head pending; poll consumes it. Borrowed payload
 * bytes remain valid until the next input or document load. Removed targets are skipped. */
MILOTIC_ABI uint32_t milotic_peek_event(const milotic_ctx_t *ctx, milotic_event_t *out_ev);
MILOTIC_ABI uint32_t milotic_poll_event(milotic_ctx_t *ctx, milotic_event_t *out_ev);

/* ---- 6. Dynamic Tree & Widget Control (len == 0 accepts C strings) ---- */
enum {
    MILOTIC_A11Y_ROLE_NONE        = 0,
    MILOTIC_A11Y_ROLE_WINDOW      = 1,
    MILOTIC_A11Y_ROLE_TOOLBAR     = 2,
    MILOTIC_A11Y_ROLE_GROUP       = 3,
    MILOTIC_A11Y_ROLE_BUTTON      = 4,
    MILOTIC_A11Y_ROLE_CHECKBOX    = 5,
    MILOTIC_A11Y_ROLE_RADIO       = 6,
    MILOTIC_A11Y_ROLE_SWITCH      = 7,
    MILOTIC_A11Y_ROLE_TEXTFIELD   = 8,
    MILOTIC_A11Y_ROLE_SEARCHBOX   = 9,
    MILOTIC_A11Y_ROLE_SLIDER      = 10,
    MILOTIC_A11Y_ROLE_SPINBUTTON  = 11,
    MILOTIC_A11Y_ROLE_LABEL       = 12,
    MILOTIC_A11Y_ROLE_PROGRESSBAR = 13,
    MILOTIC_A11Y_ROLE_LIST        = 14,
    MILOTIC_A11Y_ROLE_SCROLLAREA  = 15,
    MILOTIC_A11Y_ROLE_DIALOG      = 16,
    MILOTIC_A11Y_ROLE_TABLIST     = 17,
    MILOTIC_A11Y_ROLE_IMAGE       = 18,
    MILOTIC_A11Y_ROLE_VIEWPORT    = 19,
    MILOTIC_A11Y_ROLE_GRAPH       = 20,
    MILOTIC_A11Y_ROLE_CANVAS      = 21,
    MILOTIC_A11Y_ROLE_ICON        = 22,
    MILOTIC_A11Y_ROLE_POPOVER     = 23,
    MILOTIC_A11Y_ROLE_RANGE_2D    = 24
};

/* Explicit UIML role first, then native semantics. Invalid nodes return NONE. */
MILOTIC_ABI uint32_t    milotic_a11y_get_role(const milotic_ctx_t *ctx, int32_t node_id);

/* Read-only inspector. Query after tick on the UI thread. Strings are borrowed
 * until the next mutation. Snapshot calls return 1 on success, 0 on failure. */
typedef struct milotic_inspection {
    int32_t root, focused;
    uint32_t live, capacity, strings_used, strings_cap, rules, pending, scale_q16, fonts_loaded;
} milotic_inspection_t;

typedef struct milotic_node_inspection {
    uint64_t handle;
    const char *classes;
    uint32_t classes_len, tag;
    int32_t parent, first_child, next_sibling;
    uint32_t state, color, background, face, ppem_q6;
    milotic_rect_t points, pixels;
} milotic_node_inspection_t;

MILOTIC_ABI uint32_t milotic_inspect(const milotic_ctx_t *ctx, milotic_inspection_t *out);
MILOTIC_ABI uint32_t milotic_inspect_node(const milotic_ctx_t *ctx, int32_t id, milotic_node_inspection_t *out);
/* Logical hit test, respecting pointer-events; -1 for no target. */
MILOTIC_ABI int32_t milotic_inspect_pick(const milotic_ctx_t *ctx, int32_t x_pt, int32_t y_pt);
/* Total matches, copying up to cap zero-based compiled rule indices in cascade order. */
MILOTIC_ABI uint32_t milotic_inspect_rules(const milotic_ctx_t *ctx, int32_t id, uint32_t *indices, uint32_t cap);
/* Zero-based binding ordinal; NULL at end. Returns signal names, not values. */
MILOTIC_ABI const char *milotic_inspect_binding(const milotic_ctx_t *ctx, int32_t id, uint32_t index, uint32_t *len);

/* Handles belong to one context. Removal or document replacement invalidates them.
 * Invalid node indices return 0; stale or invalid handles resolve to -1. */
MILOTIC_ABI uint64_t    milotic_node_handle(const milotic_ctx_t *ctx, int32_t node_id);
MILOTIC_ABI int32_t     milotic_resolve_handle(const milotic_ctx_t *ctx, uint64_t handle);
MILOTIC_ABI int32_t     milotic_find(const milotic_ctx_t *ctx, const char *id_ptr, size_t id_len);
MILOTIC_ABI const char *milotic_get_id(const milotic_ctx_t *ctx, int32_t node_id, uint32_t *out_len);
MILOTIC_ABI uint32_t    milotic_get_node_rect(const milotic_ctx_t *ctx, int32_t node_id, milotic_rect_t *out_rect);
MILOTIC_ABI uint32_t    milotic_get_viewport_rect(const milotic_ctx_t *ctx, const char *id, milotic_viewport_rect_t *out);
MILOTIC_ABI int32_t     milotic_add_node(milotic_ctx_t *ctx, int32_t parent_id, uint32_t tag);
/* Returns -1 without inserting a node on failure, including duplicate IDs. */
MILOTIC_ABI int32_t     milotic_add_named_node(milotic_ctx_t *ctx, int32_t parent_id, uint32_t tag, const char *id_ptr, size_t id_len);
/* Atomically reserve the ID and whitespace-separated class list before insertion. */
MILOTIC_ABI int32_t     milotic_add_styled_node(milotic_ctx_t *ctx, int32_t parent_id, uint32_t tag, const milotic_node_spec_t *spec);
MILOTIC_ABI uint32_t    milotic_clear_children(milotic_ctx_t *ctx, int32_t parent_id);
MILOTIC_ABI uint32_t    milotic_set_id(milotic_ctx_t *ctx, int32_t node_id, const char *id_ptr, size_t id_len);
typedef void (MILOTIC_ABI *milotic_handler_fn)(milotic_ctx_t *, const milotic_event_t *, void *);
/* Register after load. NULL removes a registration. Validate native-only documents
 * before interaction; on failure missing contains the node, slot (value) and name. */
MILOTIC_ABI uint32_t milotic_register_handler(milotic_ctx_t *ctx, const char *name, size_t len, milotic_handler_fn callback, void *userdata);
MILOTIC_ABI uint32_t milotic_validate_handlers(const milotic_ctx_t *ctx, milotic_event_t *missing);
/* Dispatch one native callback: 1 handled, 0 empty or host/script owned, -1 invalid or recursive. */
MILOTIC_ABI int32_t milotic_dispatch(milotic_ctx_t *ctx);

typedef struct milotic_observer_spec {
    const char *output; /* Empty for a watcher. */
    size_t output_len;
    const char *deps;   /* Space-separated signal names, exact length. */
    size_t deps_len;
    int32_t token;
} milotic_observer_spec_t;

/* Dispatch each positive token once and end the reaction before requesting the
 * next one. Zero means idle, negative means invalid or recursive dispatch. */
MILOTIC_ABI uint32_t milotic_observe(milotic_ctx_t *ctx, const milotic_observer_spec_t *spec);
MILOTIC_ABI int32_t milotic_begin_reaction(milotic_ctx_t *ctx);
MILOTIC_ABI uint32_t milotic_end_reaction(milotic_ctx_t *ctx);

/* MILOTIC_FIXED stores signed thousandths in number, matching progress fractions. */
enum { MILOTIC_UNSET, MILOTIC_BOOL, MILOTIC_INT, MILOTIC_STRING, MILOTIC_FIXED };
typedef struct milotic_value {
    uint32_t kind;
    int32_t number;
    const char *text;
    size_t len;
} milotic_value_t;

typedef struct milotic_row_field {
    const char *name;
    size_t len;
    milotic_value_t value;
} milotic_row_field_t;
typedef struct milotic_row {
    int32_t key;
    uint32_t count;
    const milotic_row_field_t *fields;
} milotic_row_t;
/* A dedicated empty container owns the instances. Load the template once in
 * a separate immutable context. Field names and string values use exact lengths.
 * On key/binding errors diag.byte_off is the zero-based model index. */
MILOTIC_ABI uint32_t milotic_reconcile(milotic_ctx_t *ctx, int32_t parent, const milotic_ctx_t *template_ctx,
                                      const milotic_row_t *rows, uint32_t count, milotic_diagnostic_t *diag);
/* Dedicated vertical scroll. offsets contains count+1 absolute row boundaries in points.
 * See milotic_virtual.h for the indexed provider and anchor management. */
typedef struct milotic_virtual_window {
    const milotic_row_t *rows;
    const int32_t *offsets;
    uint32_t count;
    int32_t extent, scroll_y;
} milotic_virtual_window_t;
MILOTIC_ABI uint32_t milotic_virtual_window(milotic_ctx_t *ctx, int32_t id, const milotic_ctx_t *tpl,
                                            const milotic_virtual_window_t *window, milotic_diagnostic_t *diag);
MILOTIC_ABI int32_t milotic_wrapped_height(milotic_ctx_t *ctx, int32_t style_node, const char *text, size_t len, int32_t width_pt);
MILOTIC_ABI int32_t milotic_find_row(const milotic_ctx_t *ctx, int32_t parent, int32_t key, const char *local_id, size_t len);

enum { MILOTIC_STOP_PROPAGATION = 1, MILOTIC_PREVENT_DEFAULT = 2 };
/* Read fields of the current delivery before polling again or sending more input.
 * Only the host close request is cancelable. */
MILOTIC_ABI uint32_t milotic_event_get(const milotic_ctx_t *ctx, const char *name, size_t len, milotic_value_t *result);
MILOTIC_ABI uint32_t milotic_event_control(milotic_ctx_t *ctx, uint32_t action);

/* Names accept len=0 for C strings. Values use exact byte lengths. Returned text
 * is borrowed until the next write to this signal or document replacement. */
MILOTIC_ABI uint32_t milotic_state_get(const milotic_ctx_t *ctx, const char *name, size_t len, milotic_value_t *result);
MILOTIC_ABI uint32_t milotic_state_set(milotic_ctx_t *ctx, const char *name, size_t len, const milotic_value_t *value);

MILOTIC_ABI uint32_t    milotic_set_text(milotic_ctx_t *ctx, int32_t node_id, const char *ptr, size_t len);
MILOTIC_ABI uint32_t    milotic_set_text_value(milotic_ctx_t *ctx, int32_t node_id, const char *ptr, size_t len);
MILOTIC_ABI const char *milotic_get_text(const milotic_ctx_t *ctx, int32_t node_id, uint32_t *out_len);
MILOTIC_ABI const char *milotic_get_text_value(const milotic_ctx_t *ctx, int32_t node_id, uint32_t *out_len);
MILOTIC_ABI uint32_t    milotic_set_value(milotic_ctx_t *ctx, int32_t node_id, int32_t val);
typedef struct milotic_axis {
    int32_t minimum, maximum, step, value;
} milotic_axis_t;
/* Range-2D: axis 0 = X (right), 1 = Y (down). Set/get return MILOTIC_OK or
 * an error. Adjust performs a user action and returns an event code. CHANGE
 * carries X in value and signed Y in (int32_t)aux. */
MILOTIC_ABI uint32_t milotic_set_pair(milotic_ctx_t *ctx, int32_t id, int32_t x, int32_t y);
MILOTIC_ABI uint32_t milotic_get_axis(const milotic_ctx_t *ctx, int32_t id, uint32_t axis, milotic_axis_t *out);
MILOTIC_ABI uint32_t milotic_adjust_axis(milotic_ctx_t *ctx, int32_t id, uint32_t axis, int32_t steps);
MILOTIC_ABI int32_t     milotic_get_value(const milotic_ctx_t *ctx, int32_t node_id);
MILOTIC_ABI uint32_t    milotic_set_checked(milotic_ctx_t *ctx, int32_t node_id, uint32_t checked);
MILOTIC_ABI uint32_t    milotic_get_checked(const milotic_ctx_t *ctx, int32_t node_id);
MILOTIC_ABI uint32_t    milotic_add_class(milotic_ctx_t *ctx, int32_t node_id, const char *cls_ptr, size_t cls_len);
MILOTIC_ABI uint32_t    milotic_remove_class(milotic_ctx_t *ctx, int32_t node_id, const char *cls_ptr, size_t cls_len);
MILOTIC_ABI uint32_t    milotic_set_disabled(milotic_ctx_t *ctx, int32_t node_id, uint32_t disabled);
MILOTIC_ABI uint32_t    milotic_set_icon(milotic_ctx_t *ctx, int32_t node_id, const char *icon_ptr, size_t icon_len);
MILOTIC_ABI uint32_t    milotic_set_tooltip(milotic_ctx_t *ctx, int32_t node_id, const char *tip_ptr, size_t tip_len);
/* Resolve an exact byte span to a native tag; unknown names return 0. */
MILOTIC_ABI uint32_t    milotic_lookup_tag(const char *name, size_t len);
MILOTIC_ABI uint32_t    milotic_input_tag(const char *type, size_t len);
/* Resolve e.g. "input", "on-input" or "on_input". Unknown events return UINT32_MAX. */
MILOTIC_ABI uint32_t    milotic_handler_slot(const char *name, size_t len);
MILOTIC_ABI uint32_t    milotic_set_handler(milotic_ctx_t *ctx, int32_t node_id, uint32_t which, const char *handler_ptr, size_t handler_len);
MILOTIC_ABI uint32_t    milotic_set_active_child(milotic_ctx_t *ctx, int32_t stack_id, const char *child_id_ptr, size_t child_id_len);
MILOTIC_ABI uint32_t    milotic_focus(milotic_ctx_t *ctx, int32_t node_id);
MILOTIC_ABI void        milotic_scroll_to(milotic_ctx_t *ctx, int32_t node_id, int32_t scroll_y_pt);
MILOTIC_ABI int32_t     milotic_get_scroll_y(const milotic_ctx_t *ctx, int32_t node_id);

/* ---- 7. Overlays (Menu, Popover, Dialog, File Chooser) ---- */
MILOTIC_ABI void     milotic_menu_begin(milotic_ctx_t *ctx, int32_t x_pt, int32_t y_pt);
MILOTIC_ABI void     milotic_menu_add_item(milotic_ctx_t *ctx, const char *label_ptr, size_t label_len, const char *cb_ptr, size_t cb_len, uint32_t flags);
MILOTIC_ABI void     milotic_menu_finish(milotic_ctx_t *ctx);
MILOTIC_ABI void     milotic_menu_dismiss(milotic_ctx_t *ctx);
MILOTIC_ABI void     milotic_popover_show(milotic_ctx_t *ctx, int32_t node_id, int32_t anchor_id, uint32_t placement);
MILOTIC_ABI void     milotic_popover_dismiss(milotic_ctx_t *ctx);
MILOTIC_ABI void     milotic_dialog_open(milotic_ctx_t *ctx, const char *title_cstr, const char *body_cstr, const char *confirm_cstr, const char *cancel_cstr, uint32_t destructive);
MILOTIC_ABI void     milotic_dialog_dismiss(milotic_ctx_t *ctx);
MILOTIC_ABI void     milotic_chooser_open(milotic_ctx_t *ctx, uint32_t mode, const char *dir_ptr, size_t dir_len, const char *default_ptr, size_t default_len);
MILOTIC_ABI uint32_t milotic_chooser_add_entry(milotic_ctx_t *ctx, const char *name_ptr, size_t name_len, uint32_t is_dir);
MILOTIC_ABI void     milotic_chooser_dismiss(milotic_ctx_t *ctx);

/* ---- 8. IME Composition, File Drop, Native File Dialogs, Popups & Accessibility ---- */
MILOTIC_ABI uint32_t milotic_ime_preedit(milotic_ctx_t *ctx, const char *utf8, size_t len, uint32_t cursor_start, uint32_t cursor_end);
MILOTIC_ABI uint32_t milotic_ime_commit(milotic_ctx_t *ctx, const char *utf8, size_t len);
MILOTIC_ABI uint32_t milotic_ime_cancel(milotic_ctx_t *ctx);
MILOTIC_ABI uint32_t milotic_get_ime_rect(const milotic_ctx_t *ctx, milotic_rect_t *out_rect);
MILOTIC_ABI uint32_t milotic_drop_files(milotic_ctx_t *ctx, int32_t x_pt, int32_t y_pt, const char *paths_nul_sep, size_t len);
MILOTIC_ABI uint32_t milotic_request_file_dialog(milotic_ctx_t *ctx, uint32_t mode, const char *title, size_t title_len, const char *filter, size_t filter_len);
MILOTIC_ABI uint32_t milotic_deliver_file_dialog(milotic_ctx_t *ctx, const char *path_utf8, size_t len, uint32_t accepted);
MILOTIC_ABI uint32_t milotic_get_active_popup_rect(const milotic_ctx_t *ctx, milotic_rect_t *out_rect, int32_t *out_node_id);
MILOTIC_ABI int32_t  milotic_a11y_get_root(const milotic_ctx_t *ctx);
MILOTIC_ABI uint32_t milotic_a11y_get_node(const milotic_ctx_t *ctx, int32_t node_id, milotic_a11y_node_t *out_info);
MILOTIC_ABI uint32_t milotic_a11y_get_children(const milotic_ctx_t *ctx, int32_t node_id, int32_t *out_ids, uint32_t cap);
MILOTIC_ABI int32_t  milotic_a11y_hit_test(const milotic_ctx_t *ctx, int32_t x_pt, int32_t y_pt);
MILOTIC_ABI uint32_t milotic_a11y_perform_action(milotic_ctx_t *ctx, int32_t node_id, uint32_t action);

#ifdef __cplusplus
}
#endif

#endif /* MILOTIC_H */
