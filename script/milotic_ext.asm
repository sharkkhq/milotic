// script/milotic_ext.asm — Thin External C ABI Thunks for `libmilotic.a` (`milotic.o`)
// Allows large language bindings (Espresso ES2025, Chai Python 3.12) to link cleanly as a
// separate relocatable `.o` alongside `milotic.o` inside `libmilotic_{espresso,chai}.{a,so}`.
// Uses 1-instruction `tail_invoke` thunks so Sapphire emits real PLT32/JUMP26 relocations
// across module boundaries (workaround for sharkkhq/sapphire#239).

module_version 1, 0, 0

struct MiloticNodeSpec, layout=c
	id_ptr:      u64 // hydro: *const u8
	id_len:      u64
	classes:     u64 // hydro: *const u8
	classes_len: u64
end
assert MiloticNodeSpec.SIZE == 32

struct MiloticEvent, layout=c
	kind:        u32
	node_id:     i32
	value:       i32
	aux:         u32
	handler_ptr: u64 // hydro: *const u8
	handler_len: u32
	text_len:    u32
	text_ptr:    u64 // hydro: *const u8
end
assert MiloticEvent.SIZE == 40

struct MiloticViewportRect, layout=c
	x:            i32
	y:            i32
	w:            i32
	h:            i32
	viewport_id:  u32
	present_mode: u32
	visible:      u32
	radius_px:    u32
end
assert MiloticViewportRect.SIZE == 32

struct MiloticToastSpec, layout=c
	pixels:    u64 // hydro: *u32
	width:     i32
	height:    i32
	stride_px: i32
	flags:     u32
	text_ptr:  u64 // hydro: *const u8
	text_len:  u32
	_pad0:     u32
end
assert MiloticToastSpec.SIZE == 40

struct MiloticValue, layout=c
	kind:   u32
	number: i32
	text:   u64 // hydro: *const u8
	len:    u64
end
assert MiloticValue.SIZE == 24

struct MiloticObserverSpec, layout=c
	output:     u64 // hydro: *const u8
	output_len: u64
	deps:       u64 // hydro: *const u8
	deps_len:   u64
	token:      i32
	_pad0:      i32
end
assert MiloticObserverSpec.SIZE == 40

extern milotic_footprint, function
extern milotic_init, function
extern milotic_set_appearance, function
extern milotic_set_header_scheme, function
extern milotic_tick, function
extern milotic_paint, function
extern milotic_paint_rgba, function
extern milotic_peek_event, function
extern milotic_poll_event, function
extern milotic_paint_toast_pill, function
extern milotic_find, function
extern milotic_get_id, function
extern milotic_get_viewport_rect, function
extern milotic_add_styled_node, function
extern milotic_clear_children, function
extern milotic_set_text, function
extern milotic_set_text_value, function
extern milotic_set_value, function
extern milotic_set_checked, function
extern milotic_add_class, function
extern milotic_remove_class, function
extern milotic_set_disabled, function
extern milotic_set_icon, function
extern milotic_lookup_tag, function
extern milotic_input_tag, function
extern milotic_handler_slot, function
extern milotic_set_handler, function
extern milotic_set_active_child, function
extern milotic_focus, function
extern milotic_scroll_to, function
extern milotic_state_get, function
extern milotic_state_set, function
extern milotic_event_get, function
extern milotic_event_control, function
extern milotic_preflight_script, function
extern milotic_dispatch, function
extern milotic_observe_script, function
extern milotic_begin_reaction, function
extern milotic_end_reaction, function

