---
name: milotic-bindings
description: Connect Milotic UIML events to C hosts, Kahlua Lua, Chai Python, or Espresso JavaScript. Use for SDK calls, script callbacks, native bridges, and ABI changes.
---

# Milotic bindings

Choose the host first. `include/milotic.h` and `examples/render_ppm.c` cover the scripting-free core (`make test`). For scripting, use the matching package, which includes the UI core:

| Runtime | SDK | Host example | Check |
| --- | --- | --- | --- |
| Kahlua (Lua) | `kahlua/sdk_ui.lua` | `examples/kahlua_demo.c` | `make test-kahlua` |
| Chai (Python) | `chai/sdk_ui.py` | `examples/chai_demo.c` | `make test-chai` |
| Espresso (JavaScript) | `espresso/sdk_ui.js` | `examples/espresso_demo.c` | `make test-espresso` |

## Wire a named handler

For the `milotic-uiml` example, expose `on_save` at script scope. Look up the label by `status`, not the CSS selector `#status`. Choose **one** implementation:

```lua
function on_save(id)
    ui:get("status"):text("Saved")
end
```

```python
def on_save(id):
    ui.get("status").text("Saved")
```

```js
function on_save(id) {
  ui.get("status").text("Saved");
}
```

Pass a whitespace-separated `class` list to `ui_add` in the spec or fourth positional argument. The C equivalent is `milotic_add_styled_node`. ID and class allocation failures insert nothing. Use single names for `ui_add_class`, `ui_remove_class` and `ui_set_class`.

For dynamic inputs, pass `tag` = `input` and optional `type` = `text` (default), `search`, `checkbox`, `radio` or `number` in the `ui_add` object, dict or table. Invalid types insert nothing. In the core C API (`milotic.h`), `milotic_lookup_tag` and `milotic_input_tag` take exact byte lengths and return a native tag or zero.

For semantic layout containers, pass `tag` = `main`, `nav`, `section`, `aside` or `footer`. These are distinct native tags, not aliases of `box`: each resolves through the same shared tag table used by UIML and CSS, so `ui_add` (spec/positional) creates the node and only the matching tag selector applies. Unknown or near-miss names (e.g. `mains`, `foot`) insert nothing and return the same rejection sentinel as any failed `ui_add`.

For dynamic nodes, pass independent `on_click`, `on_input`, `on_submit` and other `on_*` properties to `ui_add`. Change one callback with `ui_set_handler(id, "input", "edited")`; the event can also be spelled `on-input` or `on_input`.

Use the event-specific `MILOTIC_HANDLER_*` constants with `milotic_set_handler`; passing `NULL, 0` clears only that event. `PRIMARY` and `SECONDARY` are compatibility aliases for the widget's default action and submit/drop respectively. A click supplies the widget ID. For a switch use `on-toggle` and accept `(checked, id)`. Check the selected SDK before porting: Lua uses colon calls, JavaScript offers aliases, and `add` does not return a widget in every runtime. A cached proxy is not proof that the node exists. For atomic creation use `milotic_add_named_node` in C or `ui_add` in scripts. Duplicate IDs insert nothing and return `-1`, Lua `nil`, Python `None` or JavaScript `null`, respectively.

For deferred native work, retain `milotic_node_handle(ctx, index)` rather than the recyclable index. Resolve it in the same context with `milotic_resolve_handle`; `-1` means the node was removed or the document replaced. Renaming a node does not invalidate its handle.

For Sapphire, Hydro and C hosts, register native function addresses by name after document load with `milotic_register_handler`. The ABI is `(ctx, const event*, userdata) -> void`. `milotic_validate_handlers` reports the first unresolved name for a native-only document. Call `milotic_dispatch` until it returns zero, then poll unclaimed host events. A negative result rejects reentry. Script pumps try native registrations first. Unregister with a null callback before replacing a name. See `tests/c_api_test.c` (`test_native_dispatch`).

For focus, blur, mount and unmount, handle `(id)`; for pointer, key, wheel and resize notifications, handle `(id, x, y)`, `(id, hid, modifiers)`, `(id, dx, dy)` or `(id, width, height)`. Dynamic `ui_add` uses underscore names such as `on_pointer_down`. Check `milotic_take_event_error` for overflow from operations such as focus or resize.

