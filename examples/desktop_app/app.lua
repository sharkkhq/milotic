-- examples/desktop_app/app.lua — Packaged Kahlua Lua 5.5 App Logic
-- Compiled ahead-of-time to stripped KBC1 bytecode and loaded zero-copy from .rodata.

assert(ui_state_set("count", 0))
assert(ui_state_set("level", 42))
assert(ui:computed("count_text", "count", function()
    return "Count: " .. tostring(ui_state_get("count"))
end))
assert(ui:computed("level_text", "level", function()
    return tostring(ui_state_get("level")) .. "%"
end))

local cur_theme = 0
local cur_accent = 0

-- Decorate the bottom swatch card with angled theme stripes
if ui_set_node_stripes then
    ui_set_node_stripes("swatch-card", 0xFF1E293B, 0xFF38BDF8, 0xFFFB7185, 0xFFFACC15)
end

function on_tab(idx)
    local pages = {"page-controls", "page-appearance", "page-about"}
    assert(ui_state_set("page", pages[idx + 1]))
end

function on_inc()
    local count = ui_state_get("count") + 1
    assert(ui_state_set("count", count))
    assert(ui_state_set("status", "Incremented to " .. tostring(count)))
end

function on_dark(checked)
    if checked then cur_theme = 1 else cur_theme = 0 end
    ui_set_appearance(cur_theme, cur_accent, 0)
end

function on_note(txt)
    assert(ui_state_set("status", "Typing: " .. txt))
end

function on_note_submit(txt)
    assert(ui_state_set("status", "Submitted: " .. txt))
    app:toast("Saved: " .. tostring(txt), 1800)
end

function on_toast()
    app:toast("Milotic KBC1 running natively!", 2000)
end

function on_browse()
    ui_show_file_chooser(0, "/", "", "on_file_chosen")
end

function on_file_chosen(path)
    if path then assert(ui_state_set("status", "Chosen: " .. path)) end
end

function on_tint_none()
    if ui_set_header_scheme then ui_set_header_scheme(0) end
end

function on_tint_cobalt()
    if ui_set_header_scheme then ui_set_header_scheme(0xFF1E3A8A) end
end

function on_tint_ruby()
    if ui_set_header_scheme then ui_set_header_scheme(0xFF881337) end
end

function on_tint_forest()
    if ui_set_header_scheme then ui_set_header_scheme(0xFF14532D) end
end

function on_acc_blue()   cur_accent = 0; ui_set_appearance(cur_theme, cur_accent, 0) end
function on_acc_purple() cur_accent = 1; ui_set_appearance(cur_theme, cur_accent, 0) end
function on_acc_pink()   cur_accent = 2; ui_set_appearance(cur_theme, cur_accent, 0) end
function on_acc_green()  cur_accent = 6; ui_set_appearance(cur_theme, cur_accent, 0) end

function on_appearance_changed(theme, accent, scale)
    cur_theme = theme
    cur_accent = accent
    assert(ui_state_set("dark", theme == 1))
end
