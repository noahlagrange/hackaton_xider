#!/usr/bin/env python3
"""Generate assets/textures/room_grid.png, the texture of the room grid.

The texture is an atlas of twenty square tiles, side by side:

    [ floor | wall facing X | wall facing Z | block | cursor |
      wood | fabric | terracotta | leaves |
      then, for each other wall color: wall facing X | wall facing Z |
      glass ]

The wall colors are, in order: cream (tiles 1 and 2), white, grey, blue,
green and pink (WALL_COLORS, same order as room::wallColorName()).

The last four are the materials of the furniture (chair, sofa, flower pot):
their edge line outlines each face, since the engine draws without shading.

Each tile is one 25 cm x 25 cm cell of the grid: a fill colour with a line on
all four edges. Because the tile is symmetric, it looks the same whichever way
the engine orients the texture, and two neighbouring cells draw one line of
twice the edge width. src/room/RoomModel.cpp maps every cell of the room to
one tile (TILE_COUNT and the tile order must match it).

Standard library only, so it runs anywhere:

    python3 tools/make_room_grid_texture.py
"""

import pathlib
import struct
import zlib

TILE = 64  # pixels per tile (one 25 cm cell)
LINE = 2  # line width on each edge, in pixels

# (fill, line) colours, RGBA.
TILES = [
    ((196, 204, 218, 255), (52, 64, 92, 255)),  # floor
    ((236, 231, 222, 255), (140, 128, 110, 255)),  # wall facing X
    ((222, 216, 205, 255), (128, 116, 98, 255)),  # wall facing Z
    ((230, 145, 56, 255), (122, 66, 18, 255)),  # block (placed)
    ((120, 220, 120, 255), (24, 110, 40, 255)),  # cursor (next block)
    ((166, 116, 72, 255), (104, 66, 34, 255)),  # wood
    ((96, 116, 168, 255), (58, 72, 112, 255)),  # fabric
    ((198, 102, 62, 255), (134, 60, 32, 255)),  # terracotta
    ((78, 156, 74, 255), (38, 98, 40, 255)),  # leaves
]

# Other wall colors: ((fill, line) facing X, (fill, line) facing Z). The two
# shades tell the walls apart.
WALL_COLORS = [
    (((246, 246, 244, 255), (170, 170, 165, 255)),
     ((234, 234, 231, 255), (158, 158, 153, 255))),  # white
    (((204, 206, 210, 255), (120, 124, 130, 255)),
     ((188, 190, 195, 255), (108, 112, 118, 255))),  # grey
    (((186, 208, 232, 255), (92, 120, 156, 255)),
     ((168, 193, 220, 255), (80, 108, 144, 255))),  # blue
    (((198, 224, 192, 255), (98, 132, 92, 255)),
     ((180, 210, 174, 255), (86, 120, 80, 255))),  # green
    (((238, 200, 184, 255), (160, 104, 84, 255)),
     ((226, 184, 166, 255), (148, 92, 72, 255))),  # pink
]
for facing_x, facing_z in WALL_COLORS:
    TILES += [facing_x, facing_z]

TILES.append(((176, 214, 238, 255), (120, 152, 178, 255)))  # glass


def pixel(x: int, y: int) -> tuple:
    fill, line = TILES[x // TILE]
    tx, ty = x % TILE, y % TILE
    on_edge = tx < LINE or ty < LINE or tx >= TILE - LINE or ty >= TILE - LINE
    return line if on_edge else fill


def write_png(path: pathlib.Path, width: int, height: int) -> None:
    rows = bytearray()
    for y in range(height):
        rows.append(0)  # filter: none
        for x in range(width):
            rows.extend(pixel(x, y))

    def chunk(kind: bytes, data: bytes) -> bytes:
        body = kind + data
        return struct.pack(">I", len(data)) + body + struct.pack(
            ">I", zlib.crc32(body) & 0xFFFFFFFF
        )

    header = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)  # RGBA8
    png = (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", header)
        + chunk(b"IDAT", zlib.compress(bytes(rows), 9))
        + chunk(b"IEND", b"")
    )
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(png)


if __name__ == "__main__":
    root = pathlib.Path(__file__).resolve().parent.parent
    target = root / "assets" / "textures" / "room_grid.png"
    write_png(target, TILE * len(TILES), TILE)
    print(f"wrote {target.relative_to(root)}")
