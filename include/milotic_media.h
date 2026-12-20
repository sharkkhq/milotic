/* ============================================================================
 * include/milotic_media.h — Freestanding Zero-Malloc Media, Image, Compression
 *                           & SPK Archive C ABI for Milotic
 *
 * Powered by Sapphire's 6-ABI std/image/, std/compress/ & std/storage/spk.asm.
 * Composes cleanly with libmilotic.a, libmilotic_bifrost.a, libmilotic_kahlua.a,
 * libmilotic_chai.a, or libmilotic_espresso.a (zero libc, zero OS syscalls,
 * zero global mutable state, zero symbol overlap).
 * License: MIT
 * ============================================================================ */

#ifndef MILOTIC_MEDIA_H
#define MILOTIC_MEDIA_H

#include <stddef.h>
#include <stdint.h>
#include "milotic.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Media Status Codes (0 = OK, negative = error) ---- */
enum {
    MILOTIC_MEDIA_OK              = 0,
    MILOTIC_MEDIA_ERR_INVALID     = -1,
    MILOTIC_MEDIA_ERR_CORRUPT     = -2,
    MILOTIC_MEDIA_ERR_UNSUPPORTED = -3,
    MILOTIC_MEDIA_ERR_BUFFER      = -4,
    MILOTIC_MEDIA_ERR_OVERFLOW    = -5,
    MILOTIC_MEDIA_ERR_EOF         = -6,
    MILOTIC_MEDIA_ERR_NOT_FOUND   = -7,
    MILOTIC_MEDIA_ERR_BOMB        = -8
};

/* ---- Image Codec IDs (matches std/image/types.asm CodecId) ---- */
enum {
    MILOTIC_IMG_CODEC_UNKNOWN = 0,
    MILOTIC_IMG_CODEC_PNG     = 1,
    MILOTIC_IMG_CODEC_JPEG    = 2,
    MILOTIC_IMG_CODEC_QOI     = 3,
    MILOTIC_IMG_CODEC_BMP     = 4,
    MILOTIC_IMG_CODEC_GIF     = 5,
    MILOTIC_IMG_CODEC_WEBP    = 6,
    MILOTIC_IMG_CODEC_TGA     = 7,
    MILOTIC_IMG_CODEC_PNM     = 8,
    MILOTIC_IMG_CODEC_PAM     = 9,
    MILOTIC_IMG_CODEC_ICO     = 11,
    MILOTIC_IMG_CODEC_CUR     = 12,
    MILOTIC_IMG_CODEC_TEX1    = 35
};

/* ---- Image Pixel Formats ---- */
enum {
    MILOTIC_IMG_FMT_AUTO         = 0,
    MILOTIC_IMG_FMT_RGBA8        = 1,   /* R,G,B,A bytes (straight) */
    MILOTIC_IMG_FMT_RGB8         = 2,   /* R,G,B bytes */
    MILOTIC_IMG_FMT_BGRA8        = 3,   /* B,G,R,A bytes = straight ARGB8888 on LE */
    MILOTIC_IMG_FMT_ARGB8_PREMUL = 100  /* B,G,R,A premultiplied = Milotic native ARGB8888 */
};

/* ---- Image Info / Decode / Encode Flags ---- */
enum {
    MILOTIC_IMG_FLAG_HAS_ALPHA    = 1u << 0,
    MILOTIC_IMG_FLAG_PREMUL_ALPHA = 1u << 1,
    MILOTIC_IMG_FLAG_ANIMATED     = 1u << 2,
    MILOTIC_IMG_FLAG_HDR          = 1u << 3,
    MILOTIC_IMG_FLAG_INTERLACED   = 1u << 4
};

enum {
    MILOTIC_IMG_DEC_APPLY_ORIENT = 1u << 0,
    MILOTIC_IMG_DEC_KEEP_BLOCKS  = 1u << 1,
    MILOTIC_IMG_DEC_PREMUL_ALPHA = 1u << 2
};

enum {
    MILOTIC_IMG_ENC_LOSSLESS = 1u << 0,
    MILOTIC_IMG_ENC_RLE      = 1u << 1,
    MILOTIC_IMG_ENC_TOP_DOWN = 1u << 2,
    MILOTIC_IMG_ENC_FAST     = 1u << 3,
    MILOTIC_IMG_ENC_ALPHA    = 1u << 4
};

