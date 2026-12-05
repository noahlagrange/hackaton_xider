#!/usr/bin/env python3
"""Generate assets/textures/room_grid.png, the texture of the room grid.

The texture is an atlas of three square tiles, side by side:

    [ floor | wall facing X | wall facing Z ]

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
]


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
