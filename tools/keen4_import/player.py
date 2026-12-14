"""Build Keen's player animation set for the Deceptus Engine.

Usage::

    python tools/keen4_import/player.py

The engine draws the player from a strip per animation. This generator keeps the
engine's animation names, frame sizes and origins (so movement, hitboxes and
weapon anchors stay untouched) and replaces the drawn character with Keen 4
frames from ``data/keen4/sprites``.

Keen's sprite numbers come from the reconstructed Keen 4 source
(``KEEN4/GFXE_CK4.H``). The exported sprite chunks start six chunks before the
first player frame, so Keen's chunk number minus 124 is the index used here.

The result is ``data/keen4/sprites/player_keen.png`` plus
``data/keen4/sprites/animations-keen.json``, which a level opts into with
``"player_animations"`` in its ``level.json``.
"""

from __future__ import annotations

import json
from pathlib import Path

from PIL import Image

# Keen's tiles are 16px and the engine's are 32px, so the art grows by 2.
# the exported sprite PNGs are already pixel doubled.
SPRITE_SCALE = 1.0

# the engine's own animation set is laid out on a 24px grid, the level art now
# uses 32px tiles, so frame sizes and origins grow by 32/24
ENGINE_GRID_SCALE = 4 / 3
SPRITE_DIRECTORY = Path("data/keen4/sprites")
ANIMATIONS = Path("data/sprites/animations.json")
OUTPUT_IMAGE = SPRITE_DIRECTORY / "player_keen.png"
OUTPUT_JSON = SPRITE_DIRECTORY / "animations-keen.json"

# chunks 124..129 belong to the paddle game and the demo plaque; Keen's own
# frames are 130..226, i.e. sprite indices 6..102
FIRST_SPRITE = 6
LAST_SPRITE = 190

# animations that draw something other than the player body keep the engine art
KEEP_DEFAULT = ("player_jump_dust", "player_wallslide_dust", "player_water_splash")

# the engine repeats its 4 pose run cycle three times at 55 ms per frame. Keen's walk
# cycle is the four poses once, at the speed of the original game
RUN_FRAME_DURATIONS_MS = [90, 90, 90, 90]

# the engine shows eleven frames for a hard landing. Keen only needs a short dip back
# into the walk, otherwise he stands still for over a second while he already moves
LANDING_FRAME_COUNT = 3
LANDING_FRAME_DURATIONS_MS = [40, 40, 40]

# Keen's shot pose is a single frame: the arm goes out. the flash next to the pose is the
# shot itself, which the engine draws as its own projectile, so it must not replace Keen.
# the engine's attack animations run for well over a second, which would hold him in the pose
SHOOT_FRAME_DURATIONS_MS = [70, 60]

# Keen climbs a pole with three poses and slides down it with four
POLE_CLIMB_FRAME_DURATIONS_MS = [110, 110, 110]
POLE_SLIDE_FRAME_DURATIONS_MS = [60, 60, 60, 60]

# shape groups from the reconstructed Keen 4 source (sprite index = chunk - 124)
STAND_R = [6]
STAND_L = [14]
RUN_R = [7, 8, 9, 10]
RUN_L = [15, 16, 17, 18]
JUMP_R = [11, 12, 13]
JUMP_L = [19, 20, 21]
LOOK_UP = [22]
WAIT_R = [23, 24, 25]
LOOK_DOWN = [36, 37]
DIE = [38, 39]
# the arm goes out and stays out; 50 and 45 are the shot star and belong to the projectile.
# the same frame twice keeps the engine's two frame attack cycle intact
SHOOT_R = [48, 48]
SHOOT_L = [43, 43]
AIR_SHOOT_R = [49, 49]
AIR_SHOOT_L = [44, 44]
SHOOT_UP = [47]
POLE_R = [56, 57, 58]
POLE_L = [63, 64, 65]
POLE_SLIDE = [59, 60, 61, 62]
HANG_R = [78]
HANG_L = [77]
CLIMB_R = [83, 84, 85, 86]
CLIMB_L = [79, 80, 81, 82]
POGO_R = [87, 88]
POGO_L = [89, 90]
SWIM = [185, 186]


