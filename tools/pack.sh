#!/usr/bin/env bash
# tools/pack.sh — Package a Ruby-style Milotic app (UIML + CSS + Kahlua Lua) into
# standalone zero-libc native desktop executables across Linux, macOS, and Windows.
#
# Usage:
#   tools/pack.sh --uiml app.uiml [--css app.css] [--lua app.lua]
#                 [--title "My App"] [--app-id com.example.app]
#                 [--width 780] [--height 520]
#                 [--chrome auto|native|portable|pantheon|macos|win]
#                 [--fonts fonts.glyf] [--icons icons.vpk]
#                 [--target sysv_x64|aapcs64|darwin_a64|darwin_x64|win64_a64|all]
#                 [--macos-bundle] [-o out_prefix]
set -euo pipefail
shopt -u patsub_replacement 2>/dev/null || true

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SAPPHIRE="${SAPPHIRE:-$ROOT/../sapphire/sapphire}"
KAHLUA_HOST="${KAHLUA_HOST:-$ROOT/../kahlua/build/kahlua_host}"
KAHLUA_DIR="${KAHLUA_DIR:-$ROOT/../kahlua}"
SAPPHIRE_ROOT="$(cd "$(dirname "$SAPPHIRE")" && pwd)"

UIML=""
CSS=""
LUA=""
FONTS=""
ICONS=""
TITLE="Milotic App"
APP_ID="com.sharkkhq.milotic.app"
WIDTH=780
HEIGHT=520
CHROME="auto"
TARGETS="sysv_x64"
OUT_PREFIX="$ROOT/build/milotic_app"
MACOS_BUNDLE=0

need_arg() {
    [[ $# -ge 2 ]] || { echo "[FAIL] $1 requires an argument" >&2; exit 1; }
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --uiml)         need_arg "$@"; UIML="$2"; shift 2 ;;
        --css)          need_arg "$@"; CSS="$2"; shift 2 ;;
        --lua)          need_arg "$@"; LUA="$2"; shift 2 ;;
        --fonts)        need_arg "$@"; FONTS="$2"; shift 2 ;;
        --icons)        need_arg "$@"; ICONS="$2"; shift 2 ;;
        --title)        need_arg "$@"; TITLE="$2"; shift 2 ;;
        --app-id)       need_arg "$@"; APP_ID="$2"; shift 2 ;;
        --width)        need_arg "$@"; WIDTH="$2"; shift 2 ;;
        --height)       need_arg "$@"; HEIGHT="$2"; shift 2 ;;
        --chrome)       need_arg "$@"; CHROME="$2"; shift 2 ;;
        --target)       need_arg "$@"; TARGETS="$2"; shift 2 ;;
        --macos-bundle) MACOS_BUNDLE=1; shift ;;
        -o|--out)       need_arg "$@"; OUT_PREFIX="$2"; shift 2 ;;
        -h|--help)      sed -n '2,15p' "$0"; exit 0 ;;
        *)              echo "[FAIL] unknown option: $1" >&2; exit 1 ;;
    esac
done

[[ -n "$UIML" && -f "$UIML" ]] || { echo "[FAIL] --uiml <file> is required" >&2; exit 1; }
[[ -x "$SAPPHIRE" ]] || { echo "[FAIL] sapphire not found at $SAPPHIRE" >&2; exit 1; }
[[ -x "$KAHLUA_HOST" ]] || { echo "[FAIL] kahlua_host not found at $KAHLUA_HOST" >&2; exit 1; }
[[ "$WIDTH" =~ ^[1-9][0-9]*$ && "$HEIGHT" =~ ^[1-9][0-9]*$ ]] || { echo "[FAIL] --width and --height must be positive integers" >&2; exit 1; }
(( WIDTH >= 160 && WIDTH <= 16384 && HEIGHT >= 120 && HEIGHT <= 16384 )) || { echo "[FAIL] --width must be 160..16384 and --height 120..16384" >&2; exit 1; }