/* 64-byte image metadata (matches std/image/types.asm ImageInfo byte-for-byte) */
typedef struct milotic_image_info {
    uint32_t width;
    uint32_t height;
    uint32_t depth_or_layers;
    uint32_t mip_count;
    uint32_t frame_count;
    uint32_t loop_count;
    uint32_t codec;
    uint32_t pixel_format;
    uint16_t color_space;
    uint16_t transfer;
    uint8_t  bit_depth;
    uint8_t  channels;
    uint8_t  orientation;
    uint8_t  flags;
    uint8_t  cicp[4];
    uint16_t hotspot_x;
    uint16_t hotspot_y;
    uint64_t scratch_needed;
    uint64_t decoded_bytes;
} milotic_image_info_t;

/* 32-byte animation frame metadata (matches std/image/types.asm FrameInfo byte-for-byte) */
typedef struct milotic_frame_info {
    uint32_t x;
    uint32_t y;
    uint32_t width;
    uint32_t height;
    uint32_t delay_ms;
    uint32_t index;
    uint32_t bg_rgba;
    uint8_t  dispose_op;
    uint8_t  blend_op;
    uint16_t flags;
} milotic_frame_info_t;

/* 80-byte image decode descriptor (matches std/image/types.asm DecodeDesc byte-for-byte) */
typedef struct milotic_image_decode_desc {
    const uint8_t        *src;
    size_t                src_len;
    uint8_t              *dst;
    size_t                dst_capacity;
    uint8_t              *scratch;
    size_t                scratch_len;
    milotic_image_info_t *info_out;
    milotic_frame_info_t *frame_out;
    uint32_t              frame_index;
    uint32_t              desired_format; /* 0 -> RGBA8; or MILOTIC_IMG_FMT_* */
    uint32_t              mip_level;
    uint32_t              flags;          /* MILOTIC_IMG_DEC_* */
} milotic_image_decode_desc_t;

/* 80-byte image encode descriptor (matches std/image/types.asm EncodeDesc byte-for-byte) */
typedef struct milotic_image_encode_desc {
    const uint8_t *src;
    uint8_t       *dst;
    size_t         dst_capacity;
    uint8_t       *scratch;
    size_t         scratch_len;
    size_t        *out_bytes;
    uint32_t       width;
    uint32_t       height;
    uint32_t       stride_bytes; /* 0 -> tightly packed width * bpp */
    uint32_t       src_format;   /* MILOTIC_IMG_FMT_RGBA8 / RGB8 / BGRA8 / ARGB8_PREMUL */
    uint32_t       quality;      /* 1..100 for JPEG (0 -> 85) */
    uint32_t       flags;        /* MILOTIC_IMG_ENC_* */
    uint16_t       color_space;
    uint16_t       transfer;
    uint16_t       hotspot_x;    /* for ICO/CUR encoding */
    uint16_t       hotspot_y;
} milotic_image_encode_desc_t;

/* 40-byte animation frame composite descriptor (matches std/image/pixel.asm CompositeDesc) */
typedef struct milotic_anim_composite_desc {
    uint8_t                    *canvas;
    uint8_t                    *prev_backup;
    const uint8_t              *frame_rgba;
    const milotic_frame_info_t *frame;
    uint32_t                    canvas_width;
    uint32_t                    canvas_height;
} milotic_anim_composite_desc_t;

/* 48-byte image scaling descriptor (matches std/image/scale.asm ScaleDesc byte-for-byte) */
enum {
    MILOTIC_SCALE_AUTO     = 0, /* Box downscale / bilinear upscale automatically */
    MILOTIC_SCALE_BOX      = 1, /* Area-averaging box filter (downscale) */
    MILOTIC_SCALE_BILINEAR = 2  /* Bilinear interpolation */
};

typedef struct milotic_image_scale_desc {
    const uint8_t *src;
    uint8_t       *dst;
    uint32_t       src_w;
    uint32_t       src_h;
    uint32_t       src_stride; /* bytes per row (0 -> src_w * 4) */
    uint32_t       dst_w;
    uint32_t       dst_h;
    uint32_t       dst_stride; /* bytes per row (0 -> dst_w * 4) */
    uint32_t       y0;         /* optional dst row start (0 for full image) */
    uint32_t       y1;         /* optional dst row end (0 -> dst_h) */
} milotic_image_scale_desc_t;

