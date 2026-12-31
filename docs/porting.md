# Porting Milotic to Any Host Platform

Milotic is a freestanding, zero-OS, zero-hidden-allocation UI engine (`sysv_x64` + `aapcs64`). It has no built-in windowing, event-loop, font-loading, or GPU backend: the host platform owns the window, pixel buffer, monotonic clock, clipboard, and OS input loop, while Milotic owns UIML/CSS parsing, layout, interaction state, animations, and software ARGB8888 rendering.

---

## 1. Memory & Initialization Model

The host allocates fixed-size arenas (static, stack, or heap) and binds them once:

1. **Tree & Arenas:** Call `init_tree(tree, nodes, node_cap, strings, str_cap)` (up to `MAX_NODES = 4096`). Optionally attach chart storage via `set_tree_graphs(tree, graphs, cap)` (up to `MAX_GRAPHS = 16`).
2. **Stylesheet & Pools:** Call `init_stylesheet(sheet, rules, rule_cap, decls, decl_cap)` (up to `MAX_RULES = 1024`) and `set_stylesheet_tracks(sheet, tracks, track_cap)`.
3. **Load Assets:** Call `load_css(sheet, system_css, len, &diag)`, optionally `append_css(sheet, app_css, len, &diag)`, and `load_uiml(tree, app_uiml, len, &diag)`.
4. **Configure Platform Policy:** Call `set_host_policy(tree, &policy)` (passing `NULL` resets to zeroed defaults).

---

## 2. Platform Presets via `HostPolicy`

`HostPolicy` (6 bytes, defined in `types.hydro`) adapts HeaderBar chrome, keyboard shortcut modifiers, inner-border resize hit-testing, rounded window corner masking, and file-chooser path separators without altering application UIML or CSS:

```text
struct HostPolicy
    flags:            u8  // HOST_* bitmask; zero preserves default behavior
    chrome_layout:    u8  // CHROME_LAYOUT_PANTHEON (0) | NONE (1) | END (2) | START (3)
    resize_border_pt: u8  // 0 = compositor handles resize; >0 = inner-border hit-test & cursor
    window_radius_pt: u8  // 0 = no mask; >0 = SDF-mask root corners to alpha 0 when unmaximized
    path_sep:         u8  // 0 or '/' = POSIX/Ruby; '\\' = Windows ('C:\' drive-root aware)
    _reserved:        u8
end
```

`sizeof(HostPolicy) == 6` in Hydro. The C API uses the separate 8-byte `milotic_host_policy_t`; zero its reserved fields and use the corresponding `MILOTIC_HOST_*` constants.

| Flag | Bit | Behavior |
| :--- | :--- | :--- |
| `HOST_SUPER_PRIMARY` | `1 << 0` | Use Super (Command) instead of Ctrl for primary shortcuts. |
| `HOST_NO_HEADER_DRAG` | `1 << 1` | Leave title-bar dragging and double-click maximize to the host. |
| `HOST_CLICK_THROUGH` | `1 << 2` | Deliver the window-activating click to non-destructive controls. Destructive actions remain protected. C hosts must pass `MILOTIC_POINTER_FLAG_ACTIVATING` via `milotic_pointer_button_ex(...)` when forwarding an activating click. |
| `HOST_SELECT_ON_FOCUS` | `1 << 3` | Select all text when Tab moves focus to a text or search field. |
| `HOST_NATURAL_SCROLL` | `1 << 4` | Invert wheel deltas. Leave clear if the host already applies natural scrolling. |

### Choosing appearance and behavior independently

Choose the stylesheet for the application's appearance and the policy for the host's conventions. The presets below do not select a widget theme. For example, the same embedded stylesheet and UIML can use `HOST_SUPER_PRIMARY` with an AppKit title bar on macOS and Ctrl shortcuts with client-side decorations on another host. Setting `CHROME_LAYOUT_PANTHEON` selects a button arrangement, not a palette.

