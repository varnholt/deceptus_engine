"""Build the enemy sprite sheets for the Keen 4 Lua enemies.

Usage::

    python tools/keen4_import/enemies.py

Each enemy gets one sheet with a single row of frames. Every frame sits bottom
centered in a cell, so the Lua scripts only need the cell size and the frame
index to pick their animation frame.

The Keen 4 sprite chunks come from the reconstructed source
(``KEEN4/GFXE_CK4.H``). The exported sprite PNGs start 124 chunks before Keen's
first frame, so the sprite index is the chunk number minus 124.
"""

from __future__ import annotations

from pathlib import Path

from PIL import Image

# the exported sprite PNGs are pixel doubled, the engine's tiles are 32px
SPRITE_SCALE = 1.0
SPRITE_DIRECTORY = Path("data/keen4/sprites")
FIRST_SPRITE = 124

# walk cycles in draw order: right, then left
ENEMIES = {
    "slug": {
        "right": [315, 316],
        "left": [320, 321],
    },
    "lick": {
        "right": [469, 470, 471, 472],
        "left": [473, 474, 475, 476],
    },
    "bounder": {
        "right": [493, 494],
        "left": [491, 492],
    },
}


def load_sprite(chunk: int) -> Image.Image:
    """Load one scaled sprite cell."""
    path = SPRITE_DIRECTORY / f"sprite-{chunk - FIRST_SPRITE:03d}.png"
    sprite = Image.open(path).convert("RGBA")
    return sprite.resize((round(sprite.width * SPRITE_SCALE), round(sprite.height * SPRITE_SCALE)), Image.NEAREST)


def build_sheet(frames: list[Image.Image]) -> Image.Image:
    """Put all frames of one enemy into a single row of equal cells."""
    cell_width = max(frame.width for frame in frames)
    cell_height = max(frame.height for frame in frames)

    sheet = Image.new("RGBA", (cell_width * len(frames), cell_height), (0, 0, 0, 0))
    for index, frame in enumerate(frames):
        sheet.alpha_composite(frame, (index * cell_width + (cell_width - frame.width) // 2, cell_height - frame.height))

    return sheet


def main() -> None:
    for name, chunks in ENEMIES.items():
        frames = [load_sprite(chunk) for chunk in chunks["right"] + chunks["left"]]
        sheet = build_sheet(frames)
        path = SPRITE_DIRECTORY / f"enemy_keen_{name}.png"
        sheet.save(path)
        print(f"wrote {path} ({sheet.width}x{sheet.height}, cell {sheet.width // len(frames)}x{sheet.height})")


if __name__ == "__main__":
    main()
