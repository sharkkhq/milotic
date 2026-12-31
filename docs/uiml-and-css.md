# Milotic UIML v1 & Scoped CSS v1 Specification

**Status:** Normative Specification, v1.0 (Finite Scope — Anti-Browser-Creep Gate)  
**Scope:** Declarative UI markup (**UIML**, `.uiml`) and scoped styling (**CSS**, `.css`) implemented by Milotic (`types.hydro`, `uiml.hydro`, `css.hydro`, `styles/system.css`).

---

## 1. Purpose & Anti-Browser-Creep Invariant

Milotic is a freestanding, zero-hidden-allocation client-side UI framework for native desktop applications. The embedded style is one use of the language, not its specification.

- **UIML describes structure, semantics and behavior.** Compose a settings card with `<section class="card">` and ordinary controls. A distinct visual treatment alone does not justify a new element.
- **CSS describes reusable layout and painting operations.** A style can combine a background, border and shadow into a card. The recipe belongs in the stylesheet, not in a `card` property or keyword.

For a proposed extension, show what existing primitives cannot express, how a different design system could use the same capability and how it preserves bounded resource use. The [design roadmap](../WISHLIST.md#design-system-and-native-fidelity) does not extend the v1 grammar.

Any tag, selector combinator, at-rule, or CSS property outside the finite tables in Sections 2–5 is **forbidden by default** and rejected at parse time with line/column diagnostics. Extending the language requires an explicit amendment to this specification justified against Section 7 (Refusal Ledger).

---

## 2. UIML v1 (`.uiml`) — Strict Single-Pass Grammar

UIML is strict UTF-8 element markup parsed in **one linear pass** using an explicit bounded stack (`MAX_DEPTH = 32`, zero recursion, zero backtracking, zero tag-soup recovery).

```ebnf
document   = { ws | comment }, element, { ws | comment }, EOF ;
element    = "<", tag, { ws1, attr }, ws, "/>"
           | "<", tag, { ws1, attr }, ws, ">", { child }, "</", tag, ">" ;
child      = element | comment | text_run ;   (* text_run permitted ONLY inside text leaf tags *)
attr       = ident, "=", "\"", attr_chars, "\"" ;
comment    = "<!--", comment_chars, "-->" ;   (* non-nested *)
tag        = lower, { lower | digit | "-" } ;
ident      = lower, { lower | digit | "-" } ;
ws         = { " " | "\t" | "\n" } ;
ws1        = ( " " | "\t" | "\n" ), ws ;
```

### 2.1 Strict Parse Invariants

1. **UTF-8 & Line Endings:** UTF-8 BOM (`EF BB BF`, `ERR_BOM`) and bare CR (`0x0D`, `ERR_BARE_CR`) are immediate parse errors. Only LF (`\n`), HT (`\t`), and SP (` `) are recognized as whitespace.
2. **No Tag-Soup Recovery:** Empty input, unclosed tags (`ERR_UNCLOSED_TAG`), mismatched closing tags (`ERR_MISMATCHED_TAG`), unknown tags (`ERR_UNKNOWN_TAG`), unquoted attributes (`ERR_UNQUOTED_ATTR`), duplicate attributes on the same element (`ERR_DUPLICATE_ATTR`, up to 32 attributes tracked per tag), `<` inside attribute values (`ERR_SYNTAX`), and trailing content after the root element (`ERR_TRAILING_CONTENT`) all fail immediately with `(error_code, line, column)`.
3. **Exactly 5 Entities:** Only `&amp;` (`&`), `&lt;` (`<`), `&gt;` (`>`), `&quot;` (`"`), and `&apos;` (`'`) are decoded in attribute values and text runs. Numeric character references, DTDs, CDATA sections, processing instructions, and all other named entities fail with `ERR_INVALID_ENTITY`.
4. **No Mixed Inline/Block Content:** Non-whitespace text runs are permitted **only** inside the 5 designated text-bearing leaf tags:
   - `<label>`
   - `<button>`
   - `<back-button>`
   - `<check-box>`
   - `<radio-button>`

   Non-whitespace text inside any other element fails with `ERR_UNEXPECTED_TEXT`. Leading and trailing ASCII formatting whitespace (` `, `\t`, `\n`) is trimmed from text runs; whitespace-only runs between container children are discarded without consuming string-arena space.
5. **Comments:** Non-nested `<!-- ... -->` comments are stripped during parsing. Unterminated comments fail with `ERR_SYNTAX`.
6. **Declarative Event Attributes (No Inline Code):** Event attributes (`on-click`, `on-change`, `on-toggle`, `on-input`, `on-close`, `on-submit`, `on-drop`, `on-double-click`, `on-context-menu`) name a handler identifier dispatched by the host controller or scripting bridge. Inline executable code is never evaluated. Unknown `on-*` attributes and empty handler names are parse errors. Each registration is independent; only events emitted by the widget can invoke it.

---

Native hosts register names with `milotic_register_handler` after loading the document. The callback receives context, event and caller data. Reject duplicate registrations or explicitly unregister before replacing one. `milotic_validate_handlers` checks native-only linkage. `milotic_dispatch` consumes one registered event and leaves unmatched events pending. Runtime pumps try native handlers before scripts. Each successful nonempty script evaluation checks all live `on-*` names against native registrations and callable script globals, without invoking handlers. Pumps repeat the check after registration or document changes and recheck queued widget callbacks before delivery, since callbacks and jobs can reassign globals. An unresolved name returns the runtime's `ERR_HANDLER` (`-4`) and appears in `last_output`. Evaluation effects are not rolled back: define the missing function or correct the registration and pump again. For multi-file setup, evaluate helpers before loading UIML. JavaScript handlers must be own data properties of the global object, not accessors. Do not retain event pointers or reenter dispatch.

Additional notifications are opt-in. `on-focus`, `on-blur`, `on-mount` and `on-unmount` receive `(id)`. Mount runs after successful parsing or first dynamic registration. Removing children queues unmount with the former ID, not a recycled node (`node_id = -1`, ID in `text_ptr`); replacing the document discards its queue. `on-key-down` and `on-key-up` receive `(id, hid, modifiers)`. `on-pointer-down`, `on-pointer-up`, `on-pointer-move`, `on-pointer-enter` and `on-pointer-leave` receive `(id, x, y)` in logical points. `on-scroll` receives wheel deltas `(id, dx, dy)` per axis. Window `on-resize` receives `(id, width, height)` on viewport changes. In the native event these numeric pairs are `value` and `aux`. Check `milotic_take_event_error` for queue overflow from notifications.

`on-drag-start` opts a widget into a local drag on the first captured motion. `on-drag-over` and `on-drop` target the closest registered destination under the pointer. They receive `(id, x, y)` with the source ID in the event text. Releasing after a drag does not click. `on-select` on a list receives `(id, zero_based_index, row_node)` in addition to the normal row change event.

`click`, `double-click`, `toggle`, `change`, `input` and `submit` bubble from the target through registered ancestors, in order. Positional callbacks still receive the original ID. Widget handler names use the document and event arenas, not a fixed-length callback buffer. In a callback, `ui.event()` (Lua `ui:event()`) returns a snapshot with numeric `type`, target and receiver indices (`target`, `current_target`), their IDs (`id`, `current_id`), `value`, `text`, pointer coordinates, timestamp in milliseconds and applicable `checked`, `key` or `modifiers` fields. Use `ui.stop_propagation()` to skip further ancestors. Only a host close request is cancelable: `ui.prevent_default()` inside `on-close` suppresses the subsequent host request. Native equivalents are `milotic_event_get` and `milotic_event_control`. Read the snapshot before another poll or input.

### Document signals

```xml
<window>
  <input bind="query"/>
  <label bind-text="query"/>
  <switch bind="busy"/>
  <button bind-disabled="busy" class-loading="busy" on-click="save">Save</button>
</window>
```

Signal names are case-sensitive `[A-Za-z_][A-Za-z0-9_-]*`, not expressions. Load the document before setting state. Each signal starts unset; markup provides the initial presentation. A write updates all live bindings synchronously, with style, layout and paint deferred to the normal frame. Unchanged values do nothing. A reload replaces the state. Signal names, values and bindings share the document string arena.

- `bind` is two-way on text/search entries (string), sliders and numeric inputs (integer), switches, checkboxes and radios (boolean). User edits publish before callback dispatch. State writes never generate input events.
- `bind-text` formats strings, signed 32-bit integers, fixed-point fractions or booleans on text leaves. `bind-value` targets entries, sliders, numbers and progress. Script fractions round to the nearest thousandth (ties away from zero). `MILOTIC_FIXED` stores the scaled signed integer: 0.5 maps to 500 on progress. `bind-checked`, `bind-disabled`, `bind-enabled`, `bind-hidden` and `class-NAME` take booleans. `bind-active` selects a stack child by ID; `bind-name` sets an icon name. These explicit forms are one-way. Use only one binding for a control's primary property.
- C/Sapphire: `milotic_state_get` / `milotic_state_set` in `include/milotic.h`. Hydro: `signals.get` / `signals.set` with `signals.Value`. Lua, Python and JavaScript: `ui_state_get("query")` and `ui_state_set("query", "draft")`. Check the setter's boolean result. Clear with `nil`, `None` or `null`. A native input return of `MILOTIC_EVENT_BINDING_ERROR` means publication failed after the control changed.

### Keyed rows

Compile a reusable subtree with `milotic_load_uiml` in a separate, immutable template context. Its root is one row; for example:

```xml
<button id="action" class="tool" bind-disabled="locked" on-click="run">
    <icon bind-name="glyph"/>
    <label id="caption" bind-text="title"/>
</button>
```

Give `milotic_reconcile(ctx, parent, template_ctx, rows, count, &diag)` a dedicated, initially empty container and an ordered snapshot of `milotic_row_t` values. Keep the template context alive and unchanged; row field data is copied. Supply exact name and string byte lengths. `bind-text` and `bind-name` take strings; `bind-disabled`, `bind-enabled` and `bind-checked` take booleans; `bind-value` takes integers for numeric controls. Templates use one-way bindings, not editable `bind` or computed observers. Each row must supply every referenced field exactly once. Duplicate signed keys or bad fields report the zero-based row in `diag.byte_off`.

Instances retain their node handles and focus across reorder. Use `milotic_find_row(ctx, parent, key, "caption", 0)` for a local ID and `NULL, 0` for the root. Scoped IDs do not enter global `milotic_find`. Read `item_key` from the structured event, including on unmount. Pass an empty snapshot to remove all items; slots and string buffers are reused at their high-water sizes until document reload. Do not mutate generated child lists directly. See `test_row_template` in `tests/c_api_test.c`.

### Virtual logs and lists

Use an empty `<scroll id="log"/>` and a separate keyed row template. Include `milotic_virtual.h` for the C provider or submit a `milotic_virtual_window` directly from native code. The host owns retention and selection. Use unique signed keys, not array indices, and bind the selected state from your model. Only mounted keys resolve through `milotic_find_row`; read `item_key` on actions rather than saving node indices.

1. Allocate `int32_t bit[capacity]` for retained heights, `milotic_row_t rows[room]` and `int32_t offsets[room+1]` for the visible rows plus overscan on both sides. Call `milotic_virtual_init` once per document/view. Set `follow_tail = 1` to start at the end and follow appends only while at the bottom.
2. Tick to resolve styles. Supply a `milotic_provider_t`: `measure` returns a positive outer height in points at the given width, `read` supplies the keyed row with fields valid through refresh. For wrapping use `milotic_wrapped_height` with a resolved node styled like the label, its outer width and exact text bytes. Include any other row chrome in the height. Total extent including scroll insets must fit signed 32-bit points.
3. Call `milotic_virtual_refresh` on model or viewport changes and after scrolling, including animated ticks. Pass the new count, number removed from the front since last success, and inner viewport dimensions in points. Remaining keys must retain order. Set `refresh_fields` for data changes like selection and `remeasure` for typography or height changes. Width changes remeasure automatically. Retry a failed transition with the same dimensions and counts before further edits. Tick after a changed window before painting.

The provider owns vertical spacing: use zero row margins and include gaps in measured heights. Appending measures only new records. Width changes measure every retained record to keep the scrollbar exact. Scroll lookup and each height insertion use a circular Fenwick index (four bytes per capacity slot, logarithmic work). A surviving first visible key keeps its intra-row offset, clamped if the row shrinks. If trimmed away, the first remaining row becomes the anchor. See `tests/virtual_test.c` for a complete provider.

### Computed signals and watchers

```js
ui.computed("total", "price qty", () => ui_state_get("price") * ui_state_get("qty"));
ui.watch("total", () => ui_state_set("status", "Total: " + ui_state_get("total")));
```

Pass a function and space-separated dependencies to `ui.computed` and `ui.watch` (Lua: `ui:computed` and `ui:watch`). Registration returns false for invalid names, duplicate producers, cycles or exhausted storage. Initialize inputs before the first pump. Each computed function returns a scalar; do not write other state inside it. Its output is read-only outside that calculation. Watchers run for changes, not registration. Repeated writes before dispatch coalesce. Pumps evaluate pending computations in dependency order before watchers and between event callbacks. Feedback that would run an observer twice in a batch is an error (`-3`).

Native hosts use `milotic_observe` with a positive callback token. Drain `milotic_begin_reaction` until zero. For each token, run its callback and check `milotic_end_reaction`; a computed callback must set its declared output exactly once. Hydro exposes `signals.observe`, `begin_reaction` and `end_reaction`. The graph is document-local and uses no background polling.

## 3. Native widgets and semantic spellings

Unknown tag names fail with `ERR_UNKNOWN_TAG`. Use `header`, `scroll`, `split`, `list` and `progress` as shorthand for `header-bar`, `scroll-view`, `split-pane`, `list-box` and `progress-bar`. Both spellings select the same native widget in CSS and work in `ui_add`. Closing tags must match the opening spelling exactly.

`<input>` defaults to `type="text"`. The exact, case-sensitive values `text`, `search`, `checkbox`, `radio` and `number` select `text-field`, `search-field`, `check-box`, `radio-button` and `spin-button` respectively. Their attributes, events and text rules still apply: `<input type="checkbox">Remember me</input>` accepts a caption; text entries use `value`. Unknown or empty types fail at the `type` attribute.

### 3.1 Common Attributes (All Tags)

| Attribute | Values & Behavior |
| :--- | :--- |
| `id` | Optional, case-sensitive document identifier. A duplicate reports `MILOTIC_ERR_DUPLICATE_ID` at the second attribute. A failed `milotic_set_id` preserves the old ID; clearing it or removing the node releases the name. |
| `class` | Whitespace-separated, case-sensitive set of CSS class names. Order is irrelevant and repeated names count once. `milotic_add_styled_node` and both forms of script `ui_add` allocate the ID and class list together or insert nothing. |
| `disabled` | `"true"` sets `:disabled` state |
| `destructive` | `"true"` marks a consequential action; `"false"` explicitly opts out (overriding `.destructive` / `.destructive-action` class fallback). A click that activates the window cannot trigger a destructive action, even with `HOST_CLICK_THROUGH`. |
| `slot` | `"start"` \| `"center"` \| `"end"` (HeaderBar child placement) |
| `tooltip` | Hover tooltip text string |
| `tooltip-placement` | `"top"`, `"top-start"`, `"top-end"`, `"bottom"`, `"bottom-start"`, `"bottom-end"`, `"left"`, `"left-start"`, `"left-end"`, `"right"`, `"right-start"`, `"right-end"`, `"auto"`, `"auto-start"`, `"auto-end"`, `"center"` |
| `on-click`, `on-change`, `on-toggle`, `on-input`, `on-close` | Independent handler names for activation, value changes, toggles, edits and window close requests |
| `on-submit`, `on-drop` | Independent names for entry submission and host file drops |
| `on-double-click` | Double-click handler name |
| `on-context-menu` | Secondary-click context-menu handler name |

Mark the action independently of its appearance: `<button destructive="true" on-click="erase">Erase</button>`. During migration, `.destructive` and `.destructive-action` still trigger protection when `destructive` is omitted. Setting `destructive="false"` explicitly opts a node out of destructive protection, overriding class-based fallback. C hosts must forward activating clicks with `milotic_pointer_button_ex(..., MILOTIC_POINTER_FLAG_ACTIVATING)` so Milotic can distinguish activation clicks from ordinary presses.

### 3.2 Top-Level & Window Chrome (3 Tags)

| Tag | Role | Tag-Specific Attributes |
| :--- | :--- | :--- |
| `<window>` | Root window container (resizable by default) | `title`, `width`, `height`, `min-width`, `min-height`, `resizable` (`"true"`\|`"false"`), `frameless` (`"true"`) |
| `<header-bar>` | Client-side header bar with `start`/`center`/`end` slots, window buttons (governed by `HostPolicy`), drag-move & double-click maximize | `title`, `label` |
| `<back-button>` | Pointed back-navigation button (text leaf) | `label`, `on-click` |

### 3.3 Layout Containers

Use `<main>` for primary content, `<nav>` for navigation, `<section>` for a related group, `<aside>` for supporting content and `<footer>` for closing content. They share `<box>` layout and attributes, but each has its own CSS selector. Use a shared class for styles that should apply across container types.

| Tag | Role | Tag-Specific Attributes |
| :--- | :--- | :--- |
| `<box>` | Generic Flex container (default `display: flex`, `direction: column`) | `direction` (`"row"`\|`"horizontal"`), `gap`, `min-width`, `min-height` |
| `<grid>` | Explicit 2D Grid container (default `display: grid`, `gap: 12pt`) | `columns` (integer `1..16` -> `repeat(n, 1fr)`), `gap`, `min-width`, `min-height` |
| `<split-pane>` | Resizable two-child horizontal or vertical pane (default `direction: row`, `220pt` split) | `direction` (`"row"`\|`"horizontal"`), `position` (initial split offset in `pt`) |
| `<stack>` | Single-visible-child view switcher | `active` (child `id` to display) |
| `<scroll-view>` | Clipped scrollable viewport with overlay scrollbars (default `overflow: scroll`) | `min-width`, `min-height` |
| `<list-box>` | Vertical selectable row list (direct children act as selectable rows) | `gap` |
| `<overlay>` | Base child + floating overlay children (e.g., toasts, popovers, badges) | — |

### 3.4 Interactive Controls (9 Tags)

| Tag | Role | Tag-Specific Attributes |
| :--- | :--- | :--- |
| `<button>` | Push, flat, suggested, destructive, or linked button (text leaf) | `label`, `icon`, `on-click` |
| `<mode-buttons>` | Segmented control | `items`, `selected` (0-based index), `on-change` |
| `<switch>` | Pill toggle switch (`44pt × 24pt`) | `checked` (`"true"`), `on-toggle` |
| `<check-box>` | Checkbox (text leaf) | `label`, `checked` (`"true"`), `mixed` (`"true"`), `on-toggle` |
| `<radio-button>` | Radio button (text leaf) | `label`, `group` (radio group name; defaults to sibling scope), `checked` (`"true"`), `on-toggle` |
| `<text-field>` | Single-line UTF-8 editable text entry | `value`, `placeholder`, `password` (`"true"`\|`"false"`, masks rendered glyphs with `*` and blocks copy/cut), `on-input`, `on-submit` |
| `<search-field>` | Search entry with search and clear icons | `value`, `placeholder`, `on-input`, `on-submit` |
| `<range-2d>` | Two signed integer axes, top left minimum, X right, Y down | `min-x`, `max-x`, `step-x`, `value-x` and Y equivalents; `bind-x`, `bind-y`, `on-change` |
| `<slider>` | Continuous/stepped range slider | `min` (default `0`), `max` (default `100`), `step` (default `1`), `value`, `on-change` |
| `<spin-button>` | Numeric stepper field | `min` (default `0`), `max` (default `100`), `step` (default `1`), `value`, `on-change` |

### 3.5 Display & Media (6 Tags)

| Tag | Role | Tag-Specific Attributes |
| :--- | :--- | :--- |
| `<label>` | Styled single-line or wrapped text leaf | `label` (or element text content) |
| `<progress-bar>` | Determinate progress bar | `fraction` (`0.0`..`1.0`, parsed to `0..1000` integer permille) |
| `<icon>` | Symbolic or full-color icon from icon pack or procedural fallback | `name` (or `icon`), `size` (`1..256` pt, default `16`) |
| `<vector>` | Vector or raster artwork asset | `src` (or `name`), `width`, `height` |
| `<canvas>` | Custom drawing / chart / pixel-buffer surface | `width`, `height` |
| `<viewport-3d>` | Zero-copy native `std/gfx` 3D GPU swapchain surface (Porygon underlay punch-through / `QUAD_VIEWPORT_3D` / bound RGBA `MediaSlot`) | `viewport-id` (`u32`), `present-mode` (`"vsync"`\|`"mailbox"`), `aspect-ratio` (`"W:H"`\|`"W/H"`\|decimal), `width`, `height`, `min-width`, `min-height`, `style`, `data` |

To attach a persistent annotation to a viewport location, use `milotic_set_node_anchor` on any non-base `<overlay>` child. Provide a rectangle in logical viewport points (zero width and height for a point), `MILOTIC_PLACE_*` alignment, gap and optional `MILOTIC_ANCHOR_FLIP | MILOTIC_ANCHOR_CLAMP`. The solver uses the current measured size in the same tick. Subsequent position-only updates reuse the arranged subtree. This does not open a popover or change focus. `NULL` restores normal placement, including `x`/`y` offsets. Use `pointer-events: none` for decorations.

*Transient surfaces (context/dropdown menus, anchored popovers, toasts, modal dialogs, and file choosers) are managed by Milotic's overlay layer either around nodes inside `<overlay>` or via runtime API calls (`menu_begin*`, `popover_show`, `dialog_show*`, `file_chooser_open`) without requiring extra UIML tags.*

---

## 4. Scoped CSS v1 (`.css`) — Tokens, Selectors & Cascade

Stylesheets are compiled once at load time into a **flat, integer-indexed rule and declaration table** (`Stylesheet`). Tag/state masks, FNV-1a hashes and class bloom filters reject candidates quickly. ID and class matches compare the exact stored bytes, so hash collisions do not alias names. Nested selectors share immutable class lists with their parents.

- **Encoding:** UTF-8 without BOM (`ERR_BOM`) and without bare CR (`ERR_BARE_CR`).
- **Comments:** `/* ... */` block comments (unterminated comments fail with `ERR_SYNTAX`).
- **Layering:** Load the base stylesheet with `load_css(...)` and optionally layer an application stylesheet with `append_css(...)`. Token precedence (highest first): overlay `@color` override, explicit theme-aware (`light-dark()`) base override, dynamic built-in table, ordinary static base token. Plain static base declarations do not replace the dynamic built-in palette.

### 4.1 `@color` Semantic Tokens & 12-Bit Linear-Light Color

Only `@color` at-rules are permitted; all other `@` rules (`@media`, `@supports`, `@keyframes`, `@import`, `@font-face`, etc.) fail with `ERR_CSS_FORBIDDEN_AT`.

```css
@color surface-tint  rgba(54, 137, 230, 0.28);
@color card-border   @border-subtle;
@color panel-ink     light-dark(#202124, #f3f4f5);
@color accent-focus  light-dark(@accent-700, @accent-300);
```

In an `@color` declaration, `light-dark(<light>, <dark>)` selects the first color in light mode and the second in dark mode. Either branch can reference a live built-in `@accent-*` shade (unless that built-in name was already overridden earlier in the stylesheet, in which case it resolves at parse time). Aliasing an earlier `light-dark()` token or live built-in token (`@color my-accent @accent-500;`) propagates its dynamic resolution. Theme and accent changes interpolate the resolved endpoints in 12-bit linear light without reparsing CSS.

Resolution order (highest first): overlay declaration, explicit theme-aware (`light-dark()`) base override, built-in dynamic table, ordinary static base token. A later plain static `@color` declaration in the same base sheet supersedes an earlier `light-dark()` override for the same token name. Each `ColorToken` occupies 16 bytes in the stylesheet pool (`MAX_TOKENS = 256`), with no additional per-node storage.

- **Color Literal Formats:**
  - `#RGB`, `#RRGGBB`, `#RRGGBBAA` (hex; note CSS `#RRGGBBAA` alpha is at the end, stored internally as `0xAARRGGBB`)
  - `rgb(r, g, b)` (`0..255`), `rgba(r, g, b, a)` (`a` in `0.0..1.0` rounded to `0..255`)
  - `transparent` (`0x00000000`)
  - `@token-name` (references a built-in dynamic token or a previously declared `@color` token)
- **Linear-Light Compositing:** All fills, borders, bevels, gradients, shadows, icons, and text composite in **12-bit linear light** (IEC 61966-2-1). Alpha represents physical linear transmittance rather than gamma-warped sRGB opacity.
- **Live Theme & Accent Morphing:** Built-in tokens resolve dynamically against the active Light/Dark theme (`THEME_LIGHT = 0`, `THEME_DARK = 1`) and active Aqua accent (`0..7`), smoothly interpolating in 12-bit linear light during the 160 ms appearance morph.

#### Aqua Accent Palette (8 Accents × 5 Shades)

| Accent ID | Name | `100` | `300` | `500` (Primary) | `700` | `900` |
| :---: | :--- | :---: | :---: | :---: | :---: | :---: |
| `0` | **Blue** | `#8CD5FF` | `#64BAFF` | `#3689E6` | `#0D52BF` | `#002E99` |
| `1` | **Purple** | `#E4C6FA` | `#CD9EF7` | `#A56DE2` | `#7239B3` | `#452981` |
| `2` | **Pink** | `#FE9AB8` | `#F4679D` | `#DE3E80` | `#BC245D` | `#910E38` |
| `3` | **Red** | `#FF8C82` | `#ED5353` | `#C6262E` | `#A10705` | `#7A0000` |
| `4` | **Orange** | `#FFC27D` | `#FFA154` | `#F37329` | `#CC3B02` | `#A62100` |
| `5` | **Yellow** | `#FFF394` | `#FFE16B` | `#F9C440` | `#D48E15` | `#AD5F00` |
| `6` | **Green** | `#D1FF82` | `#9BDB4D` | `#68B723` | `#3A9104` | `#206B00` |
| `7` | **Graphite** | `#95A3AB` | `#667885` | `#485A6C` | `#273445` | `#0E141F` |

#### Built-In Dynamic Semantic Tokens (71 Tokens)

| Category | Tokens |
| :--- | :--- |
| **Accent** | `@accent` (alias of `@accent-500`), `@accent-100`, `@accent-300`, `@accent-500`, `@accent-700`, `@accent-900`, `@accent-strong` (`700` Light / `300` Dark), `@accent-text` (`700` Light / `100` Dark), `@accent-bg`, `@accent-border`, `@accent-focus`, `@accent-on-fill` (WCAG contrast ink on `500`), `@suggested-hover-top`, `@suggested-hover-bottom` |
| **Surfaces** | `@window-bg`, `@window-bg-top`, `@window-bg-bottom`, `@view-bg`, `@sidebar-bg`, `@sidebar-bg-top`, `@sidebar-bg-bottom`, `@card-bg-top`, `@card-bg-bottom`, `@header-bg`, `@header-bg-top`, `@header-bg-bottom`, `@header-backdrop-bg`, `@tab-well-bg`, `@tab-hover-bg`, `@trough-bg`, `@toast-bg`, `@toast-text` |
| **Flat Vibrant Glass** | `@glass-bg`, `@glass-border`, `@glass-highlight`, `@glass-control-bg`, `@glass-control-hover`, `@glass-control-active` |
| **Controls** | `@button-bg-top`, `@button-bg-bottom`, `@button-hover-top`, `@button-hover-bottom`, `@button-active-bg`, `@hover-tint`, `@active-tint` |
| **Borders, Bevels & Shadows** | `@border-subtle`, `@border-strong`, `@inner-highlight`, `@fill-highlight`, `@entry-inset-shadow`, `@catch-light`, `@shadow-subtle`, `@shadow-elevated` |
| **Typography** | `@text-primary`, `@text-secondary`, `@text-backdrop`, `@text-disabled` |
| **Status** | `@destructive`, `@destructive-700`, `@destructive-strong`, `@destructive-hover-top`, `@destructive-hover-bottom`, `@destructive-text`, `@destructive-bg`, `@destructive-border`, `@warning-bg`, `@warning-text`, `@warning-border`, `@success-bg`, `@success-text`, `@success-border` |

### 4.2 Finite Selector Grammar

Chain compounds with whitespace for descendants or `>` for direct children. For example, `.settings > .row label` matches any label inside a row that is an immediate child of `.settings`. Comma-separated selectors share one declaration range.

```ebnf
selector_list = selector, { ws, ",", ws, selector } ;
selector      = compound, { ( ws, ">", ws | whitespace ), compound } ;
compound      = ( tag | "*" | "input", [ input_type ] ), { ".", ident }, [ "#", ident ], { ":", state }
              | ".", ident, { ".", ident }, [ "#", ident ], { ":", state }
              | "#", ident, { ":", state } ;
input_type    = "[", ws, "type", ws, "=", ws, '"', ( "text" | "search" | "checkbox" | "radio" | "number" ), '"', ws, "]" ;
state         = "hover" | "active" | "focus" | "checked" | "disabled"
              | "backdrop" | "first-child" | "last-child" | "first" | "last" ;
```

- **Inputs:** `input` matches all five native controls, including legacy spellings. `input[type="search"]` narrows this to search entries, as does `input { &[type="search"] { ... } }`. The type filter counts as one class for specificity. Select by native kind, not by the presence of a literal attribute.
- **State Semantics:** `:hover`, `:active`, `:focus`, `:checked`, and `:disabled` come from node state flags; `:backdrop` is active across all nodes when the window is unfocused (`tree.backdrop != 0`); `:first-child` and `:last-child` (also `:first` and `:last`) match the first and last sibling under a parent.
- **Explicitly Forbidden Selectors (`ERR_CSS_FORBIDDEN_SEL`):**
  - Sibling combinators (`+`, `~`)
  - Attribute selectors other than a single exact, double-quoted `type` on `input`
  - Multiple IDs in one compound (`#a#b`)
  - Functional pseudo-classes (`:not()`, `:has()`, `:nth-child()`, etc.)
  - Pseudo-elements (`::before`, `::after`)
  - Unknown tag names or unknown pseudo-states

#### Nested blocks

Put declarations before child rules. Nested selectors default to descendants; start with `>` for a direct child or `&` to reuse the parent selector. `&` is only valid at the beginning of a nested selector. A suffix such as `&.compact` or `&:hover` extends the parent's rightmost compound. Every parent/child selector-list pair compiles into an ordinary selector with its own specificity. Expanded selectors and ancestor steps use the same stylesheet pools as flat rules.

```css
.toolbar {
    direction: row;
    > button {
        padding: 8pt;
        &:hover { background: @accent; }
    }
    .title { grow: 1; }
}
```

This targets `.toolbar`, `.toolbar > button`, `.toolbar > button:hover` and `.toolbar .title` in that order.

### 4.3 Specificity, Inheritance & Cascade

1. **Inheritance (Pre-Order):** Before applying tag defaults and matching rules, each child inherits `color`, `font-family`, `font-size`, `font-weight`, and `text-align` from its parent. (`text-overflow` is intentionally **not** inherited so wrapping containers do not force wrapping inside buttons or text entries.)
2. **Tag Defaults:** Built-in layout defaults (e.g., `direction: row` on `<header-bar>`, `<split-pane>`, `<button>`, etc.; `display: grid` on `<grid>`; `overflow: scroll` on `<scroll-view>`; `shrink: 0` on leaf controls) apply before CSS rules.
3. **Specificity and source order:** Compare selectors by ID count, then class and state count, then tag count. `*` contributes nothing. Later ties win. The stylesheet compiles this order at load time. It indexes the rightmost selector by ID hash, tag or shared rules (including the input family). Resolution merges candidate lists in cascade order, checks exact matches and applies every matching rule.
4. **Invalidation:** A tick resolves changed ID, class and interaction-state subtrees in parent-first order, including descendants affected by inheritance and ancestor selectors. Structure, stylesheet and global appearance changes require a full pass. Layout changes repaint the whole frame because siblings can move.
5. **Built-In `.hidden` Invariant:** Any node with class `hidden` resolves unconditionally to `display: none` after all rules apply.

---

## 5. Frozen CSS Property Allowlist (27 Properties)

Every element uses **`box-sizing: border-box`** unconditionally. All lengths are logical points (`<int>pt`) or percentages (`<int>%`); bare `0` is accepted without a unit, while web units (`px`, `em`, `rem`, `vh`, `vw`) are rejected (`ERR_CSS_BAD_VALUE`). Margins **never collapse**. Unknown properties fail with `ERR_CSS_UNKNOWN_PROP`.

### 5.1 Layout Properties (12 Groups)

| Property | Allowed Values |
| :--- | :--- |
| `display` | `flex` \| `grid` \| `none` |
| `direction` | `row` \| `column` |
| `wrap` | `nowrap` \| `wrap` |
| `gap` | `<pt>` \| `<row-pt> <col-pt>` (non-negative) |
| `align` | `start` \| `center` \| `end` \| `stretch` |
| `justify` | `start` \| `center` \| `end` \| `between` \| `around` |
| `grow` | Integer `0`..`16` |
| `shrink` | `0` \| `1` |
| `grid-columns` | `repeat(<1..16>, <n>fr)` \| space-separated list of `<pt>` / `<n>fr` tracks (max `16`) |
| `width`, `height` | `auto` \| `<pt>` \| `<pct>%` (plus `min-width`, `min-height`, `max-width`, `max-height`) |
| `padding`, `margin` | `1`..`4` `<pt>` values (CSS top/right/bottom/left shorthand; margins never collapse) |
| `overflow` | `visible` \| `clip` \| `scroll` |
| `pointer-events` | `auto` (default), `none` (skip this entire subtree, even descendants with `auto`), `block` (allow controls inside; stop unclaimed input at this surface). Keyboard focus is unaffected. |

For checkboxes and radio buttons, a fixed `height` sizes the square indicator to the content height (after padding and borders); `gap` separates it from the label. Otherwise the indicator is 16pt with an 8pt default gap. On an unskinned progress bar a positive column `gap` separates the fill into segments. Leave the gap at zero for continuous progress.

After dispatching a move, button or scroll once, read `milotic_pointer_disposition(ctx)` (Hydro: `tree.pointer_disposition`). Only `MILOTIC_POINTER_IGNORED` should reach the host. `HANDLED` includes a captured release outside the widget. `BLOCKED` covers modal backdrops and explicit blockers. `milotic_has_pointer_capture` reports current capture independently of the last dispatch.

### 5.2 Visual & Typography Properties

All skin properties accept exact, case-sensitive CSS identifiers (`skin: toolbar_button_hover`), one-based frame IDs or `none`. Before loading named CSS, call `milotic_set_named_skins` with a byte-sorted array of `{ptr, len, id}` mappings. Keep the frames, map and names immutable until the next successful replacement. Map order is independent of atlas order. Do not use the numeric-only setter to reorder named frames.

The loader resolves names to 16-bit IDs, including inactive state rules. Replacing the map relinks the existing declarations before publishing the frames. A duplicate or invalid entry reports its zero-based index in `byte_off`; an unresolved name reports its line, column and byte offset in the originating CSS input. Failed map replacement leaves the installed theme intact. No name lookups occur during painting.

For rails, use `MILOTIC_SKIN_SLICE_3H` or `MILOTIC_SKIN_SLICE_3V` to keep end caps fixed. The optional `milotic_set_skin_borders` table specifies left, top, right and bottom widths in destination pixels (zero inherits the frame default). Reinstall it after replacing frames. For nine-slice frames, set `MILOTIC_SKIN_REPEAT_TOP`, `MILOTIC_SKIN_REPEAT_BOTTOM`, `MILOTIC_SKIN_REPEAT_LEFT` or `MILOTIC_SKIN_REPEAT_RIGHT` independently. `MILOTIC_SKIN_REPEAT_CENTER_X` and `MILOTIC_SKIN_REPEAT_CENTER_Y` tile the middle in either direction. `MILOTIC_SKIN_OMIT_CENTER` leaves the middle unpainted. Extended slices use nearest sampling and crop trailing repeats in atlas pixels; legacy frames keep their filter.

| Property | Allowed Values |
| :--- | :--- |
| `background` | `none` \| `<color>` \| `linear-gradient(vertical\|horizontal, <color>, <color>)` |
| `track-skin`, `thumb-skin` | `none`, `<name>` or `<id>` for the slider trough and thumb. A skinned trough replaces the native accent fill unless `fill-skin` is supplied. |
| `fill-skin` | `none`, `<name>` or `<id>` for the filled portion of a slider or progress bar. |
| `indicator-skin` | `none`, `<name>` or `<id>` for the complete checkbox or radio indicator, including the mark. Use `:checked` and `:disabled` for variants. |
| `skin` | `none` \| `<name>` \| `<id>` (1-based index `1..65535` into caller-registered `SkinFrame` table for 9-slice / 3-slice / stretch atlas chrome; replaces flat fill/border while keeping text, caret & widget indicators on top) |
| `color` | `<color>` |
| `border` | `none` \| `<pt> <color>` (also per-side: `border-top`, `border-right`, `border-bottom`, `border-left`) |
| `border-radius` | `1`..`4` `<pt>` values |
| `inner-highlight` | `none` \| `<pt> <color>` (4-sided interior specular bevel or recessed inset rim) |
| `shadow` | `none` \| `<dx-pt> <dy-pt> <blur-pt> <color>` (up to 2 comma-separated linear-light layers; `blur=0pt` renders crisp offset catch-lights) |
| `backdrop-filter` | `none` \| space-separated W3C CSS Filter Effects Level 2 functions: `blur(<pt\|px>)`, `saturate(<num\|%>)`, `brightness(<num\|%>)` (evaluated in 12-bit linear light on downsampled backdrop pyramid) |
| `backdrop-blur` | `none` \| `<pt>` (non-negative; shorthand alias for `backdrop-filter: blur(<pt>)`) |
| `opacity` | `0.0`..`1.0` (quantized to `0..255`) |
| `font-family` | `sans` \| `mono` |
| `font-size` | `<pt>` (`8pt`..`72pt`) |
| `font-weight` | `regular` (`400`) \| `medium` (`500`) \| `semibold` (`600`) \| `bold` (`700`) |
| `text-align` | `start` \| `center` \| `end` |
| `text-overflow` | `clip` \| `ellipsis` \| `wrap` |
| `cursor` | Any of the 24 standard cursor keywords below |

#### Allowed `cursor` Values (24)

`default`, `pointer`, `text`, `move`, `resize-ew`, `resize-ns`, `resize-nwse`, `resize-nesw`, `grab`, `grabbing`, `crosshair`, `copy`, `not-allowed`, `wait`, `progress`, `help`, `alias`, `cell`, `context-menu`, `no-drop`, `all-scroll`, `vertical-text`, `zoom-in`, `zoom-out`.

### 5.3 Default Stylesheet (`styles/system.css`)

Milotic ships an MIT-licensed [Pantheon-style default](../styles/system.css) for light and dark appearances and eight Aqua accents. In the C API, use `milotic_load_default_css` for the embedded base or `milotic_load_css` for a replacement. Use `milotic_append_css` for application overrides. Check each result before proceeding.

The default provides these classes. A replacement sheet must supply any visual conventions the application relies on:

- **Layout:** `.row`, `.col`, `.spaced` (`12pt` gap), `.tight` (`6pt` gap), `.padded` (`12pt`), `.content-area` (`18pt` padding, `grow: 1`), `.view`, `.card`, `.glass`, `.sidebar`, `.separator`, `.clickable`, `.hidden`
- **Buttons:** `.flat`, `.suggested` / `.suggested-action`, `.destructive` / `.destructive-action`, `.linked`
- **Typography & Status:** `.title-1` (`24pt`), `.title-2` (`18pt`), `.title-3` (`15pt`), `.title-4` (`13pt`), `.caption` (`11pt`), `.dim-label`, `.accent-label`, `.monospace`, `.badge`
- **Components:** `.tab-bar`, `.tab`, `.tab.active`, `.info-bar` (`.info`, `.success`, `.warning`, `.error`, `.question`), `.placeholder`, `.toast`

**Current compatibility constraints:** Replacing CSS does not replace all internal widget painting. For example, the renderer recognizes `.linked` when painting shared edges. For new markup, prefer the explicit `destructive="true"` attribute to protect consequential actions from window-activating clicks; input handling still recognizes `.destructive` and `.destructive-action` as migration fallbacks when `destructive` is omitted. Changing a color alone does not provide that protection.

---

## 6. Bounded Resource Profile

All limits are enforced before or during parsing and layout with zero hidden heap allocations:

| Resource | Hard Maximum | Constant |
| :--- | ---: | :--- |
| `.uiml` source size | `256 KiB` | `MAX_UIML_BYTES` |
| `.css` source size | `128 KiB` | `MAX_CSS_BYTES` |
| Live nodes per `Tree` | `4,096` | `MAX_NODES` |
| Element nesting depth | `32` | `MAX_DEPTH` |
| Compiled CSS rules and ancestor steps per `Stylesheet` | `1,024` each | `MAX_RULES` (each pool uses `max_rules`; each combinator consumes one step) |
| Node class lists and indexes | Shared document string arena | `string_arena_cap`; exhaustion returns `MILOTIC_ERR_OUT_OF_STRINGS` |
| Selector ID and class names | Shared rule arena | `max_rules` times 56 bytes for names and links; exhaustion returns `MILOTIC_ERR_CSS_NAMES` |
| Attributes tracked per opening tag | `32` | `MAX_ATTRS_PER_TAG` |
| Grid tracks per `grid-columns` | `16` | `MAX_GRID_TRACKS` |
| Stacked shadow layers per node | `2` | `MAX_SHADOWS` |
| Custom `@color` tokens per `Stylesheet` | `256` | `MAX_TOKENS` |
| Layout passes per frame | `2` phases (`4` linear `O(N)` sweeps: horizontal `measure_w -> assign_w`, then height-for-width `measure_h -> arrange_h`; `O(1)` stack, zero iterative reflow loops) | — |

---

## 7. Explicit Refusal Ledger

Milotic deliberately refuses the following web-engine features to preserve deterministic performance, small auditable code size, and bounded memory:

1. **No HTML5 / Web DOM:** No `innerHTML`, `document`, tag-soup recovery, `<script>`, `<iframe>`, `<form>` submission, or `<table>` layout.
2. **No CSS Box-Model Quirks:** No `content-box`, no collapsing margins, no floats/clearfix, no inline-vs-block flow interleaving, no `z-index` stacking-context trees, no `@keyframes` / CSS animation engine (motion lives in explicit bounded transitions), no `@font-face` network loads, and no `calc()` expression parser.
3. **No Ambient Resource Loading:** `.uiml` and `.css` never open files or URLs directly. All icon packs, fonts, vectors, and media buffers are explicitly supplied by the host application through `PaintContext`.
4. **Amendment Justification — `<viewport-3d>` (Tag #25):** Admitted as a strict replaced leaf element solely to embed zero-copy native `std/gfx` 3D GPU swapchain surfaces via Porygon underlay punch-through (clearing the interior rect to `0x00000000` on CPU `BlitSurface` so Milotic overlays and CSS borders composite on top, or emitting `QUAD_VIEWPORT_3D` on the GPU quad-batch backend). It adds zero WebGL/DOM/browser canvas scripting APIs or child elements.
