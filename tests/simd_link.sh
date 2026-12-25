#!/bin/sh
set -eu
sapphire=$1
tmp=$(mktemp -d)
trap 'rm -f "$tmp/plain" "$tmp/linked"; rmdir "$tmp"' EXIT

for target in sysv_x64 aapcs64; do
    for root in swizzle_argb_rgba_row swizzle_argb_rgba_rect fill_u32_rect; do
        "$sapphire" check -t "$target" -I . --failures-only /dev/stdin <<EOF
import "simd_ops.asm" as s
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

# Linking an already placed root must not emit any additional bytes.
explicit='import "simd_ops.asm" as s
import "std/arch/cpu.asm" as cpu
emit cpu.text
emit s.text
emit s.text_dispatch
emit s.text_avx2
emit s.rodata'
compare_images "$explicit" "$explicit
link s.swizzle_argb_rgba_row as image
emit image.text
emit image.rodata"

# An unused import must leave an unrelated image unchanged, even without pruning.
unrelated='region text
unrelated:
    ret
end
link unrelated as image
emit image.text
emit image.rodata'
compare_images "$unrelated" "import \"simd_ops.asm\" as s
$unrelated"