/* Note: all `scratch` buffers passed to image, compression, SPK, TEX1 & MEX1
 * functions should be at least 8-byte aligned (malloc() satisfies this). */

/* ---- 1. Multi-Format Image Probe, Decode, Encode, Scale & Milotic Bridges ---- */
MILOTIC_ABI uint32_t milotic_image_probe(const void *src, size_t src_len);
MILOTIC_ABI int32_t  milotic_image_decode_header(const void *src, size_t src_len, milotic_image_info_t *out_info);
MILOTIC_ABI int32_t  milotic_image_decode(const milotic_image_decode_desc_t *desc);
MILOTIC_ABI size_t   milotic_image_encode_bound(uint32_t codec, uint32_t width, uint32_t height, uint32_t flags);
MILOTIC_ABI size_t   milotic_image_encode_scratch(uint32_t codec, uint32_t width, uint32_t height, uint32_t src_format);
MILOTIC_ABI int32_t  milotic_image_encode(uint32_t codec, const milotic_image_encode_desc_t *desc);
MILOTIC_ABI int32_t  milotic_image_composite_frame(const milotic_anim_composite_desc_t *desc);
MILOTIC_ABI int32_t  milotic_image_dispose_frame(const milotic_anim_composite_desc_t *desc);
MILOTIC_ABI int32_t  milotic_image_scale(uint32_t mode, const milotic_image_scale_desc_t *desc);

/* Bridge helpers: wrap decoded premultiplied ARGB8888 pixels for Milotic cursors & media slots */
MILOTIC_ABI int32_t  milotic_image_to_cursor(const milotic_image_info_t *info, const uint32_t *premul_argb, uint32_t cursor_id, milotic_cursor_image_t *out_cursor);
MILOTIC_ABI int32_t  milotic_image_to_media_slot(const milotic_image_info_t *info, const uint32_t *premul_argb, int32_t node_id, milotic_media_slot_t *out_slot);

/* ---- 2. Freestanding Compression & Decompression (Zstd, Gzip, Zlib, LZ4, Deflate) ---- */
enum {
    MILOTIC_COMP_AUTO        = 0,
    MILOTIC_COMP_ZSTD        = 1,
    MILOTIC_COMP_GZIP        = 2,
    MILOTIC_COMP_ZLIB        = 3,
    MILOTIC_COMP_LZ4_FRAME   = 4,
    MILOTIC_COMP_LZ4_RAW     = 5,
    MILOTIC_COMP_DEFLATE_RAW = 6
};

/* 64-byte compression/decompression descriptor */
typedef struct milotic_compress_desc {
    const uint8_t *src;
    size_t         src_len;
    uint8_t       *dst;
    size_t         dst_capacity;
    uint8_t       *scratch;
    size_t         scratch_len;
    size_t        *out_bytes;
    uint32_t       codec;     /* MILOTIC_COMP_* (AUTO allowed on decompress) */
    uint32_t       max_ratio; /* Optional bomb guard for gzip/zlib (0 = default 256x) */
} milotic_compress_desc_t;

MILOTIC_ABI uint32_t milotic_compress_probe(const void *src, size_t src_len);
MILOTIC_ABI size_t   milotic_compress_scratch(uint32_t codec, uint32_t is_encode);
MILOTIC_ABI size_t   milotic_compress_bound(uint32_t codec, size_t src_len);
/* Returns 1 if uncompressed size is known (written to *out_size), 0 if unknown, <0 on error */
MILOTIC_ABI int32_t  milotic_decompress_content_size(uint32_t codec, const void *src, size_t src_len, uint64_t *out_size);
MILOTIC_ABI int32_t  milotic_compress(const milotic_compress_desc_t *desc);
MILOTIC_ABI int32_t  milotic_decompress(const milotic_compress_desc_t *desc);

/* ---- 3. Verified SPK Asset Packs (BLAKE3 + CRC32C + LZ4/Zstd) ---- */
enum {
    MILOTIC_SPK_COMP_NONE     = 0,
    MILOTIC_SPK_COMP_LZ4      = 1,
    MILOTIC_SPK_COMP_ZSTD     = 2,
    MILOTIC_SPK_COMP_CORPHISH = 3
};

