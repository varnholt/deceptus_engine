"""Draws the tool's application icon, a dark W on an amber rounded square, into applicationicon.ico.

Every size of the icon is drawn on its own instead of scaling one large picture down: at 16 and
24 pixels a scaled W blurs into a smudge. The small sizes use thicker strokes, a smaller corner
radius and stroke edges snapped to whole pixels, so their vertical edges and flat ends stay sharp.
Each size is drawn at a multiple of its size and box-filtered down, which keeps the diagonals smooth.

    python make_icon.py                 writes applicationicon.ico and applicationiconpng.h next to this script
    python make_icon.py --preview p.png also writes a sheet of every size, enlarged, to check by eye

Needs Pillow.
"""

import argparse
import io
from pathlib import Path

from PIL import Image, ImageDraw

AMBER = (232, 163, 58, 255)
DARK = (30, 34, 40, 255)

ICON_SIZES = (16, 20, 24, 32, 40, 48, 64, 256)

# drawn this many times larger, then averaged down: smooth diagonals without blurring snapped edges
SUPERSAMPLING = 16

# bytes per line of the png header, which the formatter is told to leave as written
HEADER_BYTES_PER_LINE = 16

# up to this size the stroke edges are snapped to whole pixels; above it the drawing is fine enough
LARGEST_SNAPPED_SIZE = 48


def stroke_width(size):
    """The horizontal thickness of the W's strokes in pixels: relatively thicker the smaller the icon."""
    if size <= 16:
        return 2.0
    if size <= 24:
        return 3.0
    if size <= LARGEST_SNAPPED_SIZE:
        return round(size * 0.115)
    return size * 0.105


def corner_radius(size):
    """A large radius eats the corners of a small icon, so it shrinks relative to the size."""
    if size <= 24:
        return size * 0.17
    return size * 0.22


def side_margin(size):
    """The space beside the W: a small icon needs a wider W, or its strokes run together."""
    if size <= 16:
        return size * 0.09
    if size <= 24:
        return size * 0.12
    return size * 0.16


def middle_drop(size):
    """How far the W's middle peak sits below its outer tops, as a part of the W's height; a high
    peak keeps the two inner valleys apart at small sizes."""
    if size <= 24:
        return 0.2
    return 0.32


def snap(value, width, size):
    """Moves a stroke centre so both edges of a stroke of this width fall on whole pixels."""
    if size > LARGEST_SNAPPED_SIZE:
        return value
    offset = (width / 2.0) % 1.0
    return round(value - offset) + offset


def w_strokes(size):
    """The four strokes of the W as (top x, top y, bottom x, bottom y) centre lines, in pixels."""
    width = stroke_width(size)
    top = round(size * 0.27)
    bottom = round(size * 0.73)
    middle_top = top + round((bottom - top) * middle_drop(size))

    left = side_margin(size) + width / 2.0
    right = size - left
    xs = [snap(left + (right - left) * index / 4.0, width, size) for index in range(5)]
    # mirror the right half so the snapping keeps the W symmetric
    xs[3] = size - xs[1]
    xs[4] = size - xs[0]
    xs[2] = size / 2.0

    return [
        (xs[0], top, xs[1], bottom),
        (xs[2], middle_top, xs[1], bottom),
        (xs[2], middle_top, xs[3], bottom),
        (xs[4], top, xs[3], bottom),
    ], width


def draw_icon(size):
    scale = SUPERSAMPLING
    image = Image.new("RGBA", (size * scale, size * scale), (0, 0, 0, 0))
    draw = ImageDraw.Draw(image)

    draw.rounded_rectangle([0, 0, size * scale - 1, size * scale - 1], radius=corner_radius(size) * scale, fill=AMBER)

    # each stroke is a parallelogram with horizontal ends, so the tops and the bottoms of the v
    # shapes are flat and line up with the pixel rows
    strokes, width = w_strokes(size)
    for top_x, top_y, bottom_x, bottom_y in strokes:
        half = width / 2.0
        polygon = [
            ((top_x - half) * scale, top_y * scale),
            ((top_x + half) * scale, top_y * scale),
            ((bottom_x + half) * scale, bottom_y * scale),
            ((bottom_x - half) * scale, bottom_y * scale),
        ]
        draw.polygon(polygon, fill=DARK)

    return image.reduce(scale)


def write_preview(images, path):
    """Every size enlarged with hard pixels, next to the size it is shown at."""
    cell = 256
    gap = 16
    width = (cell + gap) * len(images) + gap
    height = cell * 2 + 3 * gap
    sheet = Image.new("RGBA", (width, height), (245, 245, 245, 255))
    x = gap
    for image in images:
        zoom = cell // image.width
        enlarged = image.resize((image.width * zoom, image.height * zoom), Image.NEAREST)
        sheet.alpha_composite(enlarged, (x, gap))
        sheet.alpha_composite(image, (x, cell + 2 * gap))
        x += cell + gap
    sheet.save(path)


def write_png_header(image, path):
    """The largest size as png bytes in a c++ header: linux and macos have no icon resources, so the
    window code hands this picture to sfml, and the executable stays a single file."""
    buffer = io.BytesIO()
    image.save(buffer, format="PNG", optimize=True)
    data = buffer.getvalue()

    lines = []
    for start in range(0, len(data), HEADER_BYTES_PER_LINE):
        chunk = data[start : start + HEADER_BYTES_PER_LINE]
        lines.append("   " + ", ".join(f"0x{byte:02x}" for byte in chunk) + ",")

    text = (
        "#pragma once\n"
        "\n"
        "// written by make_icon.py from the same drawing as applicationicon.ico; do not edit\n"
        "\n"
        "#include <array>\n"
        "#include <cstdint>\n"
        "\n"
        "// clang-format off\n"
        f"inline constexpr std::array<std::uint8_t, {len(data)}> application_icon_png{{\n" + "\n".join(lines) + "\n};\n"
        "// clang-format on\n"
    )
    path.write_text(text, encoding="utf-8", newline="\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--output", type=Path, default=Path(__file__).with_name("applicationicon.ico"))
    parser.add_argument("--header", type=Path, default=Path(__file__).with_name("applicationiconpng.h"))
    parser.add_argument("--preview", type=Path, help="also writes a preview sheet of every size")
    arguments = parser.parse_args()

    images = [draw_icon(size) for size in ICON_SIZES]
    largest = images[-1]
    largest.save(arguments.output, format="ICO", sizes=[(size, size) for size in ICON_SIZES], append_images=images[:-1])
    write_png_header(largest, arguments.header)

    if arguments.preview:
        write_preview(images, arguments.preview)


if __name__ == "__main__":
    main()
