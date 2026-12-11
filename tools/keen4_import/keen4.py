"""Kept-format readers for Commander Keen 4.

The readers work on an unpacked ``KEEN4E.EXE`` (see :mod:`lzexe`) and the
``EGAGRAPH.CK4`` / ``GAMEMAPS.CK4`` data files. All structures follow the
documented id Software formats: 3-byte EGA graphics offsets, Huffman
decompression, RLEW and Carmack map compression.
"""

from __future__ import annotations

import struct
from dataclasses import dataclass
from pathlib import Path


TILE_SIZE = 16
UNMASKED_TILE_COUNT = 1296
MASKED_TILE_COUNT = 2916

_FIRST_FONT_CHUNK = 3
_FONT_COUNT = 3
_FIRST_PICTURE_CHUNK = 6
_PICTURE_COUNT = 115
_FIRST_MASKED_PICTURE_CHUNK = 121
_MASKED_PICTURE_COUNT = 3
_FIRST_SPRITE_CHUNK = 124
_SPRITE_COUNT = 397
_TILE8_CHUNK = 521
_TILE8_COUNT = 104
_TILE8M_CHUNK = 522
_TILE8M_COUNT = 20
_TILE16_CHUNK = 523
_TILE16M_CHUNK = _TILE16_CHUNK + UNMASKED_TILE_COUNT

# the offsets below belong to the unpacked Keen 4 v1.4 executable
_GRAPH_HEAD_OFFSET = 0x23E80
_GRAPH_HEAD_LENGTH = 14256
_GRAPH_DICT_OFFSET = 0x386F6
_GRAPH_DICT_LENGTH = 1024
_MAP_HEAD_OFFSET = 0x27630
_MAP_HEAD_LENGTH = 402
_TILEINFO_OFFSET = _MAP_HEAD_OFFSET + _MAP_HEAD_LENGTH


class FormatError(RuntimeError):
    """Raised when a Keen 4 data structure cannot be parsed."""


@dataclass(frozen=True)
class SpriteInfo:
    width: int
    height: int
    x_offset: int
    y_offset: int
    clip_left: int
    clip_top: int
    clip_right: int
    clip_bottom: int
    shifts: int


class HuffmanDecoder:
    """Decode Keen's Huffman-compressed chunks using the 1 KB dictionary."""

    START_NODE = 254

    def __init__(self, dictionary: bytes) -> None:
        if len(dictionary) != _GRAPH_DICT_LENGTH:
            raise FormatError(f"huffman dictionary has {len(dictionary)} bytes, expected 1024")
        self._nodes = [
            (
                dictionary[index],
                dictionary[index + 1] == 0,
                dictionary[index + 2],
                dictionary[index + 3] == 0,
            )
            for index in range(0, len(dictionary), 4)
        ]

    def decompress(self, data: bytes, output_length: int) -> bytes:
        output = bytearray()
        node_index = self.START_NODE

        # id's streams read the bits of each byte from least to most
        # significant; reading whole words would drop a trailing odd byte
        for byte in data:
            for shift in range(8):
                bit = (byte >> shift) & 1

                left, left_is_leaf, right, right_is_leaf = self._nodes[node_index]
                value, is_leaf = (right, right_is_leaf) if bit else (left, left_is_leaf)

                if is_leaf:
                    output.append(value)
                    if len(output) == output_length:
                        return bytes(output)
                    node_index = self.START_NODE
                else:
                    node_index = value

        if len(output) != output_length:
            raise FormatError(f"huffman chunk decoded to {len(output)} bytes, expected {output_length}")
        return bytes(output)


def rlew_decompress(data: bytes, key: int) -> bytes:
    """Expand one length-prefixed RLEW stream."""
    expected = struct.unpack_from("<H", data, 0)[0]
    output = bytearray()
    position = 2
    while len(output) < expected and position + 1 < len(data):
        word = struct.unpack_from("<H", data, position)[0]
        position += 2
        if word == key:
            count, value = struct.unpack_from("<HH", data, position)
            position += 4
            output.extend(struct.pack("<H", value) * count)
        else:
            output.extend(struct.pack("<H", word))
    if len(output) != expected:
        raise FormatError(f"rlew stream expanded to {len(output)} bytes, expected {expected}")
    return bytes(output)