// hydro: function th_footprint(lim: *const u8): u64
// hydro: function th_init(arena: *u8, bytes: u64, lim: *const u8): *u8
// hydro: function th_set_appearance(ctx: *u8, theme: u32, accent: u32, now_ns: u64)
// hydro: function th_set_header_scheme(ctx: *u8, bg_argb: u32)
// hydro: function th_tick(ctx: *u8, vp_w: i32, vp_h: i32, now_ns: u64): u32
// hydro: function th_paint(ctx: *u8, pixels: *u32, w: i32, h: i32, stride: i32): u32
// hydro: function th_paint_rgba(ctx: *u8, pixels: *u32, w: i32, h: i32, stride: i32): u32
// hydro: function th_peek_event(ctx: *const u8, out_ev: *MiloticEvent): u32
// hydro: function th_poll_event(ctx: *u8, out_ev: *MiloticEvent): u32
// hydro: function th_paint_toast_pill(ctx: *u8, spec: *const MiloticToastSpec)
// hydro: function th_find(ctx: *const u8, id_ptr: *const u8, id_len: u64): i32
// hydro: function th_get_id(ctx: *const u8, node_id: i32, out_len: *u32): *const u8
// hydro: function th_get_viewport_rect(ctx: *const u8, id_z: *const u8, out_r: *MiloticViewportRect): u32
// hydro: function th_add_styled_node(ctx: *u8, parent_id: i32, tag: u32, spec: *const MiloticNodeSpec): i32
// hydro: function th_clear_children(ctx: *u8, parent_id: i32): u32
// hydro: function th_set_text(ctx: *u8, node_id: i32, p: *const u8, l: u64): u32
// hydro: function th_set_text_value(ctx: *u8, node_id: i32, p: *const u8, l: u64): u32
// hydro: function th_set_value(ctx: *u8, node_id: i32, val: i32): u32
// hydro: function th_set_checked(ctx: *u8, node_id: i32, checked: u32): u32
// hydro: function th_add_class(ctx: *u8, node_id: i32, p: *const u8, l: u64): u32
// hydro: function th_remove_class(ctx: *u8, node_id: i32, p: *const u8, l: u64): u32
// hydro: function th_set_disabled(ctx: *u8, node_id: i32, disabled: u32): u32
// hydro: function th_set_icon(ctx: *u8, node_id: i32, p: *const u8, l: u64): u32
// hydro: function th_lookup_tag(ptr: *const u8, len: u64): u32
// hydro: function th_input_tag(ptr: *const u8, len: u64): u32
// hydro: function th_handler_slot(ptr: *const u8, len: u64): u32
// hydro: function th_set_handler(ctx: *u8, node_id: i32, slot: u32, p: *const u8, l: u64): u32
// hydro: function th_set_active_child(ctx: *u8, stack_id: i32, p: *const u8, l: u64): u32
// hydro: function th_focus(ctx: *u8, node_id: i32): u32
// hydro: function th_scroll_to(ctx: *u8, node_id: i32, scroll_y: i32)
// hydro: function th_state_get(ctx: *u8, name: *const u8, len: u64, out_value: *u8): u32
// hydro: function th_state_set(ctx: *u8, name: *const u8, len: u64, value: *const u8): u32
// hydro: function th_event_get(ctx: *const u8, name: *const u8, len: u64, out_value: *u8): u32
// hydro: function th_event_control(ctx: *u8, action: u32): u32
// hydro: function th_begin_reaction(ctx: *u8): i32
// hydro: function th_end_reaction(ctx: *u8): u32
// hydro: function th_preflight(ctx: *u8, checked: *u64, resolver: u64, userdata: u64, output: *u8, out_len: *u32): i32
// hydro: function th_dispatch(ctx: *u8): i32
// hydro: function th_observe(ctx: *u8, spec: *const MiloticObserverSpec): i32

region text, align=16
th_footprint:
	do
		tail_invoke milotic_footprint
	end
th_init:
	do
		tail_invoke milotic_init
	end
th_set_appearance:
	do
		tail_invoke milotic_set_appearance
	end
th_set_header_scheme:
	do
		tail_invoke milotic_set_header_scheme
	end
th_tick:
	do
		tail_invoke milotic_tick
	end
th_paint:
	do
		tail_invoke milotic_paint
	end
th_paint_rgba:
	do
		tail_invoke milotic_paint_rgba
	end
th_peek_event:
	do
		tail_invoke milotic_peek_event
	end
th_poll_event:
	do
		tail_invoke milotic_poll_event
	end
th_paint_toast_pill:
	do
		tail_invoke milotic_paint_toast_pill
	end
th_find:
	do
		tail_invoke milotic_find
	end
th_get_id:
	do
		tail_invoke milotic_get_id
	end
th_get_viewport_rect:
	do
		tail_invoke milotic_get_viewport_rect
	end
th_add_styled_node:
	do
		tail_invoke milotic_add_styled_node
	end
th_clear_children:
	do
		tail_invoke milotic_clear_children
	end
th_set_text:
	do
		tail_invoke milotic_set_text
	end
th_set_text_value:
	do
		tail_invoke milotic_set_text_value
	end
th_set_value:
	do
		tail_invoke milotic_set_value
	end
th_set_checked:
	do
		tail_invoke milotic_set_checked
	end
th_add_class:
	do
		tail_invoke milotic_add_class
	end
th_remove_class:
	do
		tail_invoke milotic_remove_class
	end
th_set_disabled:
	do
		tail_invoke milotic_set_disabled
	end
th_set_icon:
	do
		tail_invoke milotic_set_icon
	end
th_lookup_tag:
	do
		tail_invoke milotic_lookup_tag
	end
th_input_tag:
	do
		tail_invoke milotic_input_tag
	end
th_handler_slot:
	do
		tail_invoke milotic_handler_slot
	end
th_set_handler:
	do
		tail_invoke milotic_set_handler
	end
th_set_active_child:
	do
		tail_invoke milotic_set_active_child
	end
th_focus:
	do
		tail_invoke milotic_focus
	end
th_scroll_to:
	do
		tail_invoke milotic_scroll_to
	end
th_state_get:
	do
		tail_invoke milotic_state_get
	end
th_state_set:
	do
		tail_invoke milotic_state_set
	end
th_event_get:
	do
		tail_invoke milotic_event_get
	end
th_event_control:
	do
		tail_invoke milotic_event_control
	end
th_begin_reaction:
	do
		tail_invoke milotic_begin_reaction
	end
th_end_reaction:
	do
		tail_invoke milotic_end_reaction
	end
th_preflight:
	do
		tail_invoke milotic_preflight_script
	end
th_dispatch:
	do
		tail_invoke milotic_dispatch
	end
th_observe:
	do
		tail_invoke milotic_observe_script
	end
end