enum {
    MILOTIC_SPK_FLAG_CONTENT_DEDUP   = 1u << 0,
    MILOTIC_SPK_FLAG_MMAP_ALIGNED    = 1u << 1,
    MILOTIC_SPK_FLAG_HAS_TAIL_DIGEST = 1u << 2
};

/* Opaque 144-byte validated SPK archive handle (matches std/storage/spk.asm SpkArchive) */
typedef struct milotic_spk_archive {
    uint64_t _opaque[18];
} milotic_spk_archive_t;

/* 32-byte SPK entry metadata returned by milotic_spk_find */
typedef struct milotic_spk_entry {
    uint32_t dir_idx;
    uint32_t blob_idx;
    uint64_t logical_bytes;
    uint64_t stored_bytes;
    uint16_t asset_magic_kind;
    uint8_t  codec;
    uint8_t  flags;
    uint32_t _pad0;
} milotic_spk_entry_t;

/* 48-byte SPK read request (matches std/storage/spk.asm SpkReadRange) */
typedef struct milotic_spk_read_desc {
    uint32_t dir_idx;
    uint32_t _pad0;
    uint64_t offset;
    uint8_t *dst;
    size_t   len;
    uint8_t *scratch;
    size_t   scratch_len;
} milotic_spk_read_desc_t;

/* 40-byte SPK open descriptor */
typedef struct milotic_spk_open_desc {
    const uint8_t         *data;
    size_t                 len;
    milotic_spk_archive_t *out_archive;
    uint8_t               *scratch;     /* >= 1872B (8B aligned) for any non-empty or tail-digest archive */
    size_t                 scratch_len;
} milotic_spk_open_desc_t;

/* Opaque 136-byte SPK archive builder (matches std/storage/spk.asm SpkBuilder) */
typedef struct milotic_spk_builder {
    uint64_t _opaque[17];
} milotic_spk_builder_t;

/* 64-byte SPK builder config (matches std/storage/spk.asm SpkBuildConfig) */
typedef struct milotic_spk_build_config {
    uint8_t *out_buf;
    size_t   out_cap;
    uint8_t *work_buf;
    size_t   work_cap;
    uint32_t max_entries;
    uint32_t max_blobs;
    uint32_t max_chunks;
    uint32_t strings_cap;
    uint32_t flags;
    uint32_t chunk_bytes;
    uint16_t pack_tier;
    uint8_t  page_shift;
    uint8_t  default_codec; /* MILOTIC_SPK_COMP_* */
    uint32_t _pad0;
} milotic_spk_build_config_t;

/* 40-byte SPK add-entry request (matches std/storage/spk.asm SpkBuildAddReq) */
typedef struct milotic_spk_build_add {
    const char    *path;
    size_t         path_len;
    const uint8_t *payload;
    size_t         payload_len;
    uint16_t       asset_magic_kind;
    uint8_t        codec;      /* MILOTIC_SPK_COMP_* */
    uint8_t        align_page;
    uint32_t       _pad0;
} milotic_spk_build_add_t;

/* Returns required scratch bytes for SPK open & read (chunk_bytes == 0 -> 65536 default) */
MILOTIC_ABI size_t   milotic_spk_scratch(uint32_t codec, uint32_t chunk_bytes);
MILOTIC_ABI int32_t  milotic_spk_open(const milotic_spk_open_desc_t *desc);
MILOTIC_ABI int32_t  milotic_spk_find(const milotic_spk_archive_t *arch, const char *path, size_t path_len, milotic_spk_entry_t *out_entry);
MILOTIC_ABI int32_t  milotic_spk_read(const milotic_spk_archive_t *arch, const milotic_spk_read_desc_t *desc);
MILOTIC_ABI int32_t  milotic_spk_build_init(milotic_spk_builder_t *b, const milotic_spk_build_config_t *cfg);
MILOTIC_ABI int32_t  milotic_spk_build_add(milotic_spk_builder_t *b, const milotic_spk_build_add_t *req);
MILOTIC_ABI int32_t  milotic_spk_build_finish(milotic_spk_builder_t *b, size_t *out_bytes);

