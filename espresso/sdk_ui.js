// espresso/sdk_ui.js — Portable OS-Agnostic Milotic UI ECMAScript (ES2025) SDK Prelude
// Provides fluent `ui.get(id)`, `app`, and `clipboard` facades with both camelCase (JS-idiomatic)
// and snake_case (Kahlua/Chai parity) method aliases.

const _uiCache = Object.create(null);
const _miloticEventFields = [
  "type", "target", "current_target", "id", "current_id", "item_key", "value",
  "checked", "text", "x", "y", "key", "modifiers", "timestamp",
];
let _miloticReactors = Object.create(null);

globalThis.milotic_react = function (token) {
  const r = _miloticReactors[token];
  if (!r) return;
  if (r.computed) {
    ui_state_set(r.output, r.fn());
  } else {
    r.fn();
  }
};

function _miloticObserve(output, deps, fn, computed) {
  if (typeof deps !== "string" || typeof fn !== "function") return false;
  if (computed && (typeof output !== "string" || output.length === 0)) return false;
  const token = ui_observe(output, deps);
  if (typeof token !== "number" || token <= 0) return false;
  if (token === 1) _miloticReactors = Object.create(null);
  _miloticReactors[token] = { computed: computed, output: output, fn: fn };
  return true;
}

class _MiloticWidget {
  constructor(id) {
    this.id = id;
  }
  text(s) { ui_set_text(this.id, s); return this; }
  value(v) { ui_set_value(this.id, v); return this; }
  checked(b) { ui_set_checked(this.id, !!b); return this; }
  disabled(b) { ui_set_disabled(this.id, !!b); return this; }
  icon(name) { ui_set_icon(this.id, name); return this; }
  addClass(c) { ui_add_class(this.id, c); return this; }
  removeClass(c) { ui_remove_class(this.id, c); return this; }
  setClass(c, b) { ui_set_class(this.id, c, !!b); return this; }
  clear() { ui_clear(this.id); return this; }
  add(spec, a, b, c) {
    if (arguments.length <= 1) return ui_add(this.id, spec);
    return ui_add(this.id, spec, a, b, c);
  }
  focus() { ui_focus(this.id); return this; }
  scrollTo(y, x) { ui_scroll_to(this.id, y | 0, (x || 0) | 0); return this; }
  active(childId) { ui_set_active(this.id, childId); return this; }
  viewportRect() { return ui_get_viewport_rect(this.id); }
  on(ev, handler) { ui_set_handler(this.id, ev, handler); return this; }
  off(ev) { ui_set_handler(this.id, ev, null); return this; }
  onClick(handler) { ui_set_handler(this.id, "click", handler); return this; }
}

const _widgetAliases = {
  add_class: "addClass",
  remove_class: "removeClass",
  set_class: "setClass",
  scroll_to: "scrollTo",
  viewport_rect: "viewportRect",
  on_click: "onClick",
};
for (const alias in _widgetAliases) {
  _MiloticWidget.prototype[alias] = _MiloticWidget.prototype[_widgetAliases[alias]];
}

const _ui = {
  get(id) {
    let w = _uiCache[id];
    if (!w) {
      w = new _MiloticWidget(id);
      _uiCache[id] = w;
    }
    return w;
  },
  getViewportRect(id) { return ui_get_viewport_rect(id); },
  computed(name, deps, fn) { return _miloticObserve(name, deps, fn, true); },
  watch(deps, fn) { return _miloticObserve("", deps, fn, false); },
  event() {
    const ev = {};
    for (const k of _miloticEventFields) {
      const v = ui_event_get(k);
      if (v !== null && v !== undefined) ev[k] = v;
    }
    return ev;
  },
  stopPropagation() { return !!ui_event_control(1); },
  preventDefault() { return !!ui_event_control(2); },
};
_ui.get_viewport_rect = _ui.getViewportRect;
_ui.stop_propagation = _ui.stopPropagation;
_ui.prevent_default = _ui.preventDefault;
globalThis.ui = _ui;

globalThis.app = {
  toast(msg, ms) {
    if (ms !== undefined && ms !== null) return ui_show_toast(msg, ms);
    return ui_show_toast(msg);
  },
  every(ms, fnName) { return ui_set_interval(ms | 0, fnName); },
  close() { return ui_close(); },
  setAppearance(theme, accent, scale) { return ui_set_appearance(theme, accent, scale); },
  setHeaderScheme(col) { return ui_set_header_scheme(col); },
  setWindowSize(w, h) { return ui_set_window_size(w | 0, h | 0); },
};

globalThis.clipboard = {
  set(s) {
    if (typeof s === "string") {
      ui_clipboard_copy(s);
      return true;
    }
    return false;
  },
  get(cb) {
    const s = ui_clipboard_paste();
    if (typeof cb === "function" && s !== null && s !== undefined) cb(s);
    return s;
  },
};
