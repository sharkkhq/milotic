// media/c_media_abi.asm — Freestanding Dual-Arch C ABI Object for Milotic Media (`libmilotic_media`)
// Bundles Sapphire's 6-ABI std/image/ (PNG, JPEG, WebP, QOI, GIF, BMP, ICO/CUR, TGA, PNM),
// std/compress/ (Zstd, Gzip, Zlib, LZ4 Frame, LZ4 Raw, Deflate), and std/storage/spk.asm
// into a zero-libc, zero-syscall, zero-global relocatable object that composes cleanly with
// libmilotic, libmilotic_bifrost, libmilotic_kahlua, libmilotic_chai, and libmilotic_espresso.

import "std/mem.asm" as smem
import "std/hash/crc32.asm" as crc32
import "std/hash/crc32c.asm" as crc32c
import "std/hash/xxhash.asm" as xxh
import "std/crypto/blake3.asm" as blake3
import "std/compress/deflate.asm" as deflate
import "std/compress/gzip.asm" as gzip
import "std/compress/lzw.asm" as lzw
import "std/compress/lz4.asm" as lz4
import "std/compress/lz4_frame.asm" as lz4f
import "std/compress/zstd.asm" as zstd
import "std/parse/riff.asm" as riff
import "std/parse/tiff_ifd.asm" as tif
import "std/gfx/jpeg.asm" as gjpeg
import "std/image/types.asm" as it
import "std/image/image.asm" as img
import "std/image/pixel.asm" as px
import "std/image/png.asm" as png
import "std/image/jpeg.asm" as jpeg
import "std/image/vp8.asm" as vp8
import "std/image/webp.asm" as webp
import "std/image/qoi.asm" as qoi
import "std/image/gif.asm" as gif
import "std/image/bmp.asm" as bmp
import "std/image/ico.asm" as ico
import "std/image/tga.asm" as tga
import "std/image/pnm.asm" as pnm
import "std/storage/spk.asm" as spk
import "std/gfx/tex.asm" as tex
import "std/gfx/tex_codec.asm" as tcodec
import "std/gfx/mex_mat.asm" as mmat
import "std/gfx/mex.asm" as mex
import "./media.asm" as mmed

// ---- Public STB_GLOBAL C ABI Symbols ----
alias milotic_image_probe             = mmed.milotic_image_probe
alias milotic_image_decode_header     = mmed.milotic_image_decode_header
alias milotic_image_decode            = mmed.milotic_image_decode
alias milotic_image_encode_bound      = mmed.milotic_image_encode_bound
alias milotic_image_encode_scratch    = mmed.milotic_image_encode_scratch
alias milotic_image_encode            = mmed.milotic_image_encode
alias milotic_image_composite_frame   = mmed.milotic_image_composite_frame
alias milotic_image_dispose_frame     = mmed.milotic_image_dispose_frame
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
	emit deflate.rodata
	emit crc32.rodata
	emit crc32c.rodata
	emit xxh.rodata
end

region text, alloc, exec, align=16
	emit smem.text
	emit crc32.text
	emit crc32c.text
	emit xxh.text
	emit blake3.text
	emit deflate.text
	emit gzip.text
	emit lzw.text
	emit lz4.text
	emit lz4f.text
	emit zstd.text
	emit riff.text
	emit tif.text
	emit gjpeg.text
	emit img.text
	emit px.text
	emit png.text
	emit jpeg.text
	emit vp8.text
	emit webp.text
	emit qoi.text
	emit gif.text
	emit bmp.text
	emit ico.text
	emit tga.text
	emit pnm.text
	emit spk.text
	emit tex.text
	emit tcodec.text
	emit mmat.text
	emit mex.text
	emit mmed.text
end
