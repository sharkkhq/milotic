# Milotic Default Style Inventory (Pre-Extraction Baseline)

Baseline commit: `89beb62` (captured before extracting the default style into `sharkkhq/jirachi`). `tools/style_fidelity.hydro` captures and compares reference frames; `chai tools/vendor_style.py <path-to-jirachi-dist-dir>` verifies and vendors a pinned release.

## 1. Embedded Stylesheet (`styles/system.css`)

- Embedded via `embedded_assets.hydro` (`export embed system_css "styles/system.css", align=16`) and exposed via `milotic_default_css` / `milotic_load_default_css`.
- Length: 1,042 lines (21,643 bytes), MIT license.
- Declares **71 semantic `@color` tokens** (Light-mode defaults matching `css.hydro`).
- Covers:
  - Root window & layout helpers: `window`, `window:backdrop`, `box`, `main`, `nav`, `section`, `aside`, `footer`, `.row`, `.col`, `.spaced`, `.tight`, `.padded`, `.content-area`, `.between`, `.grow-col`, `.wrap-row`, `.wrap-text`, `.view`, `.card`, `.glass`, `.sidebar`, `.sidebar.glass`, `.separator`, `grid`, `split-pane`, `stack`, `scroll-view`, `overlay`.
  - Chrome: `header-bar` (`:backdrop`, `.compact`, `.flat`, child `:backdrop` and `:disabled` rules).
  - Buttons: `button` (`:hover`, `:active`, `:disabled`), `button.flat`, `button.icon-btn`, `button.suggested` / `button.suggested-action`, `button.destructive` / `button.destructive-action`, `.linked` segmented groups (`:first-child`, `:last-child`, `:checked`, `:checked:backdrop`), `back-button`, `mode-buttons`.
  - Toggles & inputs: `switch`, `check-box`, `radio-button`, `text-field`, `search-field`.
  - Ranges & numeric: `slider`, `progress-bar`, `spin-button`.
  - Lists & tabs: `list-box` (`> box` hover/active/checked/backdrop/disabled), `.clickable`, `.tab-bar`, `.card > .tab-bar`, `.tab` (hover/active/disabled/.active/.active:backdrop).
  - Feedback & metadata: `.toast`, `.info-bar` (`.info`, `.success`, `.warning`, `.error`, `.question`), `.badge` (`.neutral`, `.success`, `.warning`, `.destructive`), `.keycap`, `.placeholder`.
  - Typography: `label`, `.title-1` (24pt bold), `.title-2` (18pt semibold), `.title-3` (15pt semibold), `.title-4` (13pt semibold), `.caption` (11pt), `.dim-label`, `.accent-label`, `.monospace` (12pt mono).
  - Preferences layout: `.prefs-body`, `.prefs-sidebar`, `.sidebar-heading`, `.prefs-nav`, `.prefs-content`, `.prefs-pane`, `.prefs-section`, `.prefs-card`, `.prefs-row`, `.prefs-row-text`, `.prefs-row-title`, `.prefs-sep`, `.prefs-choice-grid`, `.prefs-choice-btn` (`.active`).

## 2. Dynamic Color Resolution (`css.hydro` and `ui_color.hydro`)

- `ui_color.hydro` defines:
  - Themes: `THEME_LIGHT = 0`, `THEME_DARK = 1`.
  - 8 Aqua 5-shade accent palettes (`ACCENT_BLUE..ACCENT_GRAPHITE`, shades `100, 300, 500, 700, 900`, 40 ARGB entries in `ACCENT_PALETTE`).
  - Neutral ramps: `SILVER_100..900` (`#FAFAFA`..`#555761`) and `BLACK_100..900` (`#666666`..`#000000`).
  - Linear-light 12-bit blending helpers (`to_linear12`, `from_linear12`, `lerp_linear_rgb`, `contrast_ink`, `fill_highlight`, `suggested_hover_bottom`, `dim_for_backdrop`, `lerp_accent_shade`).