def carmack_decompress(data: bytes) -> bytes:
    """Expand one length-prefixed Carmack-compressed stream."""
    expected = struct.unpack_from("<H", data, 0)[0]
    output = bytearray()
    position = 2

    while len(output) < expected and position + 1 < len(data):
        count, tag = struct.unpack_from("<BB", data, position)
        position += 2

        if tag == 0xA7:
            distance = data[position]
            position += 1
            if count == 0:
                output.extend((distance, tag))
            else:
                start = len(output) - distance * 2
                output.extend(output[start : start + count * 2])
        elif tag == 0xA8:
            if count == 0:
                output.extend((data[position], tag))
                position += 1
            else:
                offset = struct.unpack_from("<H", data, position)[0]
                position += 2
                start = offset * 2
                output.extend(output[start : start + count * 2])
        else:
            output.extend((count, tag))

    if len(output) != expected:
        raise FormatError(f"carmack stream expanded to {len(output)} bytes, expected {expected}")
    return bytes(output)


class EgaGraph:
    """Access to the graphics chunks of ``EGAGRAPH.CK4``."""

    def __init__(self, executable: bytes, egagraph: bytes) -> None:
        self._egagraph = egagraph
        self._offsets = self._read_offsets(executable)
        self._ends = self._read_ends(self._offsets)
        self._decoder = HuffmanDecoder(executable[_GRAPH_DICT_OFFSET : _GRAPH_DICT_OFFSET + _GRAPH_DICT_LENGTH])

        self.picture_table = self._read_word_table(self.chunk(0))
        self.masked_picture_table = self._read_word_table(self.chunk(1))
        self.sprite_table = self._read_sprite_table(self.chunk(2))

    @staticmethod
    def _read_ends(offsets: list[int]) -> list[int | None]:
        """Resolve each chunk's end from the next non-empty header slot."""
        ends: list[int | None] = [None] * len(offsets)
        following: int | None = None
        for index in range(len(offsets) - 1, -1, -1):
            ends[index] = following
            if offsets[index] != 0xFFFFFF:
                following = offsets[index]
        return ends

    def _read_offsets(self, executable: bytes) -> list[int]:
        header = executable[_GRAPH_HEAD_OFFSET : _GRAPH_HEAD_OFFSET + _GRAPH_HEAD_LENGTH]
        if len(header) != _GRAPH_HEAD_LENGTH:
            raise FormatError("executable is too small for the Keen 4 graphics header")
        offsets = [
            int.from_bytes(header[index : index + 3], "little")
            for index in range(0, len(header), 3)
        ]
        if offsets[0] != 0 or offsets[-1] != len(self._egagraph):
            raise FormatError("graphics header does not match EGAGRAPH.CK4")
        return offsets

    @property
    def chunk_count(self) -> int:
        return len(self._offsets) - 1

    def compressed_chunk(self, index: int) -> bytes:
        if index < 0 or index >= self.chunk_count:
            raise IndexError(f"graphics chunk {index} out of range")
        start = self._offsets[index]
        end = self._ends[index]
        if start == 0xFFFFFF or end is None:
            return b""
        return self._egagraph[start:end]

    def chunk(self, index: int) -> bytes:
        """Return one decompressed chunk that carries a 4-byte size header."""
        data = self.compressed_chunk(index)
        if not data:
            return b""
        output_length = struct.unpack_from("<I", data, 0)[0]
        return self._decoder.decompress(data[4:], output_length)

    def raw_chunk(self, index: int, output_length: int) -> bytes:
        """Return one decompressed chunk whose output size is hard-coded.

        Empty tile slots have no data at all; they are returned as zeroes so
        tile indices stay aligned with the game's tile numbering.
        """
        data = self.compressed_chunk(index)
        if not data:
            return bytes(output_length)
        return self._decoder.decompress(data, output_length)

    @staticmethod
    def _read_word_table(data: bytes) -> list[tuple[int, int]]:
        return [struct.unpack_from("<HH", data, index) for index in range(0, len(data), 4)]

    @staticmethod
    def _read_sprite_table(data: bytes) -> list[SpriteInfo]:
        sprites = []
        for index in range(0, len(data), 18):
            words = struct.unpack_from("<9H", data, index)
            sprites.append(
                SpriteInfo(
                    width=words[0] * 8,
                    height=words[1],
                    x_offset=words[2],
                    y_offset=words[3],
                    clip_left=words[4],
                    clip_top=words[5],
                    clip_right=words[6],
                    clip_bottom=words[7],
                    shifts=words[8],
                )
            )
        return sprites

    # chunk groups -----------------------------------------------------------------

    def pictures(self) -> list[tuple[tuple[int, int], bytes]]:
        return [
            (self.picture_table[index], self.chunk(_FIRST_PICTURE_CHUNK + index))
            for index in range(_PICTURE_COUNT)
        ]

    def masked_pictures(self) -> list[tuple[tuple[int, int], bytes]]:
        return [
            (self.masked_picture_table[index], self.chunk(_FIRST_MASKED_PICTURE_CHUNK + index))
            for index in range(_MASKED_PICTURE_COUNT)
        ]

    def sprites(self) -> list[tuple[SpriteInfo, bytes]]:
        return [
            (self.sprite_table[index], self.chunk(_FIRST_SPRITE_CHUNK + index))
            for index in range(_SPRITE_COUNT)
        ]

    def tile8(self) -> bytes:
        return self.raw_chunk(_TILE8_CHUNK, _TILE8_COUNT * 32)

    def tile8_masked(self) -> bytes:
        return self.raw_chunk(_TILE8M_CHUNK, _TILE8M_COUNT * 40)

    def tiles16(self) -> list[bytes]:
        size = TILE_SIZE * TILE_SIZE // 2
        return [self.raw_chunk(_TILE16_CHUNK + index, size) for index in range(UNMASKED_TILE_COUNT)]

    def tiles16_masked(self) -> list[bytes]:
        size = TILE_SIZE * TILE_SIZE * 5 // 8
        return [
            self.raw_chunk(_TILE16M_CHUNK + index, size)
            for index in range(MASKED_TILE_COUNT)
        ]

    def tile16_is_empty(self, index: int) -> bool:
        start = self._offsets[_TILE16_CHUNK + index]
        return start == 0xFFFFFF

    def tile16_masked_is_empty(self, index: int) -> bool:
        start = self._offsets[_TILE16M_CHUNK + index]
        return start == 0xFFFFFF


