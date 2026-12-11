"""Export Commander Keen 4 assets for the Deceptus Engine.

Usage::

    python tools/keen4_import/extract.py --source ../keen/DOSBOX_KEEN4.ZIP

The importer reads the original DOS data, converts each 16x16 Keen tile to the
engine's 24px grid, and writes Tiled maps with a background layer, a solid
``level`` layer and an empty ``atmosphere`` layer. Pre-built collision meshes
are written next to each level so the engine does not have to derive them from
a tileset at runtime, together with the checksum that keeps the development
build from deleting them as stale.

Only the Galaxy levels are imported; the world map (map 0) is skipped.
"""

from __future__ import annotations

import argparse
import json
import re
import struct
import zipfile
from pathlib import Path

from PIL import Image

from keen4 import (
    MASKED_TILE_COUNT,
    TILE_SIZE,
    UNMASKED_TILE_COUNT,
    EgaGraph,
    GameMaps,
    KeenMap,
    read_local_data,
)

try:
    from .lzexe import decompress
except ImportError:  # executed as a script
    from lzexe import decompress


ENGINE_TILE_SIZE = 24
BACKGROUND_COLUMNS = 48
FOREGROUND_COLUMNS = 54
BACKGROUND_FIRST_GID = 1
FOREGROUND_FIRST_GID = BACKGROUND_FIRST_GID + UNMASKED_TILE_COUNT
MASKED_TILEINFO_OFFSET = 0x27630 + 402

# Border Village opens with Keen dropping in at the top left, before the
# generated spawn finder would place him on a rooftop
START_OVERRIDES = {1: (4, 3)}

EGA_PALETTE = [
    (0, 0, 0),
    (0, 0, 170),
    (0, 170, 0),
    (0, 170, 170),
    (170, 0, 0),
    (170, 0, 170),
    (170, 85, 0),
    (170, 170, 170),
    (85, 85, 85),
    (85, 85, 255),
    (85, 255, 85),
    (85, 255, 255),
    (255, 85, 85),
    (255, 85, 255),
    (255, 255, 85),
    (255, 255, 255),
]


def decode_planar(data: bytes, width: int, height: int, masked: bool) -> Image.Image:
    """Decode id's graphic-planar EGA data into an RGBA image."""
    plane_size = width * height // 8
    bytes_per_row = width // 8
    plane_count = 5 if masked else 4

    image = Image.new("RGBA", (width, height))
    pixels = image.load()

    for y in range(height):
        for x in range(width):
            byte_index = y * bytes_per_row + (x >> 3)
            bit = 7 - (x & 7)

            colour_index = 0
            for plane in range(4):
                if (data[plane * plane_size + byte_index] >> bit) & 1:
                    colour_index |= 1 << plane

            transparent = masked and plane_count == 5 and ((data[4 * plane_size + byte_index] >> bit) & 1)
            red, green, blue = EGA_PALETTE[colour_index]
            pixels[x, y] = (red, green, blue, 0 if transparent else 255)

    return image