- `css.hydro` (`resolve_builtin_token`, lines 337–588) resolves all 71 built-in tokens dynamically for Light/Dark mode and all 8 accents, plus smooth linear-light interpolation during `AppearanceMorph` (`resolve_builtin_token_blended`).
- Plain base declarations still defer to the dynamic table. Phase 3 adds explicit theme-aware overrides (Section 7).

## 3. Motion & Effects (`ui_motion.hydro` and `ui_effects.hydro`)

- `ui_motion.hydro`:
  - Durations: `DURATION_FAST_MS = 90`, `DURATION_STANDARD_MS = 120`, `DURATION_EMPHASIS_MS = 160`, `DURATION_WALLPAPER_MS = 220`, `APPEAR_MORPH_NS = 160ms`.
  - Scroll / scrollbar half-lives: `SCROLL_HALF_LIFE_MS = 45`, `SCROLLBAR_SHOW_HL_MS = 35`, `SCROLLBAR_HIDE_HL_MS = 110`, `SCROLLBAR_EXPAND_HL_MS = 45`.
  - Curves: `ease_out_cubic`, `ease_in_out_cubic`, `ease_out_quad`, exponential `step_toward_q16`, and `SmoothScroller` with `reduce_motion` support.
- `ui_effects.hydro`:
  - 6 elevation shadow tiers: `SHADOW_TIER_TOOLTIP (0)`, `SHADOW_TIER_FLOATING (1)`, `SHADOW_TIER_POPOVER (2)`, `SHADOW_TIER_WINDOW_UNFOCUSED (3)`, `SHADOW_TIER_WINDOW_FOCUSED (4)`, `SHADOW_TIER_DIALOG (5)`.
  - Gaussian / pyramid backdrop blur up to `BLUR_MAX_RADIUS = 128` with saturation and brightness grading (`BLUR_FLAG_HAS_GRADE`).

## 4. Internally Painted Control Parts (`render.hydro`)

The following control parts are currently painted procedurally in `render.hydro` using built-in tokens (and optional declarative atlas skins via `track-skin`, `fill-skin`, `thumb-skin`, `indicator-skin`):
- `paint_catch_light` / `paint_catch_light_color`
- `paint_slider_trough` and `paint_control_knob` (sliders, switches)
- `paint_toggle_box` (check-box, radio-button)
- `paint_accent_btn` and `paint_neutral_btn` (internal dialog/chooser/spin buttons)
- `paint_chrome_pill` and `paint_traffic_light_dot` / `paint_header_chrome` (CSD window controls)
- `paint_focus_ring_rect` / `paint_focus_ring`
- Procedural MIT fallback icons (`draw_fallback_search`, `draw_fallback_clear`, `draw_fallback_dialog_badge`, `draw_fallback_folder`, `draw_fallback_file`) when `core_icons.vpk` is absent.

## 5. Class-Based Behavioral Checks (`milotic.hydro`)

- `is_destructive_node` checks explicit `destructive="false"` opt-out and `destructive="true"` (`WFLAG_DESTRUCTIVE`) first, retaining `.destructive` and `.destructive-action` as migration fallbacks.
- Dialog confirmation safety uses `d.destructive` and `d.confirm_user_focused`.

## 6. Host Policy & Overlays (`milotic.hydro`, `include/milotic.h`)

- `milotic_host_policy_t` (`milotic_set_host_policy` / `milotic_get_host_policy`) decouples primary modifier, chrome layout, window controls, resize borders, path separators, and activation rules from UIML and CSS.
- Floating overlays (tooltips, context menus, popovers, modal dialogs, file choosers) are managed by `milotic.hydro` with `milotic_set_node_anchor`, `milotic_set_node_pos`, `milotic_raise_node`, and `milotic_set_window_controls`.
- Public CSS lifecycle APIs: `milotic_default_css`, `milotic_load_default_css`, `milotic_load_css`, `milotic_append_css`, `milotic_reload_css_bytes`, `milotic_reload_css`.

## 7. Phase 3: Independent styles and host behavior

