"""Build Keen's player animation set for the Deceptus Engine.

Usage::

    python tools/keen4_import/player.py

The engine draws the player from ``data/sprites/player.png`` with one horizontal
strip per animation. This generator keeps the engine's animation names, frame
sizes and origins (so movement, hitboxes and weapon anchors stay untouched) and
replaces the drawn character with the matching Keen 4 frames from
``data/keen4/sprites``.

The result is ``data/keen4/sprites/player_keen.png`` plus
``data/keen4/sprites/animations-keen.json``, which a level opts into with
``"player_animations"`` in its ``level.json``.
"""

from __future__ import annotations

import json
from pathlib import Path

from PIL import Image

SPRITE_SCALE = 1.5
SPRITE_DIRECTORY = Path("data/keen4/sprites")
ANIMATIONS = Path("data/sprites/animations.json")
OUTPUT_IMAGE = SPRITE_DIRECTORY / "player_keen.png"
OUTPUT_JSON = SPRITE_DIRECTORY / "animations-keen.json"

# animations that draw something other than the player body keep the engine art
KEEP_DEFAULT = ("player_jump_dust", "player_wallslide_dust", "player_water_splash")

STAND = [6]
BLINK = [6, 9, 14, 17]
RUN = [7, 10, 8, 11, 12, 13]
STOP = [14]
CROUCH = [34]
JUMP_INIT = [28]
JUMP_UP = [29, 30]
JUMP_MIDAIR = [31, 32, 33]
FALL = [31, 33]
LAND = [34, 35]
DEATH = [56, 57]
SHOOT = [43, 48]
SHOOT_AIR = [70, 71]
POLE = [74]
WALLSLIDE = [36]
WALL_JUMP = [27]


def keen_frames(name: str) -> list[int]:
    """Return the Keen 4 sprite indices that stand in for one engine animation."""
    if "idle_to_run" in name:
        return [7, 8]
    if "idle_blink" in name:
        return BLINK
    if "idle" in name:
        return STAND
    if "bend_down" in name:
        return CROUCH
    if "death" in name:
        return DEATH
    if "jump_attack" in name:
        return SHOOT_AIR
    if "jump_init" in name:
        return JUMP_INIT
    if "jump_landing" in name:
        return LAND
    if "jump_down" in name:
        return FALL
    if "jump_up" in name:
        return JUMP_UP
    if "jump_midair" in name or "double_jump" in name:
        return JUMP_MIDAIR
    if "attack_sword" in name:
        return SHOOT
    if "rope_hang" in name:
        return POLE
    if "wall_jump" in name:
        return WALL_JUMP
    if "wallslide_impact" in name:
        return LAND
    if "wallslide" in name:
        return WALLSLIDE
    if "swim" in name:
        return JUMP_MIDAIR
    if "dash" in name:
        return WALLSLIDE
    if "appear" in name:
        return JUMP_MIDAIR
    if "runstop" in name:
        return STOP
    if "run" in name:
        return RUN
    return STAND


def crop_to_art(sprite: Image.Image) -> Image.Image:
    """Cut a Keen frame down to its visible pixels so it can be aligned by feet."""
    bounds = sprite.getbbox()
    return sprite.crop(bounds) if bounds else sprite


def place(canvas: Image.Image, art: Image.Image, origin: list[float]) -> None:
    """Paste one Keen frame with its feet on the origin and its body centered."""
    art = art.resize(
        (round(art.width * SPRITE_SCALE), round(art.height * SPRITE_SCALE)),
        Image.NEAREST,
    )
    x = round(origin[0] - art.width / 2)
    y = round(origin[1] - art.height)
    canvas.alpha_composite(art, (x, y))


def build_animations(settings: dict, sprites: dict[int, Image.Image]) -> tuple[dict, Image.Image]:
    frames_meta = {}
    strips: list[tuple[str, list[Image.Image]]] = []

    for name, entry in sorted(settings.items()):
        if name.startswith(KEEP_DEFAULT):
            frames_meta[name] = entry
            continue

        width, height = entry["frame_size"]
        origin = entry["origin"]
        choices = keen_frames(name)

        images = []
        for index in range(entry["sprite_count"]):
            sprite_index = choices[index % len(choices)]
            frame = Image.new("RGBA", (width, height), (0, 0, 0, 0))
            place(frame, sprites[sprite_index], origin)
            images.append(frame)

        strips.append((name, images))
        frames_meta[name] = {**entry, "frame_offset": [0, 0], "texture": OUTPUT_IMAGE.as_posix()}

    sheet_height = sum(images[0].height for _, images in strips)
    sheet_width = max(max(image.width for image in images) for _, images in strips)
    sheet = Image.new("RGBA", (sheet_width, sheet_height), (0, 0, 0, 0))

    y = 0
    for name, images in strips:
        for x_index, image in enumerate(images):
            sheet.alpha_composite(image, (x_index * image.width, y))
        frames_meta[name]["frame_offset"] = [0, y]
        y += images[0].height

    return frames_meta, sheet


def main() -> None:
    settings = json.loads(ANIMATIONS.read_text(encoding="utf-8"))
    sprites = {
        index: crop_to_art(Image.open(SPRITE_DIRECTORY / f"sprite-{index:03d}.png").convert("RGBA"))
        for index in range(96)
    }

    frames_meta, sheet = build_animations(settings, sprites)

    OUTPUT_IMAGE.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(OUTPUT_IMAGE)
    OUTPUT_JSON.write_text(json.dumps(frames_meta, indent=3) + "\n", encoding="utf-8")
    print(f"wrote {OUTPUT_IMAGE} ({sheet.width}x{sheet.height}) and {OUTPUT_JSON}")


if __name__ == "__main__":
    main()