Use `ui.event()` (Lua `ui:event()`) in a named callback to get a structured snapshot without changing positional arguments. `id` identifies the widget that emitted the event, `current_id` the handler owner. Stop bubbling with `ui.stop_propagation()` or cancel an `on-close` host action with `ui.prevent_default()`. Native callers use `milotic_event_get` and `milotic_event_control`.

## Document state

After loading UIML, use `ui_state_get("count")` and check `ui_state_set("count", 1)` in all three runtimes. A `<label bind-text="count"/>` updates without ID lookup. Use `milotic_state_get` / `milotic_state_set` with `milotic_value_t` for native contexts, or `signals.get` / `signals.set` on a Hydro tree. Use booleans, signed 32-bit integers, fixed-point numbers (`MILOTIC_FIXED` stores signed thousandths), strings or unset. A value of `0.5` in a script maps to `500` for progress. Check for `MILOTIC_EVENT_BINDING_ERROR` during input. Reloading replaces state.

Register `ui.computed("total", "price qty", calculate)` and `ui.watch("total", changed)` (Lua colon syntax). Check registration and pump results. Callbacks take no arguments; read dependencies with `ui_state_get`. A computation returns its result; a watcher performs side effects. Set inputs before pumping. Native hosts use `milotic_observe`, `milotic_begin_reaction` and `milotic_end_reaction`; see `tests/c_api_test.c`.

Use `milotic_try_set_node_sweep` and `milotic_try_set_node_badge` for overlays. Check for zero (invalid target or insufficient arena space). Budget 28 bytes per decorated node plus up to three alignment bytes per document in `string_arena_cap`. Clear both effects and reset any rotation to reclaim the slot.

Register `milotic_set_named_skins` before loading CSS with skin names. Sort `milotic_skin_name_t` entries by exact name bytes, not frame ID. Keep the array, names and frames alive and immutable until successful replacement. Map errors use `diag.byte_off` as an entry index; missing references point into CSS.

For a virtual log, use `include/milotic_virtual.h` with a dedicated scroll, positive height provider and keyed row reader. Pass prefix trims and the new count to `milotic_virtual_refresh`; refresh after scrolling and before the final layout tick. See `tests/virtual_test.c` for follow-tail, rewrap and selection by key.

Use `milotic_reconcile` to supply ordered `milotic_row_t` snapshots to a dedicated container. Keep a separate immutable template context, pass unique signed keys, and read `item_key` from structured events. Do not edit generated child lists manually. `milotic_find_row(ctx, parent, key, NULL, 0)` returns a row root.

For `range-2d`, read the signed pair from `ui.event().x` and `.y` in `on-change` (Lua `ui:event()`), or native `value` and `(int32_t)aux`. `milotic_set_pair` updates both signals without an input event. Expose two adjustable axes to assistive tools with `milotic_get_axis` and `milotic_adjust_axis` (0 = X, 1 = Y).

For embedded hosts, send each pointer move, button or scroll once and inspect `milotic_pointer_disposition(ctx)` immediately. Forward only `MILOTIC_POINTER_IGNORED`; a captured release may be handled even though `milotic_has_pointer_capture(ctx)` is now false.

Use `milotic_set_node_anchor` for a non-base overlay child tied to a viewport point or rectangle (logical points). Set `MILOTIC_ANCHOR_FLIP | MILOTIC_ANCHOR_CLAMP` for edge handling. The copied anchor uses 28 arena bytes. Tick after attaching, changing text or resizing. Pass `NULL` to restore absolute placement. Use `pointer-events: none` for decorative labels.

Move an already floating overlay child with `milotic_set_node_pos` in signed logical points relative to the overlay content origin. Clean subtrees translate without measurement; size, style and viewport changes still need a tick. `milotic_get_node_rect` reports physical pixels.

For fixed end caps choose `MILOTIC_SKIN_SLICE_3H` or `MILOTIC_SKIN_SLICE_3V`. Use `MILOTIC_SKIN_REPEAT_TOP`, `BOTTOM`, `LEFT`, `RIGHT`, `CENTER_X`, `CENTER_Y` or `MILOTIC_SKIN_OMIT_CENTER` for independent patch policies. Install optional per-side destination pixels via `milotic_set_skin_borders` after setting frames. Frame replacement clears that parallel table.