/* ---- 4. Sapphire TEX1 Texture Container & GPU Block Codecs (BC1/BC3/BC4/BC5/BC7/ASTC4x4) ---- */
enum {
    MILOTIC_TEX_FMT_BC1      = 1,
    MILOTIC_TEX_FMT_BC3      = 3,
    MILOTIC_TEX_FMT_BC4      = 4,
    MILOTIC_TEX_FMT_BC5      = 5,
    MILOTIC_TEX_FMT_BC7      = 7,
    MILOTIC_TEX_FMT_ASTC_4X4 = 8,
    MILOTIC_TEX_FMT_RGBA8    = 9
};

enum {
    MILOTIC_TEX_COMP_NONE     = 0,
    MILOTIC_TEX_COMP_LZ4      = 1,
    MILOTIC_TEX_COMP_ZSTD     = 2,
    MILOTIC_TEX_COMP_CORPHISH = 3
};

/* 128-byte TEX1 header (matches std/image/tex.asm TexHeader byte-for-byte) */
typedef struct milotic_tex_header {
    uint32_t magic;
    uint16_t format_version;
    uint16_t pixel_format;
    uint32_t flags;
    uint32_t width;
    uint32_t height;
    uint32_t depth_or_layers;
    uint8_t  dimension;
    uint8_t  color_space;
    uint8_t  mip_count;
    uint8_t  tail_mip_count;
    uint8_t  wrap_u;
    uint8_t  wrap_v;
    uint8_t  wrap_w;
    uint8_t  max_aniso;
    uint64_t mip_table_off;
    uint64_t payload_off;
    uint64_t payload_bytes;
    uint64_t file_bytes;
    uint32_t avg_color_linear[4];
    uint32_t frame_rate_hz;
    uint32_t source_kind;
    uint8_t  payload_blake3[32];
    uint32_t header_crc32c;
    uint8_t  page_shift;
    uint8_t  reserved0[3];
} milotic_tex_header_t;

/* 24-byte TEX1 mip input (matches std/image/tex.asm TexMipInput) */
typedef struct milotic_tex_mip_input {
    const uint8_t *data;
    size_t         len;
    uint8_t        compression; /* MILOTIC_TEX_COMP_* */
    uint8_t        _pad[7];
} milotic_tex_mip_input_t;

/* 52-byte TEX1 encode options (matches std/image/tex.asm TexEncodeOpts) */
typedef struct milotic_tex_encode_opts {
    uint16_t pixel_format;   /* MILOTIC_TEX_FMT_* */
    uint8_t  dimension;      /* 1 = 2D */
    uint8_t  color_space;    /* 0 = linear, 1 = sRGB */
    uint8_t  mip_count;
    uint8_t  tail_mip_count;
    uint8_t  wrap_u;
    uint8_t  wrap_v;
    uint8_t  wrap_w;
    uint8_t  max_aniso;
    uint8_t  page_shift;
    uint8_t  _pad0;
    uint32_t flags;
    uint32_t width;
    uint32_t height;
    uint32_t depth_or_layers;
    uint32_t avg_color_linear[4];
    uint32_t frame_rate_hz;
    uint32_t source_kind;
} milotic_tex_encode_opts_t;

/* 64-byte TEX1 encode request (matches std/image/tex.asm TexEncodeReq) */
typedef struct milotic_tex_encode_req {
    const milotic_tex_encode_opts_t *opts;
    const milotic_tex_mip_input_t   *mips;
    uint8_t                         *dst;
    size_t                           dst_cap;
    uint8_t                         *b3_scratch;   /* >= 1872B */
    uint8_t                         *comp_scratch; /* >= 163840B for Zstd, 4096B for LZ4 */
    size_t                           comp_cap;
    size_t                          *out_bytes;
} milotic_tex_encode_req_t;

/* 72-byte TEX1 mip decode descriptor */
typedef struct milotic_tex_decode_mip_desc {
    const uint8_t *data;
    size_t         len;
    uint8_t       *dst;
    size_t         dst_capacity;
    uint8_t       *zstd_scratch;     /* >= 147456B (8B aligned) if Zstd-compressed */
    size_t         zstd_scratch_len;
    size_t        *out_bytes;
    uint32_t       mip_level;
    uint32_t       out_width;
    uint32_t       out_height;
    uint32_t       out_row_pitch;
} milotic_tex_decode_mip_desc_t;

