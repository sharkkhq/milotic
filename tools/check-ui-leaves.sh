#!/usr/bin/env bash
# Verify the standalone leaf contracts, including regions not normally emitted.
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ -z ${SAPPHIRE:-} ]]; then
    SAPPHIRE=sapphire
    if [[ -x ../sapphire/sapphire ]]; then SAPPHIRE=../sapphire/sapphire; fi
fi
read -ra abis <<< "${UI_LEAF_ABIS:-sysv_x64 aapcs64 darwin_x64 darwin_a64 win64_a64 win64_x64}"
((${#abis[@]})) || { echo 'No ABI selected' >&2; exit 1; }
tmp=$(mktemp -d)
trap 'rm -f "$tmp/import.asm" "$tmp/import.bin"; rmdir "$tmp"' EXIT

if git grep -n 'user/lib/gfx/' -- '*.asm' '*.hydro'; then
    echo 'Unexpected legacy GFX dependency' >&2
    exit 1
else
    [[ $? == 1 ]] || exit 1
fi
for module in ui_color.hydro ui_effects.hydro ui_surface.hydro ui_motion.hydro; do
    awk '/^[[:space:]]*(import|include)[[:space:]]/ && $2 !~ /^"std\// {bad=1}
         /^[[:space:]]*region[[:space:]]+(data|bss)([,[:space:]]|$)/ {bad=1}
         bad {print FILENAME ":" FNR ": unexpected leaf dependency or mutable region: " $0; exit 1}' "$module"
    printf 'import "%s/%s" as leaf\n' "$PWD" "$module" > "$tmp/import.asm"
    for abi in "${abis[@]}"; do
        echo "Checking $module ($abi)"
        rm -f "$tmp/import.bin"
        "$SAPPHIRE" build --target "$abi" "$tmp/import.asm" -o "$tmp/import.bin"
        if [[ ! -f $tmp/import.bin || -s $tmp/import.bin ]]; then
            echo 'Expected a zero-byte import' >&2
            exit 1
        fi
        result=$("$SAPPHIRE" check --target "$abi" --check-unemitted --contracts --failures-only "$module" 2>&1) || {
            echo "$result" >&2
            exit 1
        }
        echo "$result"
        grep -Eq '^# check summary: [1-9][0-9]* proven, 0 violated, 0 unproven, 0 findings$' <<< "$result"
    done
done
