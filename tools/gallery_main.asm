// Darwin needs the GUI GOT; Win32 also needs the initialized per-window procedure tables.
import "std/bifrost/pixel.hydro" as pixel
import "../host/window_spine.asm" as spine
import "./jirachi_gallery.hydro" as gallery

org spine.ORG_BASE
emit spine.start(entry_fn=entry)
entry:
	do
		let storage @ abi.arg3
		addr @storage, spine.backend
		tail_invoke gallery.run
	end
if_abi win64
	import "std/mem_simd.hydro" as simd
	import "std/scan.hydro" as scan
	import "std/str.hydro" as strings
	import "std/os/fs.hydro" as files
	import "std/fmt.hydro" as fmt
	import "../embedded_assets.hydro" as assets
	import "../host/scale.hydro" as dpi
	emit spine.win64_helpers
	emit spine.win64_renderer
	emit simd.text
	emit scan.text
	emit scan.text_simd
	emit scan.rodata
	emit files.text
	emit strings.text
	emit fmt.text
	emit dpi.text
	emit dpi.rodata
	emit gallery.text
	emit gallery.rodata
	emit assets.text
	emit assets._access__core_icons
	emit assets._asset__core_icons
	emit gallery._access__gallery_css
	emit gallery._asset__gallery_css
	emit gallery._access__preview_css
	emit gallery._asset__preview_css
	emit gallery._access__dolphin
	emit gallery._asset__dolphin
	emit gallery._access__system_settings
	emit gallery._asset__system_settings
	emit gallery._access__kate
	emit gallery._asset__kate
	emit gallery._access__explorer
	emit gallery._asset__explorer
	emit gallery._access__display_properties
	emit gallery._asset__display_properties
	emit gallery._access__notepad
	emit gallery._asset__notepad
	emit gallery._access__breeze_folder
	emit gallery._asset__breeze_folder
	emit gallery._access__luna_folder
	emit gallery._asset__luna_folder
	emit spine.finish
	emit spine.bss
else
	emit pixel.blur
	link gallery.run as image
	emit image.text
	emit image.rodata
	emit spine.finish
	emit spine.bss
	emit image.bss
end
