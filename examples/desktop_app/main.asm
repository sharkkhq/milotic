// examples/desktop_app/main.asm — Packaged Cross-Platform Milotic App (Single Source, All OSes)
// Embeds UIML + CSS + precompiled stripped KBC1 bytecode into a standalone native GUI executable
// for Linux (ELF64 Wayland/X11), macOS (Mach-O 64 Cocoa), and Windows (PE32+ Win32/DWM).

import "../../host/app_spine.asm" as spine
import "std/font/glyf.asm" as font

org spine.ORG_BASE

emit spine.header(entry=spine._start, text_end=text_end, data_start=data_start, data_end=data_end, mem_end=mem_end)
emit spine.entry(title=app_title, app_id=app_id, uiml=uiml_s, uiml_end=uiml_e, css=css_s, css_end=css_e, sdk=sdk_s, sdk_end=sdk_e, script=scr_s, script_end=scr_e, bss=app_bss, fonts=fonts_s, fonts_end=fonts_e, width=780, height=520, chrome=0)
emit spine.text

align 16
app_title:  byte "Milotic Studio", 0
app_id:     byte "com.sharkkhq.milotic.studio", 0
uiml_s:     incbin "./app.uiml"
uiml_e:     byte 0
css_s:      incbin "./app.css"
css_e:      byte 0
sdk_s:      incbin "../../sdk_ui.kbc"
sdk_e:
scr_s:      incbin "../../desktop_app.kbc"
scr_e:
align 16
fonts_s:    emit font.default_pack
fonts_e:

emit spine.rodata

align spine.PAGE_SIZE
text_end:
emit spine.rdata
data_start:
emit spine.data
align spine.PAGE_SIZE
data_end:
emit spine.linkedit

region bss, nobits, address=data_end
	app_bss: reserve u8[spine.BSS_BYTES], align=16
mem_end:
end
