-- kahlua/sdk_ui.lua — Portable OS-Agnostic Milotic UI Lua SDK Prelude
-- Plain KTable objects with shared method functions (zero setmetatable, zero per-instance closures).
-- Works identically on standalone Milotic+Kahlua hosts AND under Ruby OS (where user/milotic/sdk.lua
-- layers Emerald/GFS/net/workers/users/DataOffer capabilities on top).

local _ui_cache = {}

-- ---- Computed Signals & State Watchers ----

local _milotic_reactors = {}
local _milotic_next_token = 1

local function _ui_computed(self, name, deps, fn)
    if type(self) ~= "table" then
        fn = deps
        deps = name
        name = self
    end
    if type(name) ~= "string" or name == "" or type(deps) ~= "string" or type(fn) ~= "function" then
        return false
    end
    if not ui_observe then return false end
    local token = _milotic_next_token
    _milotic_next_token = token + 1
    if not ui_observe(name, deps, token) then return false end
    _milotic_reactors[token] = { computed = true, output = name, fn = fn }
    return true
end

local function _ui_watch(self, deps, fn)
    if type(self) ~= "table" then
        fn = deps
        deps = self
    end
    if type(deps) ~= "string" or type(fn) ~= "function" then
        return false
    end
    if not ui_observe then return false end
    local token = _milotic_next_token
    _milotic_next_token = token + 1
    if not ui_observe("", deps, token) then return false end
    _milotic_reactors[token] = { computed = false, output = "", fn = fn }
    return true
end

function milotic_react(token)
    if type(token) ~= "number" then return end
    local r = _milotic_reactors[token]
    if not r then return end
    if r.computed then
        ui_state_set(r.output, r.fn())
    else
        r.fn()
    end
end

-- ---- Widget Proxy (`ui:get(id)`) ----

local function _w_text(self, s) ui_set_text(self.id, s); return self end
local function _w_value(self, v) ui_set_value(self.id, v); return self end
local function _w_checked(self, b) ui_set_checked(self.id, b); return self end
local function _w_disabled(self, b) ui_set_disabled(self.id, b); return self end
local function _w_icon(self, name) ui_set_icon(self.id, name); return self end
local function _w_tooltip(self, s, opts) ui_set_tooltip(self.id, s, opts); return self end
local function _w_add_class(self, c) ui_add_class(self.id, c); return self end
local function _w_remove_class(self, c) ui_remove_class(self.id, c); return self end
local function _w_set_class(self, c, b) ui_set_class(self.id, c, b); return self end
local function _w_clear(self) ui_clear(self.id); return self end
local function _w_add(self, spec) return ui_add(self.id, spec) end
local function _w_focus(self) ui_focus(self.id); return self end
local function _w_scroll_to(self, y, x) ui_scroll_to(self.id, y, x); return self end
local function _w_graph(self, spec) ui_set_graph(self.id, spec); return self end
local function _w_load(self, path)
    if ui_load_media then return ui_load_media(self.id, path) end
    return false
end
local function _w_active(self, id) ui_set_active(self.id, id); return self end
local function _w_viewport_rect(self)
    if ui_get_viewport_rect then return ui_get_viewport_rect(self.id) end
    return nil
end
local function _w_on(self, ev, handler) ui_set_handler(self.id, ev, handler); return self end
local function _w_off(self, ev) ui_set_handler(self.id, ev, nil); return self end
local function _w_on_click(self, handler) ui_set_handler(self.id, "click", handler); return self end

local function _ui_get_viewport_rect(a, b)
    if not ui_get_viewport_rect then return nil end
    if type(a) == "table" then return ui_get_viewport_rect(b) end
    return ui_get_viewport_rect(a)
end

ui = {
    get = function(self, id)
        local p = _ui_cache[id]
        if p then return p end
        p = {
            id = id,
            text = _w_text,
            value = _w_value,
            checked = _w_checked,
            disabled = _w_disabled,
            icon = _w_icon,
            tooltip = _w_tooltip,
            add_class = _w_add_class,
            remove_class = _w_remove_class,
            set_class = _w_set_class,
            clear = _w_clear,
            add = _w_add,
            focus = _w_focus,
            scroll_to = _w_scroll_to,
            graph = _w_graph,
            load = _w_load,
            active = _w_active,
            viewport_rect = _w_viewport_rect,
            on = _w_on,
            off = _w_off,
            on_click = _w_on_click,
        }
        _ui_cache[id] = p
        return p
    end,
    get_viewport_rect = _ui_get_viewport_rect,
    computed = _ui_computed,
    watch = _ui_watch,
}

-- ---- Portable Application, Window & Fallback Clipboard Facades ----

app = app or {}
app.toast = function(self, m, ms)
    if type(ms) == "table" then
        return ui_show_toast(m, ms)
    elseif ms ~= nil then
        return ui_show_toast(m, { duration_ms = ms })
    end
    return ui_show_toast(m)
end
app.every = function(self, ms, fn_name) return ui_set_interval(ms, fn_name) end
app.close = function(self) return ui_close() end

window = {
    dialog = function(self, spec) return ui_show_dialog(spec) end,
    menu = function(self, ...) return ui_show_menu(...) end,
    popover = function(self, id, opts)
        if id == nil then return ui_hide_popover() end
        return ui_show_popover(id, opts)
    end,
    choose_file = function(self, opts, dir, default_name, on_result)
        if type(opts) == "table" then
            return ui_show_file_chooser(opts.mode or "open", opts.dir or "/", opts.default_name or "", opts.on_result or opts.callback or "")
        end
        return ui_show_file_chooser(opts or "open", dir or "/", default_name or "", on_result or "")
    end,
}

clipboard = {
    set = function(self, text)
        if type(text) == "string" then
            ui_clipboard_copy(text)
            return true
        end
        return false
    end,
    get = function(self, cb)
        local s = ui_clipboard_paste()
        if type(cb) == "function" and s ~= nil then
            cb(s)
        end
        return s
    end,
}