/* 56-byte GPU block codec descriptor (encode RGBA8->blocks or decode blocks->RGBA8) */
typedef struct milotic_tex_block_desc {
    const uint8_t *src;
    size_t         src_len;
    uint8_t       *dst;
    size_t         dst_capacity;
    size_t        *out_bytes;
    uint32_t       width;
    uint32_t       height;
    uint16_t       fmt;   /* MILOTIC_TEX_FMT_BC1..ASTC_4X4 */
    uint16_t       _pad0;
    uint32_t       _pad1;
} milotic_tex_block_desc_t;

MILOTIC_ABI int32_t milotic_tex_open(const void *data, size_t len, milotic_tex_header_t *out_hdr);
MILOTIC_ABI int32_t milotic_tex_validate(const void *data, size_t len, void *scratch_b3);
MILOTIC_ABI int32_t milotic_tex_decode_mip(milotic_tex_decode_mip_desc_t *desc);
MILOTIC_ABI int32_t milotic_tex_encode(const milotic_tex_encode_req_t *req);
MILOTIC_ABI int32_t milotic_tex_encode_blocks(const milotic_tex_block_desc_t *desc);
MILOTIC_ABI int32_t milotic_tex_decode_blocks(const milotic_tex_block_desc_t *desc);

/* ---- 5. Sapphire MEX1 3D Asset Container (<viewport-3d> Assets) ---- */
enum {
    MILOTIC_MEX_KIND_ASSET = 0,
    MILOTIC_MEX_KIND_MESH  = 1,
    MILOTIC_MEX_KIND_RIG   = 2,
    MILOTIC_MEX_KIND_CLIP  = 3,
    MILOTIC_MEX_KIND_MAT   = 4
};

enum {
    MILOTIC_MEX_SEC_VCHUNKS  = 1,
    MILOTIC_MEX_SEC_VPOS     = 2,
    MILOTIC_MEX_SEC_VATTR    = 3,
    MILOTIC_MEX_SEC_MDESC    = 9,
    MILOTIC_MEX_SEC_LODS     = 11,
    MILOTIC_MEX_SEC_MATS     = 12,
    MILOTIC_MEX_SEC_SKEL     = 13,
    MILOTIC_MEX_SEC_CLIPS    = 14,
    MILOTIC_MEX_SEC_TEXTURES = 17
};

/* 32-byte MEX1 section descriptor (matches std/scene/mex.asm MexSectionDesc) */
typedef struct milotic_mex_section {
    uint32_t kind;
    uint32_t flags;
    uint64_t byte_off;
    uint64_t byte_len;
    uint32_t elem_count;
    uint32_t elem_stride;
} milotic_mex_section_t;

/* 32-byte MEX1 build section input (matches std/scene/mex.asm MexBuildSection) */
typedef struct milotic_mex_build_section {
    uint32_t       kind;
    uint32_t       flags;
    const uint8_t *data;
    size_t         byte_len;
    uint32_t       elem_count;
    uint32_t       elem_stride;
} milotic_mex_build_section_t;

/* 48-byte MEX1 build options (matches std/scene/mex.asm MexBuildOpts) */
typedef struct milotic_mex_build_opts {
    uint8_t  kind;
    uint8_t  page_shift;
    int8_t   grid_exp;
    uint8_t  pad0;
    uint32_t flags;
    float    max_morph_disp_m;
    float    static_conservative_radius;
    uint32_t vertex_count;
    uint32_t meshlet_count;
    uint32_t bone_count;
    uint32_t clip_count;
    uint32_t material_count;
    uint32_t lod_count;
    uint32_t vchunk_count;
    uint32_t pad1;
} milotic_mex_build_opts_t;

/* 48-byte MEX1 build descriptor */
typedef struct milotic_mex_build_desc {
    const milotic_mex_build_opts_t    *opts;
    const milotic_mex_build_section_t *sections;
    uint8_t                           *out_buf;
    size_t                             out_cap;
    size_t                            *out_bytes;
    uint32_t                           section_count;
    uint32_t                           _pad0;
} milotic_mex_build_desc_t;

MILOTIC_ABI int32_t milotic_mex_validate(const void *data, size_t len, void *scratch, size_t scratch_len);
MILOTIC_ABI int32_t milotic_mex_find_section(const void *data, size_t len, uint32_t kind, milotic_mex_section_t *out_sec);
MILOTIC_ABI int32_t milotic_mex_build(const milotic_mex_build_desc_t *desc);

#ifdef __cplusplus
}
#endif

#endif /* MILOTIC_MEDIA_H */