asm_escape() {
    local s="$1"
    if [[ "$s" == *$'\n'* || "$s" == *$'\r'* ]]; then
        echo "[FAIL] string arguments may not contain newlines" >&2
        exit 1
    fi
    s="${s//\\/\\\\}"
    s="${s//\"/\\\"}"
    printf '%s' "$s"
}

xml_escape() {
    local s="$1"
    s="${s//&/&amp;}"
    s="${s//</&lt;}"
    s="${s//>/&gt;}"
    s="${s//\"/&quot;}"
    s="${s//\'/&apos;}"
    printf '%s' "$s"
}

BUILD_DIR="${BUILD_DIR:-build}"
TITLE_ASM="$(asm_escape "$TITLE")"
APP_ID_ASM="$(asm_escape "$APP_ID")"
TITLE_XML="$(xml_escape "$TITLE")"
APP_ID_XML="$(xml_escape "$APP_ID")"

case "$CHROME" in
    auto|csd)                    CHROME_ID=0 ;;
    native|ssd)                  CHROME_ID=1 ;;
    pantheon)                   CHROME_ID=2 ;;
    portable)
        CHROME_ID=3
        FONTS="${FONTS:-$SAPPHIRE_ROOT/std/font/fonts.glyf}"
        ;;
    macos)                       CHROME_ID=3 ;;
    win)                         CHROME_ID=4 ;;
    *)                           echo "[FAIL] unknown --chrome value: $CHROME (expected auto|native|portable|pantheon|macos|win)" >&2; exit 1 ;;
esac

if [[ "$TARGETS" == "all" ]]; then
    TARGET_LIST=(sysv_x64 aapcs64 darwin_a64 darwin_x64 win64_a64)
else
    IFS=',' read -r -a TARGET_LIST <<< "$TARGETS"
fi

TMP="$(mktemp -d "${TMPDIR:-/tmp}/milotic_pack.XXXXXX")"
trap 'rm -rf "$TMP"' EXIT
TMP_ASM="$(asm_escape "$TMP")"

