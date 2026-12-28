// media/c_media_abi.asm — Freestanding Dual-Arch C ABI Object for Milotic Media (`libmilotic_media`)
// Bundles Sapphire's 6-ABI std/image/ (PNG, JPEG, WebP, QOI, GIF, BMP, ICO/CUR, TGA, PNM),
// std/compress/ (Zstd, Gzip, Zlib, LZ4 Frame, LZ4 Raw, Deflate), and std/storage/spk.asm
// into a zero-libc, zero-syscall, zero-global relocatable object that composes cleanly with
// libmilotic, libmilotic_bifrost, libmilotic_kahlua, libmilotic_chai, and libmilotic_espresso.

import "std/mem.hydro" as smem
import "std/hash/crc32.hydro" as crc32
import "std/hash/crc32c.hydro" as crc32c
import "std/hash/xxhash.hydro" as xxh
import "std/crypto/blake3.hydro" as blake3
import "std/compress/deflate.hydro" as deflate
import "std/compress/gzip.hydro" as gzip
import "std/compress/lzw.hydro" as lzw
import "std/compress/lz4.hydro" as lz4
import "std/compress/lz4_frame.hydro" as lz4f
import "std/compress/zstd.hydro" as zstd
import "std/compress/corphish.hydro" as crph
import "std/parse/riff.hydro" as riff
import "std/parse/tiff_ifd.hydro" as tif
import "std/image/jpeg_core.hydro" as gjpeg
import "std/image/types.asm" as it
import "std/image/image.hydro" as img
import "std/image/pixel.hydro" as px
import "std/image/scale.hydro" as imgscale
import "std/image/png.hydro" as png
import "std/image/jpeg.hydro" as jpeg
import "std/image/vp8.hydro" as vp8
import "std/image/webp.hydro" as webp
import "std/image/qoi.hydro" as qoi
import "std/image/gif.hydro" as gif
import "std/image/bmp.hydro" as bmp
import "std/image/ico.hydro" as ico
import "std/image/tga.hydro" as tga
import "std/image/pnm.hydro" as pnm
import "std/storage/spk.hydro" as spk
import "std/image/tex.hydro" as tex
import "std/image/tex_codec.hydro" as tcodec
import "std/scene/mex_mat.hydro" as mmat
import "std/scene/mex.hydro" as mex
import "./media.hydro" as mmed

// ---- Public STB_GLOBAL C ABI Symbols ----
alias milotic_image_probe             = mmed.milotic_image_probe
alias milotic_image_decode_header     = mmed.milotic_image_decode_header
alias milotic_image_decode            = mmed.milotic_image_decode
alias milotic_image_encode_bound      = mmed.milotic_image_encode_bound
alias milotic_image_encode_scratch    = mmed.milotic_image_encode_scratch
alias milotic_image_encode            = mmed.milotic_image_encode
alias milotic_image_composite_frame   = mmed.milotic_image_composite_frame
alias milotic_image_dispose_frame     = mmed.milotic_image_dispose_frame
alias milotic_image_scale             = mmed.milotic_image_scale
alias milotic_image_to_cursor         = mmed.milotic_image_to_cursor
alias milotic_image_to_media_slot     = mmed.milotic_image_to_media_slot

alias milotic_compress_probe          = mmed.milotic_compress_probe
alias milotic_compress_scratch        = mmed.milotic_compress_scratch
alias milotic_compress_bound          = mmed.milotic_compress_bound
alias milotic_decompress_content_size = mmed.milotic_decompress_content_size
alias milotic_compress                = mmed.milotic_compress
alias milotic_decompress              = mmed.milotic_decompress

alias milotic_spk_scratch             = mmed.milotic_spk_scratch
alias milotic_spk_open                = mmed.milotic_spk_open
alias milotic_spk_find                = mmed.milotic_spk_find
alias milotic_spk_read                = mmed.milotic_spk_read
alias milotic_spk_build_init          = mmed.milotic_spk_build_init
alias milotic_spk_build_add           = mmed.milotic_spk_build_add
alias milotic_spk_build_finish        = mmed.milotic_spk_build_finish

alias milotic_tex_open                = mmed.milotic_tex_open
alias milotic_tex_validate            = mmed.milotic_tex_validate
alias milotic_tex_decode_mip          = mmed.milotic_tex_decode_mip
alias milotic_tex_encode              = mmed.milotic_tex_encode
alias milotic_tex_encode_blocks       = mmed.milotic_tex_encode_blocks
alias milotic_tex_decode_blocks       = mmed.milotic_tex_decode_blocks

alias milotic_mex_validate            = mmed.milotic_mex_validate
alias milotic_mex_find_section        = mmed.milotic_mex_find_section
alias milotic_mex_build               = mmed.milotic_mex_build

export milotic_image_probe, function
export milotic_image_decode_header, function
export milotic_image_decode, function
export milotic_image_encode_bound, function
export milotic_image_encode_scratch, function
export milotic_image_encode, function
export milotic_image_composite_frame, function
export milotic_image_dispose_frame, function
export milotic_image_scale, function
export milotic_image_to_cursor, function
export milotic_image_to_media_slot, function

export milotic_compress_probe, function
export milotic_compress_scratch, function
export milotic_compress_bound, function
export milotic_decompress_content_size, function
export milotic_compress, function
export milotic_decompress, function

export milotic_spk_scratch, function
export milotic_spk_open, function
export milotic_spk_find, function
export milotic_spk_read, function
export milotic_spk_build_init, function
export milotic_spk_build_add, function
export milotic_spk_build_finish, function

export milotic_tex_open, function
export milotic_tex_validate, function
export milotic_tex_decode_mip, function
export milotic_tex_encode, function
export milotic_tex_encode_blocks, function
export milotic_tex_decode_blocks, function

export milotic_mex_validate, function
export milotic_mex_find_section, function
export milotic_mex_build, function

region rodata, alloc, align=16
	emit_once deflate.rodata
	emit_once crc32.rodata
	emit_once crc32c.rodata
	emit_once xxh.rodata
	emit_once crph.rodata
end

region text, alloc, exec, align=16
	emit_once smem.text
	emit_once crc32.text
	emit_once crc32c.text
	emit_once xxh.text
	emit_once blake3.text
	emit_once deflate.text
	emit_once gzip.text
	emit_once lzw.text
	emit_once lz4.text
	emit_once lz4f.text
	emit_once zstd.text
	emit_once crph.text
	emit_once riff.text
	emit_once tif.text
	emit_once gjpeg.text
	emit_once img.text
	emit_once px.text
	emit_once imgscale.text
	emit_once png.text
	emit_once jpeg.text
	emit_once vp8.text
	emit_once webp.text
	emit_once qoi.text
	emit_once gif.text
	emit_once bmp.text
	emit_once ico.text
	emit_once tga.text
	emit_once pnm.text
	emit_once spk.text
	emit_once tex.text
	emit_once tcodec.text
	emit_once mmat.text
	emit_once mex.text
	emit_once mmed.text
end