Keep window management, clipboard access and system services in the host. A matching visual style cannot provide an input method, an accessibility bridge or access to the compositor's backdrop. When porting, check these integrations separately from rendered pixels. The [native fidelity roadmap](../WISHLIST.md#design-system-and-native-fidelity) describes proposed coverage beyond today's `HostPolicy`.

### Recommended Presets

| Target Platform | `flags` | `chrome_layout` | `resize_border_pt` | `window_radius_pt` | `path_sep` | Notes |
| :--- | :--- | :--- | :---: | :---: | :---: | :--- |
| **Ruby / Emerald / Porygon** *(default)* | `0` | `CHROME_LAYOUT_PANTHEON` (`0`) | `0` | `0` | `0` (`'/'`) | Close left, Maximize right; Porygon owns 8 pt outer resize halo and corner clipping. |
| **KDE Plasma (Breeze / Wayland CSD)** | `HOST_CLICK_THROUGH \| HOST_SELECT_ON_FOCUS` | `CHROME_LAYOUT_END` (`2`) | `6` | `4` | `'/'` | `--policy kde`; pair with `breeze.css` or any other sheet. |
| **Linux Wayland (CSD)** | `0` | `CHROME_LAYOUT_START` (`3`) | `6` | `10` | `'/'` | Desktop default: `milotic_set_window_controls(ctx, 0, MILOTIC_WINCTRL_ORDER_CMM, 1)` for traffic lights. Map `EVENT_BEGIN_MOVE` -> `xdg_toplevel_move`, `EVENT_BEGIN_RESIZE` -> `xdg_toplevel_resize` with `EDGE_*`. |
| **Linux X11 / SDL (Native WM Frame)** | `HOST_NO_HEADER_DRAG` | `CHROME_LAYOUT_NONE` (`1`) | `0` | `0` | `'/'` | HeaderBar acts as a pure toolbar; WM owns titlebar, buttons, drag, and resize. |
| **Linux X11 / SDL (Borderless CSD)** | `0` | `CHROME_LAYOUT_END` (`2`) or `CHROME_LAYOUT_PANTHEON` (`0`) | `6` | `6` (if ARGB visual) | `'/'` | Map `EVENT_BEGIN_MOVE` / `EVENT_BEGIN_RESIZE` to `_NET_WM_MOVERESIZE` or SDL hit-test. |
| **macOS AppKit / Metal (Native Titlebar)** | `HOST_SUPER_PRIMARY \| HOST_NO_HEADER_DRAG` | `CHROME_LAYOUT_NONE` (`1`) | `0` | `0` | `'/'` | `Cmd+X/C/V/A` and `Cmd+W` shortcuts; native traffic lights & resize. |
| **macOS AppKit / Metal (Custom CSD)** | `HOST_SUPER_PRIMARY \| HOST_NATURAL_SCROLL` | `CHROME_LAYOUT_START` (`3`) | `6` | `10` | `'/'` | Close + Maximize on left; `Cmd` primary modifier; SDF-rounded transparent corners. |
| **Windows XP / Win32 (Luna / Custom CSD)** | `HOST_CLICK_THROUGH \| HOST_SELECT_ON_FOCUS` | `CHROME_LAYOUT_END` (`2`) | `6` | `0` | `'\\'` | `--policy win32`; `luna.css` supplies the palette, not the input conventions. |
| **Windows Win32 (Custom CSD)** | `HOST_CLICK_THROUGH \| HOST_SELECT_ON_FOCUS` | `CHROME_LAYOUT_END` (`2`) | `6` | `0` (Win11 DWM rounds) | `'\\'` | Minimize + Maximize + Close on right; `\` separator & `C:\` root handling in File Chooser. |
| **Windows Win32 (Native Caption)** | `HOST_NO_HEADER_DRAG` | `CHROME_LAYOUT_NONE` (`1`) | `0` | `0` | `'\\'` | Pure toolbar HeaderBar under standard Win32 titlebar. |
| **Bare-Metal / Custom OS** | `0` | `CHROME_LAYOUT_PANTHEON` (`0`) | `0` or `6` | `0` or `6` | `'/'` | Single-framebuffer or custom compositor; zero external dependencies. |

### Host Services & Fallbacks

- **IME:** Send composition updates to `ime_preedit`, position the candidate window using `get_ime_rect`, then call `ime_commit` once or `ime_cancel`. Without composition support, forward committed text only. Never insert both the preedit and the result.
- **Accessibility:** Map `role`, `aria-label` and `aria-description` to the platform role, name and description. Traverse with `a11y_get_root`, `a11y_get_children` and `a11y_get_node`; route actions through `a11y_perform_action`. Without a native bridge, keyboard navigation remains available but does not provide screen-reader access.
- **Clipboard:** Handle `EVENT_CLIPBOARD_COPY` and `EVENT_CLIPBOARD_PASTE` as described below. If the OS clipboard is unavailable, use an app-local UTF-8 buffer or disable the commands.
- **System prompts:** Prefer a native file dialog or confirmation sheet. Otherwise show Milotic's file chooser or a modal sheet; the host still enumerates directories and performs the confirmed operation. Treat cancellation as no action.
- **Compositor-owned effects:** Prefer host backdrop blur, corner radius and outer shadows. Avoid double masking or shadowing. Without compositor support, use software blur on available client pixels, `window_radius_pt` for corner masking and software shadows inside the surface. Use an opaque fill when no backdrop is available.
- **System preferences:** On startup and preference changes, map host `set_theme` and `set_accent` hooks to `milotic_set_appearance(ctx, theme, accent, now_ns)`. Forward `set_reduce_motion` via `milotic_set_reduce_motion` and `set_text_scale` via `milotic_set_scale(ctx, scale_q16, text_scale)`, preserving display scale. Use application defaults when the OS exposes no preference.

### Handling Window-Management & Clipboard `UiEvent`s

The low-level Hydro tree exposes the latest `tree.last_event`. The context API (`c_api.hydro`, `milotic.h`) also snapshots notifications into a FIFO sized from `max_nodes` and `string_arena_cap`. `milotic_peek_event` inspects the oldest live target; `milotic_poll_event` consumes it. Copy handler and text bytes before new input or document reload. `MILOTIC_EVENT_QUEUE_FULL` means the input was applied but its notification did not fit; drain without replaying the edit. Runtime pumps dispatch consecutive callbacks, stopping for host events. Handle one pending host event and pump again, as in `host/desktop.hydro`.

Input kinds and host actions:

| Event | Fields | Host Action |
| :--- | :--- | :--- |
| `EVENT_CLOSE_REQUESTED` (`6`) | — | Close window / exit loop (or prompt to save). |
| `EVENT_TOGGLE_MAXIMIZE` (`7`) | `value` = new maximized (`0`\|`1`) | Toggle OS window maximize state; call `set_maximized(tree, is_max)` on compositor state changes. |
| `EVENT_MINIMIZE_REQ` (`14`) | — | Minimize / iconify window. |
| `EVENT_BEGIN_MOVE` (`8`) | — | Start interactive window move (`xdg_toplevel_move`, `WM_NCLBUTTONDOWN`/`HTCAPTION`, `[window performWindowDragWithEvent:]`). |
| `EVENT_BEGIN_RESIZE` (`9`) | `aux` = `EDGE_*` bitmask | Start interactive resize: `EDGE_TOP = 0x01`, `EDGE_BOTTOM = 0x02`, `EDGE_LEFT = 0x04`, `EDGE_RIGHT = 0x08` (combinable for corners). |
| `EVENT_CLIPBOARD_COPY` (`15`) | `value` = byte len, `aux` = `1` if Cut | Read UTF-8 bytes from `tree.strings[tree.clip_span.off .. +len]` and write to OS clipboard. |
| `EVENT_CLIPBOARD_PASTE` (`16`) | `node_id` | Read UTF-8 text from OS clipboard and pass to `paste_text(tree, ptr, len)`. |
| `EVENT_KEY_ACCEL` (`17`) | `value` = `hid_code`, `aux` = `modifiers` | Unhandled keyboard shortcut (e.g., `Ctrl+Q` / `Cmd+W`, `Ctrl+Tab`). |
| `EVENT_CHOOSER_NAV` (`18`) | `value` = `dir_len` | Read `tree.chooser.dir_path[0..dir_len]`, enumerate directory, and call `file_chooser_add_entry(...)`. |
| `EVENT_CHOOSER_CONFIRM` (`19`) | `value` = `result_len` | Read chosen path from `tree.chooser.result_path[0..result_len]`. |

Call `set_backdrop(tree, 1)` + `on_window_blur(tree)` when the window loses OS focus, and `set_backdrop(tree, 0)` when it regains focus.

---

## 3. Input ABI Translation

All pointer coordinates passed to Milotic are **logical points (`pt`)** relative to the window's top-left corner (`(0, 0)`). Convert client coordinates to backing pixels first, then invert the same rounded edges used by layout at the effective scale (including user zoom). See [host/scale.hydro](../host/scale.hydro).

### 3.1 Keyboard (`on_key(tree, hid_code, utf32, modifiers, is_down)`)

Milotic uses **USB HID Usage Page `0x07`** keycodes alongside the OS-translated Unicode scalar `utf32` (for text entry; `0` if non-printable). Only `is_down != 0` events are acted upon.

Forward each editing or navigation repeat as another key down (`is_down = 1`), followed by one key up on release. The window backend owns the delay and cadence. When using Sapphire's `EV_TEXT`, send the physical `EV_KEY` with `utf32 = 0` and commit each printable scalar once via `EV_TEXT`. Keep repeats scoped to the original focus and suppress repeated button activation, submission and shortcuts.

| Constant | HID (`0x07`) | Linux evdev | X11 KeySym | macOS Virtual Key | Windows `VK_*` |
| :--- | :---: | :--- | :--- | :---: | :--- |
| `HID_A` | `0x04` | `KEY_A` | `XK_a` | `0x00` | `'A'` (`0x41`) |
| `HID_C` | `0x06` | `KEY_C` | `XK_c` | `0x08` | `'C'` (`0x43`) |
| `HID_V` | `0x19` | `KEY_V` | `XK_v` | `0x09` | `'V'` (`0x56`) |
| `HID_W` | `0x1A` | `KEY_W` | `XK_w` | `0x0D` | `'W'` (`0x57`) |
| `HID_X` | `0x1B` | `KEY_X` | `XK_x` | `0x07` | `'X'` (`0x58`) |
| `HID_ENTER` | `0x28` | `KEY_ENTER` | `XK_Return` | `0x24` | `VK_RETURN` |
| `HID_ESC` | `0x29` | `KEY_ESC` | `XK_Escape` | `0x35` | `VK_ESCAPE` |
| `HID_BACKSPACE` | `0x2A` | `KEY_BACKSPACE` | `XK_BackSpace` | `0x33` | `VK_BACK` |
| `HID_TAB` | `0x2B` | `KEY_TAB` | `XK_Tab` | `0x30` | `VK_TAB` |
| `HID_SPACE` | `0x2C` | `KEY_SPACE` | `XK_space` | `0x31` | `VK_SPACE` |
| `HID_HOME` | `0x4A` | `KEY_HOME` | `XK_Home` | `0x73` | `VK_HOME` |
| `HID_DELETE` | `0x4C` | `KEY_DELETE` | `XK_Delete` | `0x75` | `VK_DELETE` |
| `HID_END` | `0x4D` | `KEY_END` | `XK_End` | `0x77` | `VK_END` |
| `HID_RIGHT` | `0x4F` | `KEY_RIGHT` | `XK_Right` | `0x7C` | `VK_RIGHT` |
| `HID_LEFT` | `0x50` | `KEY_LEFT` | `XK_Left` | `0x7B` | `VK_LEFT` |
| `HID_DOWN` | `0x51` | `KEY_DOWN` | `XK_Down` | `0x7D` | `VK_DOWN` |
| `HID_UP` | `0x52` | `KEY_UP` | `XK_Up` | `0x7E` | `VK_UP` |

#### Modifier Bitmask (`MOD_*`)

> **Important:** Bit `0x02` is intentionally skipped/reserved. Do **not** pack `MOD_CTRL` into `0x02`.

| Constant | Bit | Meaning |
| :--- | :---: | :--- |
| `MOD_SHIFT` | `0x01` | Left or Right Shift |
| *(reserved)* | `0x02` | **Unused / skipped** |
| `MOD_CTRL` | `0x04` | Left or Right Control |
| `MOD_ALT` | `0x08` | Left or Right Alt / Option |
| `MOD_SUPER` | `0x10` | Super / Meta / Command (`Cmd`) / Win |

### 3.2 Pointer Buttons, Hover, Cursor & Capture

- **Buttons:** `BTN_PRIMARY = 1` (Left), `BTN_SECONDARY = 2` (Right), `BTN_MIDDLE = 3` (Middle).
- **Double-Click Timing:** Call `on_pointer_button_at(tree, x_pt, y_pt, button, is_down, now_ms)` (400 ms / 4 pt threshold). Passing `now_ms = 0` (or using `on_pointer_button`) automatically derives milliseconds from `tree.clock_ns / 1_000_000`.
- **Cursor Sync:** After `on_pointer_move` or `on_pointer_leave`, read `tree.active_cursor` (`CURSOR_DEFAULT = 0` .. `CURSOR_ZOOM_OUT = 23`) and update the OS cursor shape when it changes.
- **Pointer Capture During Drag:** When a press starts a slider drag, SplitPane resize, scrollbar thumb drag, or AppKit release-inside button tracking (`tree.pressed_id >= 0 || tree.drag_mode != DRAG_NONE || tree.chrome_press != CHROME_NONE`), the host **must** capture the pointer (e.g., `SetCapture` on Win32, implicit grab on X11/Wayland/AppKit) and keep delivering `on_pointer_move` and the matching button-up event even if the cursor leaves the window bounds. `on_pointer_leave(tree)` intentionally clears hover/tooltips while preserving active drag/press state; call `on_window_blur(tree)` (or `cancel_active_interaction(tree)`) if capture is lost.

### 3.3 2D Wheel & Trackpad Scroll (`on_scroll`)

`on_scroll(tree, x_pt, y_pt, delta_x, delta_y)` accepts **120 units per standard detent** (`SCROLL_NOTCH_UNITS = 120`):

- **`+delta_y`** scrolls the viewport **down** (content moves up); **`-delta_y`** scrolls **up**.
- **`+delta_x`** scrolls the viewport **right**; **`-delta_x`** scrolls **left**.
- `on_scroll_wheel(tree, x_pt, y_pt, delta_y)` is a 1D convenience wrapper (`delta_x = 0`).

| Host API | Translation to Milotic `delta_x` / `delta_y` |
| :--- | :--- |
| **Wayland** (`wl_pointer::axis_value120`) | Pass `value120` directly (`WL_POINTER_AXIS_VERTICAL_SCROLL` -> `delta_y`, `HORIZONTAL` -> `delta_x`). |
| **Windows** (`WM_MOUSEWHEEL` / `WM_MOUSEHWHEEL`) | `WHEEL_DELTA` is `120`; **negate** `GET_WHEEL_DELTA_WPARAM(wParam)` for `delta_y` (Win32 `+120` is scroll up), pass positive as-is for `delta_x`. |
| **macOS** (`NSEvent`) | Negate `scrollingDeltaY` / `scrollingDeltaX` (adjust for `isDirectionInvertedFromDevice` if desired); scale pixel deltas by `120 / 48` (or line deltas by `120`). |
| **SDL2 / SDL3** (`SDL_MOUSEWHEEL`) | `delta_y = (i32)(-event.wheel.preciseY * 120.0f)`, `delta_x = (i32)(event.wheel.preciseX * 120.0f)`. |
| **X11** (`Button4`/`5`/`6`/`7`) | Button 4 = `-120` Y, Button 5 = `+120` Y, Button 6 = `-120` X, Button 7 = `+120` X. |

---

## 4. 0%-Idle Tickless Event Loop

Milotic never requires a fixed-rate polling loop. When no animations or hover timers are active, `next_anim_delay_ns` returns `0` and the host blocks indefinitely on its OS event queue (`poll`/`epoll`/`kqueue`/`WaitMessage`/`Port`).

### Canonical Frame Loop

```text
loop:
    now_ns = os_monotonic_ns()
    delay_ns = milotic.next_anim_delay_ns(tree, now_ns)
    if delay_ns == 0:
        os_wait_events_forever()         // 0% idle CPU!
    else:
        os_wait_events_timeout(delay_ns) // 16 ms during active motion, or exact hover/hold delay

    now_ns = os_monotonic_ns()
    milotic.set_clock_ns(tree, now_ns)

    // 1. Drain all queued OS input / resize / theme events
    for ev in os_poll_events():
        dispatch_to_milotic(tree, ev)    // on_pointer_*, on_scroll, on_key, start_appearance_morph...

    // 2. Advance smooth scrollers, switch tweens, theme morph, tooltips & overlay fades
    milotic.tick_animations(tree, now_ns)

    // 3. Re-resolve styles & re-layout only when invalidated
    if tree.need_resolve != 0:
        milotic.resolve(tree, sheet, theme, accent)
        tree.need_resolve = 0
    if tree.need_relayout != 0:
        milotic.layout(tree, viewport_w_pt, viewport_h_pt, scale_q16, fonts)
        tree.need_relayout = 0

    // 4. Paint only dirty rectangles (or full surface)
    if tree.dirty_full != 0:
        blit.set_clip(ctx.surface, 0, 0, surface_w_px, surface_h_px)
        milotic.paint(tree, &ctx)
        os_present_full(ctx.surface)
        types.clear_dirty(tree)
    else if tree.dirty_count > 0:
        for i in 0 ..< tree.dirty_count:
            r = tree.dirty_rects[i]      // physical pixels, already merged & clipped
            blit.set_clip(ctx.surface, r.x, r.y, r.x + r.w, r.y + r.h)
            milotic.paint(tree, &ctx)
        os_present_rects(ctx.surface, tree.dirty_rects, tree.dirty_count)
        types.clear_dirty(tree)
