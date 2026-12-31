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
- **Extraction gap to track**: Built-in token lookup currently takes precedence over base-sheet `@color` definitions unless the override comes from an overlay sheet (`sheet.is_overlay ~= 0`). Alternative styles that redefine standard token names in a base sheet must be tested carefully against this precedence rule.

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

- `is_destructive_node` (`milotic.hydro:3199`) inspects CSS classes `"destructive"` and `"destructive-action"` to block activating clicks on destructive controls (`milotic.hydro:4030`).
- Dialog confirmation safety (`milotic.hydro:4462`) already uses a semantic field (`d.destructive` and `d.confirm_user_focused`) rather than a class name — this is the target model for retiring class-based behavioral checks in future phases.

## 6. Host Policy & Overlays (`milotic.hydro`, `include/milotic.h`)

- `milotic_host_policy_t` (`milotic_set_host_policy` / `milotic_get_host_policy`) decouples primary modifier, chrome layout, window controls, resize borders, path separators, and activation rules from UIML and CSS.
- Floating overlays (tooltips, context menus, popovers, modal dialogs, file choosers) are managed by `milotic.hydro` with `milotic_set_node_anchor`, `milotic_set_node_pos`, `milotic_raise_node`, and `milotic_set_window_controls`.
- Public CSS lifecycle APIs: `milotic_default_css`, `milotic_load_default_css`, `milotic_load_css`, `milotic_append_css`, `milotic_reload_css_bytes`, `milotic_reload_css`.

## 7. Concrete Generality Gaps Exposed by `bare.css` and `breeze.css`

Running `make compare-styles` against `fidelity/styles/bare.css` and `fidelity/styles/breeze.css` surfaced two concrete engine limitations to address in Phase 3:

1. **Procedurally painted control parts ignore non-built-in styles**: On `materials_*` (pure boxes/cards/tabs/glass), `bare.css` and `breeze.css` produce identical hashes across Light/Dark because they use custom `@color` tokens. On `controls_*` (which include `switch`, `check-box`, `radio-button`, `slider`, `progress-bar`, `spin-button`), changing `theme` or `accent` still alters pixels because `render.hydro` reads built-in Pantheon tokens (`css.token_color`) directly for those internal parts unless atlas skins are attached.
2. **Custom `@color` tokens are theme-static**: Only the 71 built-in tokens in `css.hydro` switch dynamically between Light/Dark and accents. External styles using their own `@color` names cannot yet express Light/Dark or accent-derived values purely in CSS without a general theme-conditional or color-derivation mechanism.