def facing(name: str) -> str:
    """Return 'l' or 'r' for one engine animation name."""
    return "l" if name.endswith("_l") else "r"


def keen_frames(name: str) -> list[int]:
    """Return the Keen 4 sprite indices that stand in for one engine animation."""
    direction = facing(name)

    def pick(right: list[int], left: list[int]) -> list[int]:
        return right if direction == "r" else left

    # the pole and look checks come first: "pole_idle" would otherwise match the idle frames
    if "pole_idle" in name:
        return pick(POLE_R[:1], POLE_L[:1])
    if "pole_climb" in name:
        return pick(POLE_R, POLE_L)
    if "pole_slide" in name:
        return POLE_SLIDE
    if "look_up" in name:
        return LOOK_UP
    if "pogo_up" in name:
        return pick(POGO_R[:1], POGO_L[:1])
    if "pogo_down" in name:
        return pick(POGO_R[1:], POGO_L[1:])
    if "death" in name:
        return DIE
    if "swim" in name:
        return SWIM
    if "jump_attack" in name:
        return pick(AIR_SHOOT_R, AIR_SHOOT_L)
    if "jump_init" in name:
        return pick(JUMP_R[:1], JUMP_L[:1])
    # a landing keeps the walking pose so the walk continues from it instead of
    # freezing Keen in his standing pose while he already runs on
    if "jump_landing" in name:
        return pick(RUN_R[:1], RUN_L[:1])
    if "jump_up" in name:
        return pick(JUMP_R[1:2], JUMP_L[1:2])
    if "jump_down" in name or "jump_midair" in name or "double_jump" in name:
        return pick(JUMP_R[2:3], JUMP_L[2:3])
    if "attack_sword" in name or "standing_attack" in name:
        return pick(SHOOT_R, SHOOT_L)
    if "bend_down" in name:
        return LOOK_DOWN
    # the hang frames show Keen holding on with both hands, which is also his ledge hang
    if "rope_hang" in name:
        return pick(HANG_R, HANG_L)
    if "wall_jump" in name:
        return pick(JUMP_R[2:3], JUMP_L[2:3])
    if "wallslide_impact" in name:
        return pick(STAND_R, STAND_L)
    if "wallslide" in name:
        return pick(JUMP_R[2:3], JUMP_L[2:3])
    if "dash" in name:
        return pick(RUN_R[3:4], RUN_L[3:4])
    if "appear" in name:
        return pick(JUMP_R[:1], JUMP_L[:1])
    if "idle_blink" in name:
        return WAIT_R if direction == "r" else STAND_L
    if "idle_to_run" in name:
        return pick(RUN_R[:1], RUN_L[:1])
    if "idle" in name:
        return pick(STAND_R, STAND_L)
    if "runstop" in name:
        return pick(RUN_R[:1], RUN_L[:1])
    if "run" in name:
        return pick(RUN_R, RUN_L)
    return pick(STAND_R, STAND_L)


def scaled_art(sprite: Image.Image) -> Image.Image:
    """Scale one Keen sprite cell to the engine's 32px tile grid.

    The frame keeps the full sprite cell: the original artists placed the body and
    the swinging legs inside a fixed cell, so aligning cells keeps Keen steady.
    Cropping each frame to its pixels would move his body from frame to frame.
    """
    return sprite.resize((round(sprite.width * SPRITE_SCALE), round(sprite.height * SPRITE_SCALE)), Image.NEAREST)


def scaled_geometry(values: list[float]) -> list[float]:
    # frame sizes are image sizes, so they must stay whole pixels
    return [round(value * ENGINE_GRID_SCALE) for value in values]