```

- **Clock Requirement:** Pass a non-zero monotonic nanosecond timestamp to `set_clock_ns` / `tick_animations`. If `tree.clock_ns == 0` or `set_reduce_motion(tree, 1)` is active, all transitions snap immediately and `next_anim_delay_ns` always returns `0`.
- **HiDPI / Retina Scaling:** Pass `scale_q16` in Q16.16 fixed point (`65536` = `1.0x`, `98304` = `1.5x`, `131072` = `2.0x`) to `layout(...)`. On scale or viewport change, set `tree.need_relayout = 1` and `tree.dirty_full = 1`.

---

## 5. Assets, Pixel Format & Licensing

### 5.1 Pixel Format (`ARGB8888`)

`PaintContext.surface` (`*blit.BlitSurface`) targets a linear 32-bit **`ARGB8888`** pixel buffer (`u32` word `0xAARRGGBB`; in little-endian memory: byte order `[B, G, R, A]`). All internal blending executes in 12-bit linear light (IEC 61966-2-1) and encodes sRGB `ARGB8888` on write.

| Platform | Matching Native Format |
| :--- | :--- |
| **Wayland** | `WL_SHM_FORMAT_ARGB8888` (or `XRGB8888` when `window_radius_pt == 0`) |
| **X11 / SDL** | `SDL_PIXELFORMAT_ARGB8888` / 32-bit TrueColor ARGB visual |
| **macOS** | `MTLPixelFormatBGRA8Unorm` / `kCGBitmapByteOrder32Little \| kCGImageAlphaFirst` (or `NoneSkipFirst`) |
| **Windows** | `DXGI_FORMAT_B8G8R8A8_UNORM` / 32-bit top-down `BI_RGB` DIB (`biHeight = -height_px`) |

When `HostPolicy.window_radius_pt > 0` and `tree.maximized == 0`, `paint` runs an SDF corner mask at the end of the pass that writes alpha `0` outside the rounded window corners for transparent CSD surfaces.

### 5.2 Stylesheet, Fonts & Icons

For cross-host comparisons, hold the UIML, [base and overlay styles](uiml-and-css.md#4-scoped-css-v1-css--tokens-selectors--cascade), font and icon data, viewport, scale, appearance, accent and animation time constant. Compare the client area separately from host-drawn decorations. To assess native fidelity, also compare against the target platform's own controls and replay the same interactions. Two hosts can agree with each other and still differ from the native reference.

| Asset | Supply Mechanism | Fallback when Omitted | License |
| :--- | :--- | :--- | :--- |
| **Default Stylesheet** (`styles/system.css`) | Pass bytes to `load_css(...)` | Bare tag defaults only | **MIT** (bundled) |
| **Fonts** (`.glyf` via Sapphire `std/font/glyf.hydro`) | Pass `*font.Service` to `layout(...)` and `PaintContext.fonts` | `fonts = NULL`: layout uses deterministic integer estimates (`w = len * (fs * 3 / 4)`, `h = fs + 5`, scaled by `scale_q16`); `paint` skips glyph rasterization safely (headless / unit-test mode). | Engine is **MIT**; font files carry their own license (e.g., Inter / Roboto Mono: OFL-1.1). |
| **Icon Pack** (`.vpk`, `VPK2` container of VEX v1.1 vectors) | Pass RO pointer/len in `PaintContext.icons_pack` / `icons_len` | `icons_pack = NULL`: built-in **MIT procedural icon fallbacks** render search, clear, dialog info/warning badges, and file-chooser folder/file glyphs automatically. | External packs (e.g., `elementary/icons` compiled to `.vpk`) remain separate data packs under their own license (GPL-3.0). |
| **Vector / Media Assets** (`<vector>`) | Supply `vector_src`/`vector_len` or decoded `media_data`/`media_kind` (`MEDIA_KIND_VEX` / `MEDIA_KIND_PNG`) in `PaintContext` | Skipped cleanly when `NULL` / `MEDIA_KIND_NONE`. | App-owned. |

---

## 6. Retaining a transparent layer over a changing scene

Use a transparent root (`window { background: none; }`) and keep one host-owned ARGB buffer per context. After `milotic_tick`, call `milotic_paint_layer(ctx, pixels, width, height, stride, &damage)` with physical dimensions and stride in pixels. It clears each dirty clip to transparent and replays intersecting content in paint order. A positive return counts rasterized regions; `damage` encloses the pixels to upload. Zero means no raster or upload work. A buffer, stride, viewport or scale change triggers a full refresh. Call `milotic_invalidate_layer` if the host modifies the pixels or reuses an address. Switching to direct or quad painting ends retention.

Composite the **whole** retained layer over each fresh scene, even when damage is empty. `milotic_composite_layer(ctx, dst, width, height, stride)` uses linear-light source-over for straight ARGB8. The buffers must not overlap. For a premultiplied compositor, decode RGB to linear light and multiply by alpha once during upload, then use `ONE, ONE_MINUS_SRC_ALPHA`. The retained buffer itself is not premultiplied. Quantizing the intermediate layer can introduce small rounding differences.

`-1` means invalid arguments. `-2` means the UI samples the backdrop: use `milotic_paint_over` on each fresh scene for blur, saturation or brightness filters. Also use direct paint for host-dependent custom drawing or assets requiring a different blending space. `make bench BENCH_ONLY=layer` measures idle updates and final composition separately.

## 7. Bifrost atlas nine-slice benchmark

Run `make bench-backends` on Linux. The atlas benchmark uses 120 frames sharing an atlas, a nonzero origin, a clipped column, a tiny destination, unequal source and destination borders and 1.5x scale. It checks byte-identical output on both paths, and checks that tint still uses patches. Encoding time covers `milotic_paint_quads` (1,000 iterations). GPU time is the mean of 100 timestamp intervals around the UI pass, excluding host readback. Draws count nonempty UI batches submitted to `bf.draw`.

| RDNA2 sample | Encode | Commands | Bytes | Draws | Vertices | GPU |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Patches | 38.77 us | 1,077 | 68,928 | 1 | 4,300 | 37.98 us |
| Compact | 9.38 us | 122 | 7,808 | 1 | 4,300 | 39.91 us |

Use `MILOTIC_SKIN_F_COMPACT` on ordinary nine-slice frames to reduce CPU cost and command storage, not to reduce draw calls. The default remains patches for external consumers. With `MILOTIC_QUAD_FLAG_ATLAS_SLICE`, `QUAD_NINE_SLICE` encodes normalized inner UVs in `uv_*`, outer UV pairs in `color2_argb` and `radius_px` (U low, V high), and destination left/top in `border_px`/`blur_px`, right/bottom in `aux` (right low). Unsupported effects use patches.

## 8. Standalone UI Leaf Modules

Four modules carry Milotic's Pantheon design tokens, elevation tiers, chrome helpers and motion physics without any dependency on the Milotic UIML/CSS/layout engine. Hosts and sibling libraries (e.g. Emerald components, Porygon, Wingull, Pelipper) can import them directly and pay only for the regions they emit:

| Module | Contents | Imports |
| :--- | :--- | :--- |
| `ui_color.asm` | Theme/accent/shade/silver/black constants, 8x5 Aqua accent palette (`rodata`), `accent_shade`, `fill_highlight`, `suggested_hover_bottom`, `dim_for_backdrop`, `lerp_accent_shade`, zero-byte color re-exports | `std/draw2d/color.asm` |
| `ui_effects.asm` | Elevation tier constants, `ElevationSpec` (`layout=c`), `resolve_elevation_layers`, zero-byte blur/shadow re-exports | `std/draw2d/blit.asm`, `std/draw2d/blur.asm`, `std/math/fixed.asm` |
| `ui_surface.asm` | Traffic-light glyph constants, `AngledStripesSpec` (`layout=c`), `draw_traffic_light_glyph`, `draw_angled_stripes`, zero-byte surface/blit re-exports | `std/draw2d/blit.asm`, `std/draw2d/color.asm`, `std/draw2d/surface.asm`, `std/math/fixed.asm` |
| `ui_motion.asm` | Timing/tween/scrollbar constants, `ScrollbarSpec`, `Tween`, `AppearanceMorph` (`layout=c`), scrollbar/tween/appearance routines, zero-byte motion re-exports | `std/draw2d/motion.asm` |

### Leaf Import Contract

- Each module emits **0 bytes on import**. Emit only the regions you use (e.g. `emit color.rodata`, `emit color.text`, `emit effects.text`, `emit surf.text`, `emit motion.text`).
- None of the four modules imports `milotic.hydro`, `uiml.hydro`, `css.hydro`, `layout.hydro`, or any `user/lib/gfx/` path; all dependencies resolve through Sapphire `std/`.
- Repository sources contain no `user/lib/gfx/` imports or `@hydro-input` entries.

Run the leaf verification script from the repository root:

```sh
./tools/check-ui-leaves.sh
```

For each module, on every checked ABI (`sysv_x64`, `aapcs64`, `darwin_x64`, `darwin_a64`, `win64_a64`, `win64_x64`), it verifies:

1. Dependencies are `std/` only.
2. The module declares no mutable `data`/`bss` regions (zero hidden globals).
3. A file containing only `import "<module>" as leaf` assembles to a 0-byte binary (`sapphire build --target <abi>`).
4. Contract proofs including unemitted region bodies pass (`sapphire check --target <abi> --check-unemitted --contracts --failures-only <module>`), with a clean summary of `N proven, 0 violated, 0 unproven, 0 findings`.

Environment overrides: `SAPPHIRE=/path/to/sapphire` selects the toolchain and `UI_LEAF_ABIS="sysv_x64 aapcs64"` restricts the ABI list.

The six leaf targets are independent of the desktop packaging matrix. A successful check proves the assembly contracts and empty imports, not runtime behavior on every host OS.