[[ "$BUILD_DIR" = /* ]] || BUILD_DIR="$ROOT/$BUILD_DIR"
mkdir -p "$BUILD_DIR"
KAHLUA_ABS="$(cd "$KAHLUA_DIR" && pwd)"
ROOT_ASM="$(asm_escape "$ROOT")"

# Precompile stripped KBC1 bytecode for sdk_ui.lua + optional app.lua
"$KAHLUA_HOST" --check "$ROOT/kahlua/sdk_ui.lua"
"$KAHLUA_HOST" --compile --strip -o "$TMP/sdk_ui.kbc" "$ROOT/kahlua/sdk_ui.lua"

if [[ -n "$LUA" ]]; then
    [[ -f "$LUA" ]] || { echo "[FAIL] --lua file not found: $LUA" >&2; exit 1; }
    "$KAHLUA_HOST" --check "$LUA"
    "$KAHLUA_HOST" --compile --strip -o "$TMP/app.kbc" "$LUA"
else
    : > "$TMP/app.kbc"
fi

UIML_ABS="$(asm_escape "$(realpath "$UIML")")"
CSS_LINE=""
if [[ -n "$CSS" ]]; then
    [[ -f "$CSS" ]] || { echo "[FAIL] --css file not found: $CSS" >&2; exit 1; }
    CSS_ABS="$(asm_escape "$(realpath "$CSS")")"
    CSS_LINE="    incbin \"$CSS_ABS\""
fi

FONTS_ARGS="fonts=empty_blob, fonts_end=empty_blob"
FONTS_BLOCK=""
if [[ -n "$FONTS" ]]; then
    [[ -f "$FONTS" ]] || { echo "[FAIL] --fonts file not found: $FONTS" >&2; exit 1; }
    FONTS_ABS="$(asm_escape "$(realpath "$FONTS")")"
    FONTS_ARGS="fonts=fonts_s, fonts_end=fonts_e"
    FONTS_BLOCK="$(printf 'align 16\nfonts_s:\n    incbin "%s"\nfonts_e:\n' "$FONTS_ABS")"
fi

ICONS_ARGS="icons=empty_blob, icons_end=empty_blob"
ICONS_BLOCK=""
if [[ -n "$ICONS" ]]; then
    [[ -f "$ICONS" ]] || { echo "[FAIL] --icons file not found: $ICONS" >&2; exit 1; }
    ICONS_ABS="$(asm_escape "$(realpath "$ICONS")")"
    ICONS_ARGS="icons=icons_s, icons_end=icons_e"
    ICONS_BLOCK="$(printf 'align 16\nicons_s:\n    incbin "%s"\nicons_e:\n' "$ICONS_ABS")"
fi

cat > "$TMP/app_gen.asm" <<EOF
import "std/host_exe.asm" as host
import "std/bifrost/pixel.hydro" as pixel
import "${ROOT_ASM}/host/app_spine.asm" as spine
import "${ROOT_ASM}/host/app_entry.hydro" as app

org spine.ORG_BASE
emit spine.start(entry_fn=app.main)
emit spine.package(title=app_title, app_id=app_id, uiml=uiml_s, uiml_end=uiml_e, css=css_s, css_end=css_e, sdk=sdk_s, sdk_end=sdk_e, script=scr_s, script_end=scr_e, ${FONTS_ARGS}, ${ICONS_ARGS}, width=${WIDTH}, height=${HEIGHT}, chrome=${CHROME_ID})
align 16
empty_blob: byte 0
app_title:  byte "${TITLE_ASM}", 0
app_id:     byte "${APP_ID_ASM}", 0
uiml_s:     incbin "${UIML_ABS}"
uiml_e:     byte 0
css_s:
${CSS_LINE}
css_e:      byte 0
align 16
sdk_s:      incbin "${TMP_ASM}/sdk_ui.kbc"
sdk_e:
align 16
scr_s:      incbin "${TMP_ASM}/app.kbc"
scr_e:
${FONTS_BLOCK}
${ICONS_BLOCK}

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
EOF

mkdir -p "$(dirname "$OUT_PREFIX")"

for tgt in "${TARGET_LIST[@]}"; do
    extra=()
    ext=""
    case "$tgt" in
        darwin_*) extra=(--sign-macho) ;;
        win64_*)  ext=".exe" ;;
    esac
    if [[ "${#TARGET_LIST[@]}" -eq 1 ]]; then
        out_bin="${OUT_PREFIX}${ext}"
    else
        out_bin="${OUT_PREFIX}_${tgt}${ext}"
    fi
    "$SAPPHIRE" build --no-cache ${extra[@]+"${extra[@]}"} --target "$tgt" -I "$KAHLUA_ABS" -I "$SAPPHIRE_ROOT" -o "$out_bin" "$TMP/app_gen.asm"
    chmod +x "$out_bin"
    echo "[PACK] Built $tgt -> $out_bin ($(wc -c < "$out_bin") bytes)"

    if [[ "$MACOS_BUNDLE" -eq 1 && "$tgt" == darwin_* ]]; then
        bundle_dir="${out_bin}.app"
        bin_name="$(basename "$out_bin")"
        mkdir -p "$bundle_dir/Contents/MacOS"
        cp "$out_bin" "$bundle_dir/Contents/MacOS/$bin_name"
        cat > "$bundle_dir/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleName</key><string>${TITLE_XML}</string>
    <key>CFBundleIdentifier</key><string>${APP_ID_XML}</string>
    <key>CFBundleExecutable</key><string>$(xml_escape "${bin_name}")</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>CFBundleShortVersionString</key><string>1.0.0</string>
    <key>NSHighResolutionCapable</key><true/>
</dict>
</plist>
PLIST
        echo "[PACK] Created macOS bundle -> $bundle_dir"
    fi
done
