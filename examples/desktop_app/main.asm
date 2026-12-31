import "std/host_exe.asm" as host
import "std/bifrost/pixel.hydro" as pixel
import "../../host/app_spine.asm" as spine
import "../../host/app_entry.hydro" as app

org spine.ORG_BASE
emit spine.start(entry_fn=app.main)
emit spine.package(title=title_z, app_id=id_z, uiml=ui, uiml_end=ui_end, css=styles, css_end=styles_end, sdk=sdk_s, sdk_end=sdk_e, script=scr_s, script_end=scr_e, fonts=glyphs, fonts_end=glyphs_end, icons=glyphs_end, icons_end=glyphs_end, width=780, height=520, chrome=0)
align 16
title_z: byte "Milotic Studio", 0
id_z: byte "com.sharkkhq.milotic.studio", 0
ui: incbin "./app.uiml"
ui_end: byte 0
styles: incbin "./app.css"
styles_end: byte 0
align 16
sdk_s: incbin "sdk_ui.kbc"
sdk_e:
align 16
scr_s: incbin "desktop_app.kbc"
scr_e:
align 16
glyphs: incbin "std/font/fonts.glyf"
glyphs_end:

if_abi win64
	emit app.text
	emit spine.text
	emit spine.win64_helpers
	emit spine.win64_body
	emit spine.finish
	emit spine.bss
else
	emit pixel.blur
	link app.main as image
	emit image.text
	emit image.rodata
	emit host.gui_data
	emit host.gui_end
	emit image.bss
end