@dataclass(frozen=True)
class KeenMap:
    index: int
    name: str
    width: int
    height: int
    background: list[int]
    foreground: list[int]
    sprites: list[int]


class GameMaps:
    """Access to the levels in ``GAMEMAPS.CK4``."""

    def __init__(self, executable: bytes, gamemaps: bytes) -> None:
        self._maps = gamemaps
        self._key = struct.unpack_from("<H", executable, _MAP_HEAD_OFFSET)[0]
        self._map_offsets = list(struct.unpack_from("<100I", executable, _MAP_HEAD_OFFSET + 2))

    @property
    def key(self) -> int:
        return self._key

    def available_indices(self) -> list[int]:
        return [index for index, offset in enumerate(self._map_offsets) if offset]

    def load(self, index: int) -> KeenMap:
        header_offset = self._map_offsets[index]
        if header_offset == 0:
            raise FormatError(f"map {index} is not present")

        background, foreground, sprites = struct.unpack_from("<III", self._maps, header_offset)
        background_length, foreground_length, sprite_length = struct.unpack_from("<HHH", self._maps, header_offset + 12)
        width, height = struct.unpack_from("<HH", self._maps, header_offset + 18)
        name = self._maps[header_offset + 22 : header_offset + 38].split(b"\0")[0].decode("ascii", "replace")

        return KeenMap(
            index=index,
            name=name,
            width=width,
            height=height,
            background=self._read_plane(background, background_length, width * height),
            foreground=self._read_plane(foreground, foreground_length, width * height),
            sprites=self._read_plane(sprites, sprite_length, width * height),
        )

    def _read_plane(self, offset: int, length: int, expected_words: int) -> list[int]:
        carmack = self._maps[offset : offset + length]
        rlew = carmack_decompress(carmack)
        plane = rlew_decompress(rlew, self._key)
        words = list(struct.unpack(f"<{expected_words}H", plane[: expected_words * 2]))
        if len(words) != expected_words:
            raise FormatError("map plane has an unexpected size")
        return words


def read_local_data(directory: Path) -> tuple[bytes, bytes, bytes]:
    """Read the three Keen 4 files the importer needs from ``directory``."""
    from .lzexe import decompress

    executable = decompress((directory / "KEEN4E.EXE").read_bytes())
    egagraph = (directory / "EGAGRAPH.CK4").read_bytes()
    gamemaps = (directory / "GAMEMAPS.CK4").read_bytes()
    return executable, egagraph, gamemaps
