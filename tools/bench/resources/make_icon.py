"""Draws the tool's application icon, the game's skull with an amber cog, into applicationicon.ico.

The skull is the game's own icon, data/game/deceptus.ico, whose largest image is pixel art on an
18 pixel grid. It is read back onto that grid, the cog is set on its lower right as a badge, and
every size of the icon is scaled from that one picture with hard pixel edges, so it stays pixel art
like the game's icon. Sizes that are no multiple of 18 get a few rows one pixel thicker.

    python make_icon.py                 writes applicationicon.ico and applicationiconpng.h next to this script
    python make_icon.py --preview p.png also writes a sheet of every size, enlarged, to check by eye

Needs Pillow.
"""

import argparse
import io
from pathlib import Path

from PIL import Image

GAME_ICON = Path(__file__).resolve().parents[3] / "data" / "game" / "deceptus.ico"

# the game icon's largest image is drawn on this grid
ART_GRID = 18

ICON_SIZES = (16, 20, 24, 32, 40, 48, 64, 256)

# bytes per line of the png header, which the formatter is told to leave as written
HEADER_BYTES_PER_LINE = 16

# the skull's own outline colour, so the cog sits in the same drawing
OUTLINE = (36, 31, 43, 255)
AMBER = (232, 163, 58, 255)
AMBER_LIGHT = (250, 205, 120, 255)
AMBER_DARK = (176, 108, 34, 255)

# the cog, a cell per character: six teeth around a ring with a hole
COG = (
    "...###...",
    ".#.###.#.",
    "..#####..",
    "###...###",
    "###...###",
    "###...###",
    "..#####..",
    ".#.###.#.",
    "...###...",
)

# the cog's outline needs one free cell beyond the pattern at the right and bottom edges
COG_MARGIN = 1


def read_skull():
    """The game icon's largest image, read back onto its pixel grid by sampling the middle of every cell."""
    icon = Image.open(GAME_ICON)
    icon.size = max(icon.info["sizes"])
    large = icon.convert("RGBA")
    cell = large.width / ART_GRID

    skull = Image.new("RGBA", (ART_GRID, ART_GRID))
    for y in range(ART_GRID):
        for x in range(ART_GRID):
            skull.putpixel((x, y), large.getpixel((int((x + 0.5) * cell), int((y + 0.5) * cell))))
    return skull


def cog_cells():
    return {(x, y) for y, row in enumerate(COG) for x, character in enumerate(row) if character == "#"}


def cog_colour(cells, x, y):
    """Lit from the upper left like the skull: light where the cog has no cell above or left of it, dark below or right."""
    if ((x - 1, y) not in cells) or ((x, y - 1) not in cells):
        return AMBER_LIGHT
    if ((x + 1, y) not in cells) or ((x, y + 1) not in cells):
        return AMBER_DARK
    return AMBER


def draw_art():
    """The icon on its pixel grid: the skull with the outlined cog in its lower right corner."""
    art = read_skull()
    cells = cog_cells()
    size = len(COG)
    left = ART_GRID - size - COG_MARGIN
    top = ART_GRID - size - COG_MARGIN

    for y in range(-1, size + 1):
        for x in range(-1, size + 1):
            is_beside_cog = any((x + step_x, y + step_y) in cells for step_x, step_y in ((1, 0), (-1, 0), (0, 1), (0, -1)))
            if ((x, y) not in cells) and is_beside_cog:
                art.putpixel((left + x, top + y), OUTLINE)

    for x, y in cells:
        art.putpixel((left + x, top + y), cog_colour(cells, x, y))

    return art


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

    art = draw_art()
    images = [art.resize((size, size), Image.NEAREST) for size in ICON_SIZES]
    largest = images[-1]
    largest.save(arguments.output, format="ICO", sizes=[(size, size) for size in ICON_SIZES], append_images=images[:-1])
    write_png_header(largest, arguments.header)

    if arguments.preview:
        write_preview(images, arguments.preview)


if __name__ == "__main__":
    main()
