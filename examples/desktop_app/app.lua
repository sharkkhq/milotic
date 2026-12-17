-- examples/desktop_app/app.lua — Packaged Kahlua Lua 5.5 App Logic
-- Compiled ahead-of-time to stripped KBC1 bytecode and loaded zero-copy from .rodata.

local count = 0
local cur_theme = 0
local cur_accent = 0

-- Decorate the bottom swatch card with angled theme stripes
if ui_set_node_stripes then
    ui_set_node_stripes("swatch-card", 0xFF1E293B, 0xFF38BDF8, 0xFFFB7185, 0xFFFACC15)
end

function on_tab(idx)
    if idx == 0 then
        ui:get("pages"):active("page-controls")
    elseif idx == 1 then
        ui:get("pages"):active("page-appearance")
    else
        ui:get("pages"):active("page-about")
    end
end

function on_inc()
    count = count + 1
    ui:get("lbl-count"):text("Count: " .. tostring(count))
    ui:get("lbl-echo"):text("Incremented to " .. tostring(count))
end

function on_dark(checked)
    if checked then cur_theme = 1 else cur_theme = 0 end
    ui_set_appearance(cur_theme, cur_accent, 0)
end

function on_slider(val)
    ui:get("lbl-sl"):text(tostring(val) .. "%")
end

function on_note(txt)
    ui:get("lbl-echo"):text("Typing: " .. tostring(txt))
end

function on_note_submit(txt)
    ui:get("lbl-echo"):text("Submitted: " .. tostring(txt))
    app:toast("Saved: " .. tostring(txt), 1800)
end

function on_toast()
    app:toast("Milotic KBC1 running natively!", 2000)
end

function on_browse()
    ui_show_file_chooser(0, "/", "", "on_file_chosen")
end

function on_file_chosen(path)
    ui:get("lbl-echo"):text("Chosen: " .. tostring(path))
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
    ui:get("sw-dark"):checked(theme == 1)
end
