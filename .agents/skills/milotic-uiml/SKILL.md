---
name: milotic-uiml
description: Author, debug, or extend Milotic .uiml widget trees, attributes, text, and named event handlers. Use for markup and parser diagnostics, not browser HTML.
---

# Milotic UIML

Start with `examples/desktop_app/app.uiml` for a complete window. For a small interaction, pair this tree with the `milotic-css` and `milotic-bindings` examples:

```xml
<window title="Editor">
  <header/>
  <box class="actions">
    <label id="status">Ready</label>
    <button id="save" class="suggested" on-click="on_save">Save</button>
  </box>
</window>
```

## Build the tree

- Use UTF-8 without a BOM, LF endings, one root, lowercase hyphenated tag names, quoted attributes and explicit closing tags or `/>`. Do not repeat attributes.
- Put text directly in `label`, `button`, `back-button`, `check-box` or `radio-button`. Wrap text inside a container in a `label`. Escape with `&amp;`, `&lt;`, `&gt;`, `&quot;` or `&apos;`, not numeric references.
- Use stable, case-sensitive IDs for script lookups (duplicates fail at the second `id` attribute) and whitespace-separated classes for reusable styles. Classes are case-sensitive and deduplicated; the document string arena, not a per-node count, bounds the set. A `stack` selects a child by ID (`active="page-controls"`); a `header-bar` places children with `slot="start"`, `center` or `end`.
- Choose `main`, `nav`, `section`, `aside` or `footer` for meaningful regions. They lay out like `box`; wrap their text in `label`. Reserve `header` for the window title bar, not a content region.
- Use `<input>` for text or set `type="search"`, `"checkbox"`, `"radio"` or `"number"`. Use `value` for entry content and child text for checkbox/radio captions. Close with `</input>`, not the equivalent native tag.
- Use `<input bind="query"/>` with `<label bind-text="query"/>` for a two-way entry and read-only mirror. `bind` follows the control type. Explicit `bind-*` attributes and `class-active="selected"` are one-way. Use signal names, never expressions. See `docs/uiml-and-css.md` for property types.
- Name handlers, never inline code. Registrations are independent: use `on-input` and `on-submit` together on a text entry, `on-toggle` on a switch and `on-change` on a slider. An unknown `on-*` name or empty handler fails parsing. Registration does not make a widget emit a new event. Script eval checks every live registration, including rarely used events: provide a callable global or register a native handler first.

Delegate `on-click`, `on-double-click`, `on-toggle`, `on-change`, `on-input` and `on-submit` to ancestors when appropriate. They bubble unless a handler stops propagation. Use `on-focus` / `on-blur`, `on-key-down` / `on-key-up`, `on-pointer-down` / `up` / `move` / `enter` / `leave`, `on-scroll`, `on-mount`, `on-unmount` and window `on-resize` for opt-in notifications. Use `on-select` for list selection and `on-drag-start`, `on-drag-over`, `on-drop` for local drags. Unmount receives the former ID, not a live widget. See `docs/uiml-and-css.md` for payloads.

Use `<range-2d min-x="-10" max-x="10" step-x="2" bind-x="pan" bind-y="level" on-change="move"/>` for a single captured XY gesture. Each axis defaults to 0..100, step 1. Use distinct integer signals. X increases right and Y down from the top left. `value-x` and `value-y` specify initial values; steps must be positive and each maximum greater than its minimum.

For keyed rows load a separate template document such as `<button id="run" bind-disabled="locked" on-click="run"><icon bind-name="glyph"/><label bind-text="title"/></button>`. Local IDs are resolved with `milotic_find_row`, not document `milotic_find`. See `tests/c_api_test.c` (`test_row_template`).

In `<overlay>`, put the base content first. Use `x` and `y` for absolute child offsets, or pass the host's viewport point to `milotic_set_node_anchor` for measured placement. Anchors do not create modal popovers or move focus.

A `<canvas>` with native graph data exposes the graph role unless a desktop preview takes precedence. An explicit `role` (for example `role="img"`) overrides that inference without changing rendering. Query it with `milotic_a11y_get_role`.

For large logs, reserve an empty `<scroll id="log"/>` for a native virtual provider. Compile the keyed row template in a separate context; keep selection in the model, not in recycled controls. See `docs/uiml-and-css.md` under Virtual logs and lists.

Entry navigation, deletion, wrapping and ellipsis keep common combining marks, paired flags and joined emoji together. This is not full Unicode segmentation, bidi or shaping. Glyph coverage depends on the loaded GLYF pack.

## Diagnose and extend

Pass a `milotic_diagnostic_t` to `milotic_load_uiml`. On failure report `error_code`, `line`, `column` and `byte_off`. On success, check important IDs with `milotic_find` and exercise the interaction: `apply_attr` in `uiml.hydro` can ignore unknown attributes.

Use `docs/uiml-and-css.md` sections 2-3 for the grammar and widget reference. Check actual tag spellings and text support in `types.hydro` (`lookup_tag`, `is_text_leaf_tag`). For parser changes, cover both accepted markup and the corresponding failure in `tests/c_api_test.c`; run `make test`. Edit Hydro sources, not the generated `.asm` files in `build/gen/`.