def build_sheet(tiles: list[bytes], masked: bool, columns: int) -> Image.Image:
    rows = (len(tiles) + columns - 1) // columns
    sheet = Image.new("RGBA", (columns * TILE_SIZE, rows * TILE_SIZE))
    for index, data in enumerate(tiles):
        sheet.paste(decode_planar(data, TILE_SIZE, TILE_SIZE, masked), ((index % columns) * TILE_SIZE, (index // columns) * TILE_SIZE))
    return sheet.resize((sheet.width * ENGINE_TILE_SIZE // TILE_SIZE, sheet.height * ENGINE_TILE_SIZE // TILE_SIZE), Image.NEAREST)


class TileInfo:
    """The masked tile collision planes from the game executable."""

    def __init__(self, data: bytes) -> None:
        unmasked_size = 2 * UNMASKED_TILE_COUNT
        self.top = unmasked_size
        self.right = self.top + MASKED_TILE_COUNT
        self.bottom = self.right + MASKED_TILE_COUNT
        self.left = self.bottom + MASKED_TILE_COUNT
        self.properties = self.left + MASKED_TILE_COUNT + MASKED_TILE_COUNT
        self._data = data

    def is_solid(self, tile_index: int) -> bool:
        left = self._data[self.left + tile_index] == 1
        right = self._data[self.right + tile_index] == 1
        top = self._data[self.top + tile_index] != 0
        bottom = self._data[self.bottom + tile_index] != 0
        return left and right and (top or bottom)

    def is_deadly(self, tile_index: int) -> bool:
        # the lower seven bits carry the misc property, the high bit only
        # controls whether the tile is drawn in front of sprites
        return (self._data[self.properties + tile_index] & 0x7F) == 1

    def is_one_way(self, tile_index: int) -> bool:
        # a solid top with an open bottom is Keen's jump-through floor
        return (
            not self.is_solid(tile_index)
            and self._data[self.top + tile_index] != 0
            and self._data[self.bottom + tile_index] == 0
        )


def slugify(name: str) -> str:
    slug = re.sub(r"[^a-z0-9]+", "-", name.lower()).strip("-")
    return slug or "level"


def write_tileset(path: Path, name: str, image_source: str, tile_count: int, columns: int) -> None:
    path.write_text(
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        f"<tileset version=\"1.10\" tiledversion=\"1.10.2\" name=\"{name}\" "
        f"tilewidth=\"{ENGINE_TILE_SIZE}\" tileheight=\"{ENGINE_TILE_SIZE}\" "
        f"tilecount=\"{tile_count}\" columns=\"{columns}\">\n"
        f" <image source=\"{image_source}\" width=\"{columns * ENGINE_TILE_SIZE}\" "
        f"height=\"{(tile_count + columns - 1) // columns * ENGINE_TILE_SIZE}\"/>\n"
        "</tileset>\n",
        encoding="utf-8",
    )


def write_map(path: Path, keen_map: KeenMap, tile_info: TileInfo) -> None:
    width = keen_map.width
    height = keen_map.height

    background = [
        str(tile + BACKGROUND_FIRST_GID) for tile in keen_map.background
    ]
    foreground = [
        str(0 if tile == 0 else FOREGROUND_FIRST_GID + tile - 1) for tile in keen_map.foreground
    ]
    atmosphere = ["0"] * (width * height)
    deadly = [
        str(0 if tile == 0 or not tile_info.is_deadly(tile - 1) else FOREGROUND_FIRST_GID + tile - 1)
        for tile in keen_map.foreground
    ]
    one_way = [
        str(0 if tile == 0 or not tile_info.is_one_way(tile - 1) else FOREGROUND_FIRST_GID + tile - 1)
        for tile in keen_map.foreground
    ]

    def rows(values: list[str]) -> str:
        return ",\n".join(",".join(values[y * width : (y + 1) * width]) for y in range(height))

    path.write_text(
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<map version=\"1.10\" tiledversion=\"1.10.2\" orientation=\"orthogonal\" "
        f"renderorder=\"right-down\" width=\"{width}\" height=\"{height}\" "
        f"tilewidth=\"{ENGINE_TILE_SIZE}\" tileheight=\"{ENGINE_TILE_SIZE}\" "
        "infinite=\"0\" nextlayerid=\"6\" nextobjectid=\"1\">\n"
        " <tileset firstgid=\"1\" source=\"keen4-background.tsx\"/>\n"
        f" <tileset firstgid=\"{FOREGROUND_FIRST_GID}\" source=\"keen4-foreground.tsx\"/>\n"
        " <layer id=\"1\" name=\"bg\" width=\"" + str(width) + "\" height=\"" + str(height) + "\">\n"
        "  <properties>\n"
        "   <property name=\"z\" type=\"int\" value=\"3\"/>\n"
        "  </properties>\n"
        "  <data encoding=\"csv\">\n"
        + rows(background)
        + "\n  </data>\n"
        " </layer>\n"
        " <layer id=\"2\" name=\"level\" width=\"" + str(width) + "\" height=\"" + str(height) + "\">\n"
        "  <properties>\n"
        "   <property name=\"z\" type=\"int\" value=\"24\"/>\n"
        "  </properties>\n"
        "  <data encoding=\"csv\">\n"
        + rows(foreground)
        + "\n  </data>\n"
        " </layer>\n"
        " <layer id=\"4\" name=\"level_deadly\" width=\"" + str(width) + "\" height=\"" + str(height) + "\" visible=\"0\">\n"
        "  <properties>\n"
        "   <property name=\"z\" type=\"int\" value=\"25\"/>\n"
        "  </properties>\n"
        "  <data encoding=\"csv\">\n"
        + rows(deadly)
        + "\n  </data>\n"
        " </layer>\n"
        " <layer id=\"5\" name=\"level_solid_onesided\" width=\"" + str(width) + "\" height=\"" + str(height) + "\" visible=\"0\">\n"
        "  <properties>\n"
        "   <property name=\"z\" type=\"int\" value=\"26\"/>\n"
        "  </properties>\n"
        "  <data encoding=\"csv\">\n"
        + rows(one_way)
        + "\n  </data>\n"
        " </layer>\n"
        " <layer id=\"3\" name=\"atmosphere\" width=\"" + str(width) + "\" height=\"" + str(height) + "\" visible=\"0\">\n"
        "  <data encoding=\"csv\">\n"
        + rows(atmosphere)
        + "\n  </data>\n"
        " </layer>\n"
        "</map>\n",
        encoding="utf-8",
    )


def write_collision_mesh(path: Path, keen_map: KeenMap, collides) -> None:
    """Write tile runs as flat quads for the engine's chain bodies."""
    vertices: list[tuple[int, int]] = []
    faces: list[list[int]] = []

    def is_part(x: int, y: int) -> bool:
        tile = keen_map.foreground[y * keen_map.width + x]
        return tile != 0 and collides(tile - 1)

    for y in range(keen_map.height):
        x = 0
        while x < keen_map.width:
            if not is_part(x, y):
                x += 1
                continue
            run_end = x + 1
            while run_end < keen_map.width and is_part(run_end, y):
                run_end += 1

            left = x * ENGINE_TILE_SIZE
            right = run_end * ENGINE_TILE_SIZE
            top = y * ENGINE_TILE_SIZE
            bottom = (y + 1) * ENGINE_TILE_SIZE
            base = len(vertices) + 1
            vertices.extend([(left, top), (left, bottom), (right, bottom), (right, top)])
            faces.append([base, base + 1, base + 2, base + 3, base])
            x = run_end

    lines = [f"v {x} {y} 0" for x, y in vertices]
    lines.extend("f " + " ".join(str(index) for index in face) for face in faces)
    path.write_text("\n".join(lines) + "\n", encoding="ascii")


def start_position(keen_map: KeenMap, solid_tiles: set[int]) -> tuple[int, int]:
    """Pick a safe spawn: two tiles above the first reachable floor."""
    def is_solid(x: int, y: int) -> bool:
        tile = keen_map.foreground[y * keen_map.width + x]
        return tile != 0 and (tile - 1) in solid_tiles

    for y in range(4, keen_map.height - 3):
        for x in range(keen_map.width):
            if is_solid(x, y) and not is_solid(x, y - 1) and not is_solid(x, y - 2):
                return min(max(x + 1, 1), keen_map.width - 2), y - 2
    return keen_map.width // 2, keen_map.height // 2


def load_source(source: Path) -> tuple[bytes, bytes, bytes]:
    if source.is_dir():
        return read_local_data(source)

    with zipfile.ZipFile(source) as archive:
        executable = decompress(archive.read("KEEN4E.EXE"))
        return executable, archive.read("EGAGRAPH.CK4"), archive.read("GAMEMAPS.CK4")


def export(source: Path, output: Path) -> list[Path]:
    executable, egagraph, gamemaps = load_source(source)
    graph = EgaGraph(executable, egagraph)
    maps = GameMaps(executable, gamemaps)
    tile_info = TileInfo(executable[MASKED_TILEINFO_OFFSET : MASKED_TILEINFO_OFFSET + 2 * UNMASKED_TILE_COUNT + 7 * MASKED_TILE_COUNT])

    tilesets = output / "tilesets"
    tilesets.mkdir(parents=True, exist_ok=True)

    background_sheet = build_sheet(graph.tiles16(), False, BACKGROUND_COLUMNS)
    foreground_sheet = build_sheet(graph.tiles16_masked(), True, FOREGROUND_COLUMNS)
    background_sheet.save(tilesets / "keen4-background.png")
    foreground_sheet.save(tilesets / "keen4-foreground.png")

    solid_tiles = {index for index in range(MASKED_TILE_COUNT) if tile_info.is_solid(index)}

    generated: list[Path] = []
    for map_index in maps.available_indices():
        if map_index == 0:
            continue  # world map

        keen_map = maps.load(map_index)
        directory = output / "levels" / f"{map_index:02d}-{slugify(keen_map.name)}"
        directory.mkdir(parents=True, exist_ok=True)

        write_tileset(directory / "keen4-background.tsx", "keen4-background", f"../../tilesets/keen4-background.png", UNMASKED_TILE_COUNT, BACKGROUND_COLUMNS)
        write_tileset(directory / "keen4-foreground.tsx", "keen4-foreground", f"../../tilesets/keen4-foreground.png", MASKED_TILE_COUNT, FOREGROUND_COLUMNS)
        write_map(directory / "level.tmx", keen_map, tile_info)
        write_checksum(directory / "level.tmx")
        write_collision_mesh(directory / "layer_level_solid.obj", keen_map, lambda tile: tile in solid_tiles)
        write_collision_mesh(directory / "layer_level_deadly_solid.obj", keen_map, tile_info.is_deadly)
        write_collision_mesh(
            directory / "layer_level_solid_onesided_solid_onesided.obj", keen_map, tile_info.is_one_way
        )

        start_x, start_y = START_OVERRIDES.get(map_index, start_position(keen_map, solid_tiles))
        (directory / "level.json").write_text(
            json.dumps(
                {
                    "filename": (directory / "level.tmx").as_posix(),
                    "startposition": [start_x, start_y],
                    "pogo": True,
                },
                indent=2,
            )
            + "\n",
            encoding="utf-8",
        )
        generated.append(directory / "level.json")

    return generated


def write_checksum(tmx_path: Path) -> None:
    """Write the engine's cache checksum so it keeps the pre-built collision meshes.

    The engine sums the little-endian 32-bit words of the tmx and stores the
    result next to it. Without a matching crc the development build treats the
    meshes as stale and deletes them.
    """
    data = tmx_path.read_bytes()
    checksum = 0
    for offset in range(0, len(data) // 4 * 4, 4):
        checksum = (checksum + struct.unpack_from("<I", data, offset)[0]) & 0xFFFFFFFF
    Path(str(tmx_path) + ".crc").write_bytes(struct.pack("<I", checksum))


def add_to_level_list(level_files: list[Path], levels_config: Path) -> None:
    entries = [{"levelname": path.as_posix()} for path in level_files]
    existing = json.loads(levels_config.read_text(encoding="utf-8")) if levels_config.exists() else []

    known = {entry["levelname"] for entry in existing}
    existing.extend(entry for entry in entries if entry["levelname"] not in known)
    levels_config.write_text(json.dumps(existing, indent=3) + "\n", encoding="utf-8")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=Path("../keen/DOSBOX_KEEN4.ZIP"), help="Keen 4 directory or DOSBox zip")
    parser.add_argument("--output", type=Path, default=Path("data/keen4"), help="output directory")
    parser.add_argument("--no-level-list", action="store_true", help="do not touch data/config/levels.json")
    args = parser.parse_args()

    generated = export(args.source, args.output)
    if not args.no_level_list:
        add_to_level_list(generated, Path("data/config/levels.json"))

    print(f"exported {len(generated)} levels to {args.output}")


if __name__ == "__main__":
    main()
