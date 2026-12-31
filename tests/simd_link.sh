#!/bin/sh
set -eu
sapphire=$1
tmp=$(mktemp -d)
trap 'rm -f "$tmp/plain" "$tmp/linked" "$tmp/plan"; rmdir "$tmp"' EXIT

for target in sysv_x64 aapcs64; do
    for root in swizzle_argb_rgba_row swizzle_argb_rgba_rect fill_u32_rect; do
        "$sapphire" check -t "$target" -I . --failures-only /dev/stdin <<EOF
import "simd_ops.hydro" as s
link s.$root as image
emit image.text
emit image.rodata
EOF
    done
done

compare_images() {
    printf '%s\n' "$1" | "$sapphire" build -t sysv_x64 -I . /dev/stdin -o "$tmp/plain"
    printf '%s\n' "$2" | "$sapphire" build -t sysv_x64 -I . /dev/stdin -o "$tmp/linked"
    cmp "$tmp/plain" "$tmp/linked"
}

# Linking an already placed root must not add any unplanned regions.
explicit='import "simd_ops.hydro" as s
import "std/arch/cpu.asm" as cpu
import "std/bifrost/drivers/cpu_pixel.hydro" as px
import "std/bifrost/drivers/cpu_pixel_dispatch.hydro" as pxdisp
emit cpu.text
emit px.text
emit px.text_avx2
emit pxdisp.text
emit s.text
emit px.rodata'
printf '%s\n' "$explicit
link s.swizzle_argb_rgba_row as image
emit image.text
emit image.rodata" | "$sapphire" build -t sysv_x64 -I . --link-report "$tmp/plan" /dev/stdin -o "$tmp/linked"
if grep -q 'status=planned' "$tmp/plan"; then
    echo "unexpected planned region in explicit simd_ops link" >&2
    exit 1
fi

# An unused import must leave an unrelated image unchanged, even without pruning.
unrelated='region text
unrelated:
    ret
end
link unrelated as image
emit image.text
emit image.rodata'
compare_images "$unrelated" "import \"simd_ops.hydro\" as s
$unrelated"
