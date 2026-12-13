# Keen 4 importer

Converts the original Commander Keen 4 files into Deceptus Engine data.

```bash
python tools/keen4_import/extract.py --source ../keen/DOSBOX_KEEN4.ZIP   # levels
python tools/keen4_import/assets.py  --source ../keen/DOSBOX_KEEN4.ZIP   # graphics
python tools/keen4_import/player.py                                       # Keen player art
```

`--source` accepts either the DOSBox zip or a directory containing
`KEEN4E.EXE`, `EGAGRAPH.CK4` and `GAMEMAPS.CK4`. Output goes to `data/keen4`
by default. `extract.py` also writes the level list, `data/keen4/levels.json`,
which holds all converted Keen levels in map order.

`assets.py` writes every graphics chunk as PNG (sprites, pictures, 8x8 tiles).
`player.py` reads those sprites and builds `sprites/player_keen.png` plus
`sprites/animations-keen.json`, the opt-in player animation set.

`extract.py` also turns the item tiles of a level into engine `Extra` pickups
(point items, 1UPs and key gems) and adds a `HudText` showing score and lives.
The misc property table is the source for that mapping; see
`data/keen4/README.md` for the tile values.

## Format notes for this build

These are the values verified against the shipped Keen 4 v1.4 data:

| Table | Offset in the unpacked `KEEN4E.EXE` |
|-|-|
| graphics header (4751 chunks, 3-byte offsets) | `0x23E80` |
| graphics Huffman dictionary | `0x386F6` |
| map header (0xABCD, 100 map offsets) | `0x27630` |
| masked tileinfo (23004 bytes) | immediately after the map header |

`KEEN4E.EXE` ships packed with LZEXE 0.91; `lzexe.py` unpacks it in memory.
The Keen graphics chunks read their bits least-significant first inside each
byte, and 16x16 tiles are individual chunks without a 4-byte length prefix.
Masked graphics (sprites, foreground tiles, masked pictures) keep their
transparency plane first, followed by the four colour planes; `decode_planar`
therefore reads the mask from plane 0 and the colours from planes 1 to 4.

Chunk layout used by the exporter:

- 0-2: picture tables and sprite table
- 3-5: fonts
- 6-120: pictures
- 121-123: masked pictures
- 124-520: sprites
- 521/522: 8x8 tile chunks
- 523-1818: 16x16 background tiles (128 bytes each)
- 1819-4734: 16x16 foreground tiles (160 bytes each)

Map plane offsets in a level header are absolute offsets into `GAMEMAPS.CK4`,
and each plane is bounded by the length also stored in the header.