For Bifrost-only hosts, `MILOTIC_SKIN_F_COMPACT` opts ordinary nine-slice frames into a smaller atlas command stream. This saves encoding time, not draw calls. See `make bench-backends` and `docs/porting.md`.

For a dial use `MILOTIC_SKIN_STRETCH` with `MILOTIC_SKIN_F_ROTATE | MILOTIC_SKIN_F_CIRCLE_CLIP`. Pass clockwise Q16 turns to `milotic_set_node_rotation` (`16384` is 90 degrees). This shares the 28-byte badge/sweep record. Rotation uses the original source rectangle instead of UV offsets; keep a duplicated one-texel gutter around subframes for hardware bilinear filtering.

For animated atlas offsets use `milotic_set_node_uv(ctx, id, x, y)` or Hydro `render.set_node_uv(tree, paint_ctx, id, x, y)`. Signed pixel offsets add to the frame on wrapped axes; `(0, 0)` resets. Do not mutate the shared frame or reload the theme.

For changing host scenes, use `milotic_paint_layer` after tick, keep the straight ARGB buffer alive, and composite it over each fresh background. A zero return skips rasterization, not composition. Use `milotic_paint_over` for backdrop filters (`-2`). See `docs/porting.md`.

## Inspect a running document

After tick, call `milotic_inspect` and walk `root`, `first_child` and `next_sibling` via `milotic_inspect_node`. `milotic_inspect_pick` uses logical points without delivering input. Use `milotic_inspect_binding` for signal names; never log raw entry values by default. Copy borrowed strings before mutation. Enumerate only on demand, not in a release frame loop. `milotic_inspect_fonts` reports GLYF coverage cache pressure and outline vs MTSDF raster counts. After `milotic_load_fonts_glyf`, attach an optional borrowed secondary pack with `milotic_set_font_fallback`; keep both buffers alive and tick again before paint.

For live editing, pass `milotic_css_sources_t` (base plus optional app CSS) to `milotic_reload_css` with a disjoint scratch buffer of `milotic_reload_css_bytes(ctx)` bytes. Free scratch after the call. Report diagnostics on failure; the old sheet remains active. On success tick again. `milotic_load_css` alone is destructive on parse errors.

## Embed and verify

1. Use `include/milotic_<runtime>.h` for the selected package. Allocate the reported footprint, check initialization, and obtain its UI with `milotic_<runtime>_ui`. Do not initialize a second tree. Load helper scripts before UIML if the application uses multiple evaluations. After UIML load, register native handlers before evaluating the entry script. Nonempty eval and pump check `on-*` names automatically. On `ERR_HANDLER` (`-4`), read `last_output`, supply the missing callable global and pump again; do not replay side effects.
2. Load default CSS, append app CSS, load UIML, then tick with logical dimensions before evaluating code that reads geometry. Check parse diagnostics and the runtime's `eval` result and `last_output`.
3. Send input to the UI. Check for `MILOTIC_EVENT_QUEUE_FULL`: the edit happened, so drain rather than retrying it. `pump` drains consecutive callbacks. Poll one remaining host event with `milotic_poll_event`, then pump again until empty. Copy borrowed payloads before new input. Service `poll_action` requests in the host. Tick and paint through the runtime wrapper. Call `destroy` before releasing the arena where the header provides it (Chai and Espresso).
4. Follow `tests/c_<runtime>_test.c`: find `save`, press and release at its rectangle center, pump, and assert `milotic_get_text` for `status` changed from `Ready` to `Saved`. Evaluating the script alone does not exercise dispatch.

`make bench-runtimes` runs the same event round trip through Sapphire, Hydro and all three VMs and compares their final pixels. See `tests/bench_handlers.asm` and `tests/bench_hydro.hydro` for native callback implementations.

For a new native, trace a similar `ui_*` call from the SDK through `<runtime>/bridge.hydro`. Check shared helpers in `script/` before duplicating logic. For public ABI changes keep `c_<runtime>_api.hydro`, the handwritten `c_<runtime>_abi.asm` and the header consistent. Run each affected runtime's suite; set `KAHLUA_DIR`, `CHAI_DIR` or `ESPRESSO_DIR` if Make cannot locate its dependency.