def place(canvas: Image.Image, art: Image.Image, origin: list[float]) -> None:
    """Paste one Keen frame cell with its feet on the origin and its cell centered."""
    if art.getbbox() is None:
        return
    canvas.alpha_composite(art, (round(origin[0] - art.width / 2), round(origin[1] - art.height)))


def shorten_animation(name: str, entry: dict) -> dict:
    """Give an animation the frame count and timing Keen's own sprites need."""
    if name in ("player_run_r", "player_run_l"):
        return {
            **entry,
            "sprite_count": len(RUN_FRAME_DURATIONS_MS),
            "frame_durations": list(RUN_FRAME_DURATIONS_MS),
        }

    if "jump_landing" in name:
        return {
            **entry,
            "sprite_count": LANDING_FRAME_COUNT,
            "frame_durations": list(LANDING_FRAME_DURATIONS_MS),
        }

    if "pole_climb" in name:
        return {
            **entry,
            "sprite_count": len(POLE_CLIMB_FRAME_DURATIONS_MS),
            "frame_durations": list(POLE_CLIMB_FRAME_DURATIONS_MS),
        }

    if "pole_slide" in name:
        return {
            **entry,
            "sprite_count": len(POLE_SLIDE_FRAME_DURATIONS_MS),
            "frame_durations": list(POLE_SLIDE_FRAME_DURATIONS_MS),
        }

    if ("attack_sword" in name) or ("standing_attack" in name):
        return {
            **entry,
            "sprite_count": len(SHOOT_FRAME_DURATIONS_MS),
            "frame_durations": list(SHOOT_FRAME_DURATIONS_MS),
        }

    return entry


def build_animations(settings: dict, sprites: dict[int, Image.Image]) -> tuple[dict, Image.Image]:
    frames_meta = {}
    strips: list[tuple[str, list[Image.Image]]] = []

    for name, entry in sorted(settings.items()):
        if name.startswith(KEEP_DEFAULT):
            frames_meta[name] = entry
            continue

        choices = keen_frames(name)
        entry = shorten_animation(name, entry)
        art = [scaled_art(sprites[choices[index % len(choices)]]) for index in range(entry["sprite_count"])]

        frame_size = scaled_geometry(entry["frame_size"])
        origin = scaled_geometry(entry["origin"])

        # Keen's own frames already contain his hands; the extra hands layer the
        # engine draws on ropes is not needed and its frame is too small for the
        # pole sprite, so leave it empty
        if "rope_hang_hands" in name:
            art = [Image.new("RGBA", frame_size, (0, 0, 0, 0)) for _ in art]
        for image in art:
            if image.width > frame_size[0] or image.height > frame_size[1]:
                raise ValueError(f"Keen frame {image.width}x{image.height} does not fit {name} ({frame_size[0]}x{frame_size[1]})")

        images = []
        for image in art:
            frame = Image.new("RGBA", frame_size, (0, 0, 0, 0))
            place(frame, image, origin)
            images.append(frame)

        strips.append((name, images))
        frames_meta[name] = {
            **entry,
            "frame_size": frame_size,
            "origin": origin,
            "texture": OUTPUT_IMAGE.as_posix(),
        }

    sheet_height = sum(images[0].height for _, images in strips)
    # strips are horizontal, so the sheet has to fit the longest animation
    sheet_width = max(sum(image.width for image in images) for _, images in strips)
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
        index: Image.open(SPRITE_DIRECTORY / f"sprite-{index:03d}.png").convert("RGBA")
        for index in range(FIRST_SPRITE, LAST_SPRITE + 1)
    }

    frames_meta, sheet = build_animations(settings, sprites)

    OUTPUT_IMAGE.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(OUTPUT_IMAGE)
    OUTPUT_JSON.write_text(json.dumps(frames_meta, indent=3) + "\n", encoding="utf-8")
    print(f"wrote {OUTPUT_IMAGE} ({sheet.width}x{sheet.height}) and {OUTPUT_JSON}")


if __name__ == "__main__":
    main()
