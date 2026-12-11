"""Unpack a Commander Keen executable compressed with LZEXE 0.91.

Keen 4 ships ``KEEN4E.EXE`` packed with Fabrice Bellard's LZEXE, while the
graphics and map tables the game needs are stored inside its unpacked image.
This module rebuilds that image from the packed file so the tables can be read
at their documented offsets. The algorithm follows the LZEXE 0.91 unpacker
described by the original ``UNLZEXE`` utility.
"""

from __future__ import annotations

import struct


LZEXE_SIGNATURES = (b"LZ91", b"LZ90")


def is_lzexe(data: bytes) -> bool:
    """Return whether ``data`` looks like an LZEXE-packed MS-DOS executable."""
    if len(data) < 0x20 or data[:2] != b"MZ":
        return False
    relocation_count = struct.unpack_from("<H", data, 0x06)[0]
    relocation_table = struct.unpack_from("<H", data, 0x18)[0]
    return relocation_count == 0 and relocation_table == 0x1C


class _BitReader:
    def __init__(self, data: bytes, offset: int) -> None:
        self._data = data
        self._offset = offset
        self._buffer = struct.unpack_from("<H", data, offset)[0]
        self._offset += 2
        self._remaining = 16

    def bit(self) -> int:
        value = self._buffer & 1
        self._buffer >>= 1
        self._remaining -= 1
        if self._remaining == 0:
            self._buffer = struct.unpack_from("<H", self._data, self._offset)[0]
            self._offset += 2
            self._remaining = 16
        return value

    def byte(self) -> int:
        value = self._data[self._offset]
        self._offset += 1
        return value


def _decompress_stream(data: bytes, image_offset: int) -> bytes:
    reader = _BitReader(data, image_offset)
    image = bytearray()

    while True:
        if reader.bit():
            image.append(reader.byte())
            continue

        if reader.bit() == 0:
            length = ((reader.bit() << 1) | reader.bit()) + 2
            span = reader.byte() | 0xFF00
            span = struct.unpack("<h", struct.pack("<H", span))[0]
        else:
            low = reader.byte()
            high = reader.byte()
            raw = low | (((high & 0xF8) << 5) | 0xE000)
            span = struct.unpack("<h", struct.pack("<H", raw))[0]
            length = (high & 0x07) + 2
            if length == 2:
                length = reader.byte()
                if length == 0:
                    break
                if length == 1:
                    # the decompressor realigns its segment here; in a flat
                    # image the following bytes are already in place
                    continue
                length += 1

        source = len(image) + span
        for index in range(length):
            image.append(image[source + index])

    return bytes(image)


def _decompress_relocations(data: bytes, stub_offset: int) -> list[tuple[int, int]]:
    offset = stub_offset + 0x158
    entries: list[tuple[int, int]] = []
    segment = 0
    low = 0

    while True:
        value = data[offset]
        offset += 1

        if value == 0:
            word = struct.unpack_from("<H", data, offset)[0]
            offset += 2
            if word == 0:
                segment += 0x0FFF
                continue
            if word == 1:
                break
            span = word
        else:
            span = value

        low += span
        segment += low >> 4
        low &= 0x0F
        entries.append((low, segment))

    return entries


def decompress(data: bytes) -> bytes:
    """Return the unpacked MZ image of an LZEXE 0.91 executable.

    Files that are not LZEXE-packed are returned unchanged.
    """
    if not is_lzexe(data):
        return data

    header = [struct.unpack_from("<H", data, index * 2)[0] for index in range(16)]
    stub_offset = (header[0x04] + header[0x0B]) << 4

    info = [struct.unpack_from("<H", data, stub_offset + index * 2)[0] for index in range(8)]
    relocations = _decompress_relocations(data, stub_offset)

    relocation_bytes = len(relocations) * 4
    header_size = (0x1C + relocation_bytes + 0x1FF) & ~0x1FF

    image_offset = ((header[0x0B] - info[4] + header[0x04]) << 4) & 0xFFFF
    image = _decompress_stream(data, image_offset)

    total_size = header_size + len(image)
    output = bytearray(total_size)
    output[0:2] = b"MZ"

    struct.pack_into("<H", output, 0x02, total_size & 0x1FF)
    struct.pack_into("<H", output, 0x04, (total_size + 0x1FF) >> 9)
    struct.pack_into("<H", output, 0x06, len(relocations))
    struct.pack_into("<H", output, 0x08, header_size >> 4)
    struct.pack_into("<H", output, 0x18, 0x1C)

    decompressed_paragraphs = (info[6] + 15) >> 4
    adjustment = info[5] + decompressed_paragraphs + 9
    struct.pack_into("<H", output, 0x0A, (header[0x05] - adjustment) & 0xFFFF)
    struct.pack_into("<H", output, 0x0C, 0xFFFF)
    struct.pack_into("<H", output, 0x0E, info[3])
    struct.pack_into("<H", output, 0x10, info[2])
    struct.pack_into("<H", output, 0x14, info[0])
    struct.pack_into("<H", output, 0x16, info[1])

    for index, (offset, segment) in enumerate(relocations):
        struct.pack_into("<HH", output, 0x1C + index * 4, offset, segment)

    output[header_size:] = image
    return bytes(output)
