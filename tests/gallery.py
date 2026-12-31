"""Check the rendered gallery, including chrome above the embedded viewport."""

import subprocess
import sys
from pathlib import Path


def render(style, page, width=1180, height=760, scale=65536, theme="light"):
    build = Path(sys.argv[1])
    output = build / f"gallery_{style}_{page}.ppm"
    cmd = [str(build / "jirachi_gallery"), "--catalog", sys.argv[2], "--fonts", sys.argv[3],
           "--css", f"fidelity/styles/{style}.css", "--specimen", page, "--theme", theme,
           "--width", str(width), "--height", str(height), "--scale-q16", str(scale),
           "--headless-ppm", str(output)]
    result = subprocess.run(cmd)
    if result.returncode:
        raise RuntimeError(f"{style} {page}: gallery exited {result.returncode}")
    frame = output.read_bytes()
    header = f"P6\n{width} {height}\n255\n".encode()
    if frame[:len(header)] != header or len(frame) != len(header) + width * height * 3:
        raise ValueError(f"{output}: incomplete PPM")
    pixels = frame[len(header):]
    # The first and last swatches must share a row below the 30pt title bar.
    first = pixels.find(bytes.fromhex("3689e6")) // (3 * width)
    last = pixels.find(bytes.fromhex("485a6c")) // (3 * width)
    if first != last or not 30 * scale <= first * 65536 < 60 * scale:
        raise ValueError(f"{output}: missing or misplaced selector (rows {first}, {last})")
    return pixels


def region(pixels, width, x, y, w, h, predicate):
    hits = 0
    for row in range(y, y + h):
        for col in range(x, x + w):
            i = 3 * (row * width + col)
            if predicate(pixels[i], pixels[i + 1], pixels[i + 2]):
                hits += 1
    return hits


for style in ("breeze", "luna"):
    files = render(style, "files")
    if style == "luna":
        if region(files, 1180, 1150, 4, 26, 24, lambda r, g, b: r > 170 and g < 120 and b < 100) < 100:
            raise ValueError("Missing red close button in the XP caption")
        if region(files, 1180, 210, 150, 98, 66, lambda r, g, b: r > 230 and 150 < g < 245 and b < 180) < 200:
            raise ValueError("Missing Explorer folder beside the task pane")
    else:
        if region(files, 1180, 196, 132, 24, 26, lambda r, g, b: r < 120 and g > 100 and b > 200) < 60:
            raise ValueError("Missing Dolphin folder below the details header")
        if region(files, 1180, 8, 70, 30, 35, lambda r, g, b: b < 130) < 12:
            raise ValueError("Dolphin toolbar symbol did not rasterize")
    render(style, "settings", scale=98304, theme="dark")
    narrow = render(style, "editor", width=480, height=520)
    y = 68 if style == "luna" else 76
    if region(narrow, 480, 100, y, 100, 14, lambda r, g, b: max(r, g, b) < 150) < 15:
        raise ValueError(f"{style}: wrapped motion toggle clipped by the preview")
