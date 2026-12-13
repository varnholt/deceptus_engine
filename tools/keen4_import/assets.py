"""Export the Commander Keen 4 graphics.

Usage::

    python tools/keen4_import/assets.py --source ../keen/DOSBOX_KEEN4.ZIP

The exporter reads ``EGAGRAPH.CK4`` (via the tables in ``KEEN4E.EXE``) and
writes every graphics chunk as PNG:

- ``sprites/sprite-NNN.png``: the 397 masked sprites, with a transparent
  background and the original game offsets in ``sprites.json``
- ``pictures/picture-NNN.png``: the 115 full screen pictures
- ``pictures/masked-picture-NNN.png``: the 3 masked pictures
- ``tiles/keen4-tile8.png``, ``tiles/keen4-tile8-masked.png``: the 8x8 tiles

Graphics are kept at their native 8x8 granularity; the level tilesets are the
only assets scaled to the engine's 24px grid (see ``extract.py``).
"""

from __future__ import annotations

import argparse
import json
from pathlib import Path

from PIL import Image

from keen4 import EgaGraph

try:
    from .extract import decode_planar, load_source
except ImportError:  # executed as a script
    from extract import decode_planar, load_source


SPRITE_SCALE = 2
TILE8_COLUMNS = 13
TILE8_COUNT = 104
TILE8M_COUNT = 20


def save(image: Image.Image, path: Path) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    image.save(path)


def export_sprites(graph: EgaGraph, output: Path) -> list[dict]:
    """Write one PNG per sprite plus the manifest the engine reads.

    Sprite chunks are masked: five bit planes, the first one marks the pixels
    that belong to the background. The art is pixel doubled so it keeps its
    proportions on the engine's 24px tile grid.
    """
    entries = []
    for index, (info, data) in enumerate(graph.sprites()):
        image = decode_planar(data, info.width, info.height, True)
        image = image.resize((info.width * SPRITE_SCALE, info.height * SPRITE_SCALE), Image.NEAREST)

        name = f"sprite-{index:03d}.png"
        save(image, output / "sprites" / name)
        entries.append(
            {
                "index": index,
                "file": name,
                "width": info.width,
                "height": info.height,
                "x_offset": info.x_offset,
                "y_offset": info.y_offset,
                "clip": [info.clip_left, info.clip_top, info.clip_right, info.clip_bottom],
                "shifts": info.shifts,
            }
        )

    (output / "sprites" / "sprites.json").write_text(
        json.dumps({"scale": SPRITE_SCALE, "sprites": entries}, indent=2) + "\n",
        encoding="utf-8",
    )
    return entries


def export_pictures(graph: EgaGraph, output: Path) -> int:
    written = 0
    for index, ((width, height), data) in enumerate(graph.pictures()):
        if not data:
            continue
        save(decode_planar(data, width * 8, height, False), output / "pictures" / f"picture-{index:03d}.png")
        written += 1

    for index, ((width, height), data) in enumerate(graph.masked_pictures()):
        if not data:
            continue
        save(
            decode_planar(data, width * 8, height, True),
            output / "pictures" / f"masked-picture-{index:03d}.png",
        )
        written += 1

    return written


def build_tile_sheet(data: bytes, count: int, masked: bool) -> Image.Image:
    columns = TILE8_COLUMNS
    rows = (count + columns - 1) // columns
    sheet = Image.new("RGBA", (columns * 8, rows * 8))
    for index in range(count):
        tile = data[index * (40 if masked else 32) : (index + 1) * (40 if masked else 32)]
        sheet.paste(decode_planar(tile, 8, 8, masked), ((index % columns) * 8, (index // columns) * 8))
    return sheet


def export_tiles(graph: EgaGraph, output: Path) -> None:
    save(build_tile_sheet(graph.tile8(), TILE8_COUNT, False), output / "tiles" / "keen4-tile8.png")
    save(build_tile_sheet(graph.tile8_masked(), TILE8M_COUNT, True), output / "tiles" / "keen4-tile8-masked.png")


def export(source: Path, output: Path) -> None:
    executable, egagraph, _ = load_source(source)
    graph = EgaGraph(executable, egagraph)

    sprites = export_sprites(graph, output)
    pictures = export_pictures(graph, output)
    export_tiles(graph, output)

    print(f"exported {len(sprites)} sprites, {pictures} pictures and 2 tile sheets to {output}")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=Path("../keen/DOSBOX_KEEN4.ZIP"), help="Keen 4 directory or DOSBox zip")
    parser.add_argument("--output", type=Path, default=Path("data/keen4"), help="output directory")
    args = parser.parse_args()
    export(args.source, args.output)


if __name__ == "__main__":
    main()