- **Theme-aware colors:** `@color` accepts `light-dark(...)` for custom names and built-in overrides, including live accent branches. Overlay declarations take priority. Plain base declarations preserve Jirachi v0.1.0's dynamic colors.
- **Internal controls:** `TOK_FLAG_OVERRIDE` propagates built-in overrides to `tree.token_overrides`. All internally painted controls in `render.hydro` that use `css.token_color` see the same palette as CSS rules, including switch knobs, slider troughs and focus rings. Custom names alone do not remap built-in parts.
- **Input semantics:** `destructive="true"` protects consequential actions even with `HOST_CLICK_THROUGH` (and `destructive="false"` explicitly opts out of class fallback). C hosts forward activating clicks via `milotic_pointer_button_ex(..., MILOTIC_POINTER_FLAG_ACTIVATING)`. `HOST_SELECT_ON_FOCUS` and `HOST_NATURAL_SCROLL` independently control Tab selection and wheel direction. These behaviors require input tests, not frame comparisons.
- **Independent embedding & bare diagnostic:** `embedded_assets.hydro` exposes `breeze_css_slice()`, `luna_css_slice()` and `bare_css_slice()` for the corresponding files in `fidelity/styles/`. Pass one pointer/length pair to `milotic_load_css`. Under `--prune`, unused embeds contribute no stylesheet bytes. `bare.css` strips authored chrome without overriding built-in tokens, intentionally exposing residual procedural paint as a diagnostic.

### Desktop gallery

With Jirachi's catalog at `../jirachi/specimens/catalog.json` (or pass `--catalog`), run:

```sh
make jirachi-gallery
build/jirachi_gallery --css fidelity/styles/breeze.css
build/jirachi_gallery --css fidelity/styles/luna.css
```

`tools/gallery_main.asm` uses the same native GUI startup and host procedure tables as packaged applications. Interactive `--width` and `--height` are logical points, while `--headless-ppm` dimensions are pixels. Keep desktop scaling separate from the stylesheet; see [display scale and overrides](../README.md#desktop-and-gallery-scaling).

The gallery recognizes these stylesheet filenames and chooses the corresponding KDE or Win32 host preset unless `--policy` overrides it. The gallery owns the single draggable caption and the toolbar below it. **Examples** opens the catalog; the native layouts start with that sidebar closed. `--specimen files`, `settings` and `editor` use the embedded compositions in `tools/gallery/breeze/` (Dolphin, System Settings, Kate) and `tools/gallery/luna/` (Explorer, Display Properties, Notepad). These are interactive design specimens, not working file managers or editors. Other pages reuse the shared catalog documents without a second set of window controls.

The visual targets are [Plasma 6.3 Breeze metrics](https://github.com/KDE/breeze/blob/Plasma/6.3/kstyle/breezemetrics.h), [Breeze Light colors](https://github.com/KDE/breeze/blob/Plasma/6.3/colors/BreezeLight.colors) and the [Windows XP Visual Guidelines](https://ia801607.us.archive.org/20/items/XPGuidelines/GUIXP.pdf). Folder illustrations are original VEX. The gallery uses the configured GLYF fonts and VPK icons, not proprietary system assets. Luna's dark palette is an adaptation, not a shipping XP scheme. `make verify-gallery` uses Chai (`CHAI_BIN=...` to override) to check the rendered compositions, not native OS reference images.

### Shared-tree comparisons

From the repository root, `make compare-styles` compares Bare, Breeze and Luna under Pantheon against `fidelity/baselines/pantheon-default.json`, and varies host policy across KDE, macOS and Win32. For another reference manifest, use `--css STYLE --compare MANIFEST`. `make verify-baseline` verifies the 13/13 Jirachi v0.1.0 baseline, and `make test-phase3` runs the generality, production-style, destructive, and host-policy tests.

**Intentional differences:** `.linked` still collapses shared borders in horizontal groups, and header tinting remains opt-in through `header_tint_active`. Neither behavior is selected by stylesheet filename.

