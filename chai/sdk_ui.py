# chai/sdk_ui.py — Portable Python 3.12 UI SDK Prelude for Milotic
# Thin Pythonic facade over the portable native `ui_*` functions. Zero external deps.


_milotic_reactors = {}
_milotic_next_token = [1]


def milotic_react(token):
    entry = _milotic_reactors.get(token)
    if entry is None:
        return
    if entry[0]:
        ui_state_set(entry[1], entry[2]())
    else:
        entry[2]()


class _Widget:
    def __init__(self, id):
        self._id = id

    def text(self, s):
        ui_set_text(self._id, s)
        return self

    def value(self, v):
        ui_set_value(self._id, v)
        return self

    def checked(self, b):
        ui_set_checked(self._id, bool(b))
        return self

    def disabled(self, b):
        ui_set_disabled(self._id, bool(b))
        return self

    def icon(self, name):
        ui_set_icon(self._id, name)
        return self

    def add_class(self, c):
        ui_add_class(self._id, c)
        return self

    def remove_class(self, c):
        ui_remove_class(self._id, c)
        return self

    def set_class(self, c, b):
        ui_set_class(self._id, c, bool(b))
        return self

    def clear(self):
        ui_clear(self._id)
        return self

    def add(self, spec, id=None, cls=None, text=None):
        if id is None and cls is None and text is None:
            nid = ui_add(self._id, spec)
        else:
            nid = ui_add(self._id, spec, id, cls, text)
        if isinstance(spec, dict) and spec.get("id") is not None:
            return ui.get(spec["id"])
        if nid is not None:
            return _Widget(nid)
        return self

    def focus(self):
        ui_focus(self._id)
        return self

    def scroll_to(self, y, x=0):
        ui_scroll_to(self._id, y, x)
        return self

    def active(self, child_id):
        ui_set_active(self._id, child_id)
        return self

    def viewport_rect(self):
        return ui_get_viewport_rect(self._id)

    def on(self, ev, handler):
        ui_set_handler(self._id, ev, handler)
        return self

    def off(self, ev):
        ui_set_handler(self._id, ev, None)
        return self

    def on_click(self, handler):
        ui_set_handler(self._id, "click", handler)
        return self


class _Ui:
    def __init__(self):
        self._cache = {}

    def get(self, id):
        w = self._cache.get(id)
        if w is None:
            w = _Widget(id)
            self._cache[id] = w
        return w

    def get_viewport_rect(self, id):
        return ui_get_viewport_rect(id)

    def computed(self, name, deps, fn):
        if not isinstance(name, str) or name == "":
            return False
        if not isinstance(deps, str) or not callable(fn):
            return False
        token = _milotic_next_token[0]
        _milotic_next_token[0] = token + 1
        if not ui_observe(name, deps, token):
            return False
        _milotic_reactors[token] = (True, name, fn)
        return True

    def watch(self, deps, fn):
        if not isinstance(deps, str) or not callable(fn):
            return False
        token = _milotic_next_token[0]
        _milotic_next_token[0] = token + 1
        if not ui_observe("", deps, token):
            return False
        _milotic_reactors[token] = (False, "", fn)
        return True


class _App:
    def toast(self, msg, ms=3000):
        ui_show_toast(msg, ms)

    def every(self, ms, fn_name):
        ui_set_interval(ms, fn_name)

    def close(self):
        ui_close()

    def set_appearance(self, theme=None, accent=None, scale=None):
        if theme is None:
            t = -1
        elif isinstance(theme, str):
            if theme == "dark":
                t = 1
            elif theme == "light":
                t = 0
            else:
                t = -1
        else:
            t = int(theme)
        a = -1 if accent is None else int(accent)
        if scale is None:
            sc = 0
        elif isinstance(scale, float):
            sc = int(scale * 65536.0)
        else:
            sc = int(scale)
        ui_set_appearance(t, a, sc)

    def set_header_scheme(self, color):
        ui_set_header_scheme(color)

    def set_window_size(self, w, h):
        ui_set_window_size(w, h)


class _Clipboard:
    def set(self, s):
        if isinstance(s, str):
            ui_clipboard_copy(s)
            return True
        return False

    def get(self, cb=None):
        s = ui_clipboard_paste()
        if cb is not None and s is not None:
            cb(s)
        return s


ui = _Ui()
app = _App()
clipboard = _Clipboard()
