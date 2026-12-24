---
name: milotic-css
description: Style Milotic UIML with scoped CSS, theme tokens, flex and grid layout. Use to debug rejected selectors, incorrect sizing, cascade issues, or CSS engine changes.
---

# Milotic scoped CSS

Look for an existing class or semantic color in `styles/system.css` first. Keep app overrides in the app stylesheet, as in `examples/desktop_app/app.css`. For the `milotic-uiml` editor:

```css
.actions {
  direction: row; align: center; gap: 8pt; padding: 12pt;
  > label { grow: 1; }
  .suggested { &:hover { background: @accent; } }
}
#save { min-width: 88pt; }
```

Load `milotic_load_default_css` then `milotic_append_css` to keep the system theme. Use `milotic_load_css` to replace it. Check each result against `MILOTIC_OK` and report the diagnostic location before continuing.

## Translate layout intent

- Use `direction`, `align`, `justify`, `grow` and `shrink`, not browser `flex-*` properties. For a grid use `display: grid; grid-columns: 120pt 1fr;`.
- Sizes include borders and padding. Use integer `pt` lengths or bare `0`, not `px` or `rem`. Use percentages only where accepted, such as `width`. Check minimums and padding before fixing a clipping issue with a larger window.
- Put declarations before nested blocks. A nested `.title` matches descendants, `> button` matches children and `&:hover` extends the current selector. Only use `&` at the beginning of a nested selector. Parent and child lists expand to all combinations.
- `main`, `nav`, `section`, `aside` and `footer` default to column flex layout but do not match `box`. Target them directly, e.g. `main > nav`, or share a class.
- For virtual scroll rows keep vertical margins and gaps zero. The provider supplies outer row heights and inner viewport dimensions in points. Match `text-overflow: wrap` label metrics with `milotic_wrapped_height` and remeasure on font changes.
- `header`, `scroll`, `split`, `list` and `progress` match the same widgets as `header-bar`, `scroll-view`, `split-pane`, `list-box` and `progress-bar`.
- Style the input family with `input`, or narrow it with `input[type="search"]` or nested `&[type="search"]`. This also matches `search-field`. Only exact double-quoted `type` filters on `input` are supported.
- Use whitespace for descendants and `>` for direct children. Combine them as in `.settings > .row label`. Sibling combinators are unsupported. Use comma lists to share declarations. Use `:hover`, `:active`, `:focus`, `:checked`, `:disabled`, `:backdrop`, `:first-child` or `:last-child` (also `:first` and `:last`), not functional pseudo-classes.
- For reactive styling, use `class-loading="busy"` in UIML and `&.loading` in a nested rule. `bind-hidden` controls the built-in `hidden` class. A state write updates class membership before the next style pass.
- Prefer semantic colors that follow appearance changes. Define custom tokens before use, e.g. `@color marker #3678cc;` then `color: @marker;`. Eight-digit CSS hex is `#RRGGBBAA`, not host ARGB.

Use `slider { track-skin: 1; fill-skin: 2; thumb-skin: 3; }` for native slider parts and `input[type="checkbox"] { indicator-skin: 4; &:checked { indicator-skin: 5; } }` for complete indicators. Radio buttons also use `indicator-skin`. For `range-2d`, `skin` covers the surface and `thumb-skin` follows the two-axis marker. Use case-sensitive names such as `thumb-skin: volume_knob` after `milotic_set_named_skins`, or one-based frame IDs; `none` restores native drawing. A custom track omits the default accent fill.

For a decorative overlay use `pointer-events: none` (the entire subtree is skipped). For a backdrop use `pointer-events: block` to stop unclaimed input while keeping child controls interactive. `auto` is the default.

## Trace a missing style

Use F12 or `--inspect` in Studio. Drag the toolbar or use `--inspect-dock right` to reflow content beneath the full-width header. On Linux, use Detach for the original viewport, then Dock to return. Click an Elements row, use the top-left picker without activating a widget, or launch with `--inspect-id save`. Scroll Styles for normalized selectors (strongest first), authored declarations and first declaration lines. Use Computed for resolved values and bindings, Layout for geometry and box edges, and Stats for frame and GLYF costs. Add `--app-css examples/desktop_app/app.css` on Linux or macOS and press F5 after editing. This replaces the app layer rather than accumulating rules. Check stderr for load errors; a failed reload keeps the previous styles. Check size, face and ppem. Use `milotic_inspect_rules` after tick for compiled rule indices in cascade order, not source line numbers. Disable inspection before benchmarking.

IDs and classes match exact case-sensitive names. Compound class selectors have no fixed class count; `MILOTIC_ERR_CSS_NAMES` means the shared selector name pool is full (increase `max_rules`). Check the class and ancestor chain, current state, then specificity and source order. Compare ID counts first, then classes and states, then tags; later ties win. Remove `hidden` to reveal a node; it overrides even an explicit `display` rule.

Consult `docs/uiml-and-css.md` sections 4-5, then `css.hydro` (`parse_compound`, `lookup_prop`, `resolve_node`) for current support. For geometry, inspect `layout.hydro` and read `milotic_get_node_rect` after a tick. Exercise actual app CSS in light and dark modes and at narrow widths. For resolver changes, compare `make bench BENCH_ONLY=style` before and after: `style` updates eight switch branches; `style-full` also changes backdrop. Check ancestor matches, inherited properties and repaint bounds after geometry changes. Keep shared, tag and ID candidates in cascade order. For engine changes add a focused case in `tests/c_api_test.c` and run `make test`.
