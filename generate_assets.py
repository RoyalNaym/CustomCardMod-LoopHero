#!/usr/bin/env python3
"""Generate monochrome black-and-white placeholder PNG templates for custom Loop Hero cards."""

import struct
import zlib
from pathlib import Path

ROOT_DIR = Path(__file__).resolve().parent
OUT_DIR = ROOT_DIR / "assets"

TRANSPARENT = (0, 0, 0, 0)
BLACK = (0, 0, 0, 255)
DARK_GRAY = (56, 56, 56, 255)
LIGHT_GRAY = (184, 184, 184, 255)
WHITE = (255, 255, 255, 255)


def write_png(path: Path, width: int, height: int, pixels: list[tuple[int, int, int, int]]) -> None:
    """Write an RGBA PNG from a row-major list of (r, g, b, a) tuples."""
    raw = bytearray()
    for y in range(height):
        raw.append(0)
        row_start = y * width
        for x in range(width):
            r, g, b, a = pixels[row_start + x]
            raw.extend((r & 0xFF, g & 0xFF, b & 0xFF, a & 0xFF))

    def chunk(ctype: bytes, data: bytes) -> bytes:
        crc = zlib.crc32(ctype + data) & 0xFFFFFFFF
        return struct.pack(">I", len(data)) + ctype + data + struct.pack(">I", crc)

    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    idat = zlib.compress(bytes(raw), level=9)
    png_bytes = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", idat) + chunk(b"IEND", b"")
    path.write_bytes(png_bytes)


def make_canvas(w: int, h: int, fill=TRANSPARENT) -> list[tuple[int, int, int, int]]:
    return [fill] * (w * h)


def put(buf, w: int, h: int, x: int, y: int, col: tuple[int, int, int, int]) -> None:
    if 0 <= x < w and 0 <= y < h:
        buf[y * w + x] = col


def draw_bitmap(
    buf, w: int, h: int, x0: int, y0: int, rows: list[str], col=WHITE, scale: int = 1
) -> None:
    for ry, line in enumerate(rows):
        for rx, ch in enumerate(line):
            if ch == "#":
                for sy in range(scale):
                    for sx in range(scale):
                        put(buf, w, h, x0 + rx * scale + sx, y0 + ry * scale + sy, col)


GLYPH_L = [
    "#....",
    "#....",
    "#....",
    "#....",
    "#....",
    "#....",
    "#####",
]

GLYPH_R = [
    "####.",
    "#...#",
    "#...#",
    "####.",
    "#.#..",
    "#..#.",
    "#...#",
]

GLYPH_S = [
    ".####",
    "#....",
    "#....",
    ".###.",
    "....#",
    "....#",
    "####.",
]

GLYPH_1 = [
    "..#..",
    ".##..",
    "..#..",
    "..#..",
    "..#..",
    "..#..",
    ".###.",
]

GLYPH_2 = [
    ".###.",
    "#...#",
    "....#",
    "..##.",
    ".#...",
    "#....",
    "#####",
]

GLYPH_3 = [
    "####.",
    "....#",
    "....#",
    ".###.",
    "....#",
    "....#",
    "####.",
]

GLYPH_4 = [
    "#...#",
    "#...#",
    "#...#",
    "#####",
    "....#",
    "....#",
    "....#",
]

GLYPH_5 = [
    "#####",
    "#....",
    "#....",
    "####.",
    "....#",
    "....#",
    "####.",
]

GLYPH_X_SMALL = [
    "...",
    "#.#",
    ".#.",
    "#.#",
    "...",
]

GLYPH_DIGITS_3X5 = {
    "3": ["###", "..#", "###", "..#", "###"],
    "x": ["...", "#.#", ".#.", "#.#", "..."],
}

FONT_5X7 = {
    "L": GLYPH_L,
    "R": GLYPH_R,
    "S": GLYPH_S,
    "1": GLYPH_1,
    "2": GLYPH_2,
    "3": GLYPH_3,
    "4": GLYPH_4,
    "5": GLYPH_5,
}


def draw_label_centered(
    buf, w: int, h: int, text: str, cy: int, col=WHITE, cx: int | None = None
) -> None:
    if cx is None:
        cx = w // 2
    gap = 1
    total_w = len(text) * 5 + (len(text) - 1) * gap
    x0 = cx - total_w // 2
    y0 = cy - 3
    for i, ch in enumerate(text):
        draw_bitmap(buf, w, h, x0 + i * (5 + gap), y0, FONT_5X7[ch], col=col, scale=1)


def draw_arrow(buf, w: int, h: int, cx: int, cy: int, direction: str, col=WHITE) -> None:
    """Draw a crisp 5x5 / 7px pixel arrow pointing N, S, W, or E centered near (cx, cy)."""
    if direction == "E":
        pts = [
            (-3, 0), (-2, 0), (-1, 0), (0, 0), (1, 0), (2, 0), (3, 0),
            (1, -2), (2, -1), (2, 1), (1, 2),
        ]
    elif direction == "W":
        pts = [
            (-3, 0), (-2, 0), (-1, 0), (0, 0), (1, 0), (2, 0), (3, 0),
            (-1, -2), (-2, -1), (-2, 1), (-1, 2),
        ]
    elif direction == "N":
        pts = [
            (0, -3), (0, -2), (0, -1), (0, 0), (0, 1), (0, 2), (0, 3),
            (-2, -1), (-1, -2), (1, -2), (2, -1),
        ]
    elif direction == "S":
        pts = [
            (0, -3), (0, -2), (0, -1), (0, 0), (0, 1), (0, 2), (0, 3),
            (-2, 1), (-1, 2), (1, 2), (2, 1),
        ]
    else:
        pts = []

    for dx, dy in pts:
        put(buf, w, h, cx + dx, cy + dy, col)


def generate_landscape_card_face() -> list[tuple[int, int, int, int]]:
    """29x29 black-and-white Landscape placeholder card face."""
    w, h = 29, 29
    img = make_canvas(w, h, BLACK)

    # Outer 1px white frame + subtle dark-gray corner tick brackets
    for x in range(w):
        put(img, w, h, x, 0, WHITE)
        put(img, w, h, x, h - 1, WHITE)
    for y in range(h):
        put(img, w, h, 0, y, WHITE)
        put(img, w, h, w - 1, y, WHITE)

    for bx, by in [(3, 3), (4, 3), (3, 4), (25, 3), (24, 3), (25, 4), (3, 25), (4, 25), (3, 24), (25, 25), (24, 25), (25, 24)]:
        put(img, w, h, bx, by, LIGHT_GRAY)

    # Bold 2x scaled 'L' centered in the 29x29 card face (10x14 -> x0=10, y0=7)
    draw_bitmap(img, w, h, 10, 7, GLYPH_L, col=WHITE, scale=2)
    return img


def generate_landscape_tile() -> list[tuple[int, int, int, int]]:
    """25x35 black-and-white Landscape placeholder map tile (footprint y=10..34)."""
    w, h = 25, 35
    img = make_canvas(w, h, TRANSPARENT)

    for y in range(11, 34):
        for x in range(1, 24):
            if x in (1, 23) or y in (11, 33):
                put(img, w, h, x, y, WHITE)
            elif x in (3, 21) or y in (13, 31):
                put(img, w, h, x, y, DARK_GRAY)
            else:
                put(img, w, h, x, y, BLACK)

    draw_bitmap(img, w, h, 10, 19, GLYPH_L, col=WHITE, scale=1)
    return img


def generate_road_card_face() -> list[tuple[int, int, int, int]]:
    """29x29 black-and-white Road placeholder card face with 4-way edge arrows."""
    w, h = 29, 29
    img = make_canvas(w, h, BLACK)

    for x in range(w):
        put(img, w, h, x, 0, WHITE)
        put(img, w, h, x, h - 1, WHITE)
    for y in range(h):
        put(img, w, h, 0, y, WHITE)
        put(img, w, h, w - 1, y, WHITE)

    # Subtle 4-way directional arrows around centered 'R'
    draw_arrow(img, w, h, 14, 4, "N", col=LIGHT_GRAY)
    draw_arrow(img, w, h, 14, 24, "S", col=LIGHT_GRAY)
    draw_arrow(img, w, h, 4, 14, "W", col=LIGHT_GRAY)
    draw_arrow(img, w, h, 24, 14, "E", col=LIGHT_GRAY)

    # Bold centered 'R' (1x scale with 1px white outline box behind it)
    draw_bitmap(img, w, h, 12, 11, GLYPH_R, col=WHITE, scale=1)
    return img


def generate_road_frame_25x25(dirs: tuple[str, str]) -> list[tuple[int, int, int, int]]:
    """
    Build a 25x25 road tile frame matching Loop Hero's road_img orientation.
    Loop Hero road_img indices:
      0=WE, 1=NS, 2=SE, 3=SW, 4=NE, 5=NW
    """
    w, h = 25, 25
    interior = [[False] * w for _ in range(h)]

    def mark_box(x1: int, y1: int, x2: int, y2: int) -> None:
        for yy in range(max(0, y1), min(h, y2 + 1)):
            for xx in range(max(0, x1), min(w, x2 + 1)):
                interior[yy][xx] = True

    # Center hub + active directional arms (radius 5 -> 11px interior, +1px rail -> 13px road)
    mark_box(7, 7, 17, 17)
    for d in dirs:
        if d == "N":
            mark_box(7, 0, 17, 12)
        elif d == "S":
            mark_box(7, 12, 17, 24)
        elif d == "W":
            mark_box(0, 7, 12, 17)
        elif d == "E":
            mark_box(12, 7, 24, 17)

    frame = make_canvas(w, h, TRANSPARENT)
    for y in range(h):
        for x in range(w):
            if interior[y][x]:
                put(frame, w, h, x, y, BLACK)
            else:
                border = False
                for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1), (-1, -1), (1, -1), (-1, 1), (1, 1)):
                    nx, ny = x + dx, y + dy
                    if 0 <= nx < w and 0 <= ny < h and interior[ny][nx]:
                        border = True
                        break
                if border:
                    put(frame, w, h, x, y, WHITE)

    # Corner hub dot in dark gray + directional arrows pointing along the 2 connected arms
    put(frame, w, h, 12, 12, DARK_GRAY)
    for d in dirs:
        if d == "W":
            draw_arrow(frame, w, h, 5, 12, "W", WHITE)
        elif d == "E":
            draw_arrow(frame, w, h, 19, 12, "E", WHITE)
        elif d == "N":
            draw_arrow(frame, w, h, 12, 5, "N", WHITE)
        elif d == "S":
            draw_arrow(frame, w, h, 12, 19, "S", WHITE)

    return frame


def frame_build_and_glow(
    frame: list[tuple[int, int, int, int]], w: int, h: int
) -> tuple[list[tuple[int, int, int, int]], list[tuple[int, int, int, int]]]:
    """Generate pure-white build flash silhouette and 1px white outer hover halo."""
    build = make_canvas(w, h, TRANSPARENT)
    glow = make_canvas(w, h, TRANSPARENT)

    for y in range(h):
        for x in range(w):
            if frame[y * w + x][3] > 0:
                put(build, w, h, x, y, WHITE)
            else:
                near = False
                for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                    nx, ny = x + dx, y + dy
                    if 0 <= nx < w and 0 <= ny < h and frame[ny * w + nx][3] > 0:
                        near = True
                        break
                if near:
                    put(glow, w, h, x, y, WHITE)

    return build, glow


def generate_labeled_card_face(text: str, corner_diamonds: bool = False) -> list[tuple[int, int, int, int]]:
    """29x29 black-and-white placeholder card face with centered crisp label."""
    w, h = 29, 29
    img = make_canvas(w, h, BLACK)

    for x in range(w):
        put(img, w, h, x, 0, WHITE)
        put(img, w, h, x, h - 1, WHITE)
    for y in range(h):
        put(img, w, h, 0, y, WHITE)
        put(img, w, h, w - 1, y, WHITE)

    if corner_diamonds:
        for dx, dy in [(4, 4), (24, 4), (4, 24), (24, 24)]:
            for ox, oy in [(0, -1), (-1, 0), (1, 0), (0, 1)]:
                put(img, w, h, dx + ox, dy + oy, LIGHT_GRAY)
    else:
        for bx, by in [(3, 3), (4, 3), (3, 4), (25, 3), (24, 3), (25, 4), (3, 25), (4, 25), (3, 24), (25, 25), (24, 25), (25, 24)]:
            put(img, w, h, bx, by, LIGHT_GRAY)

    draw_label_centered(img, w, h, text, 14, col=WHITE, cx=14)
    return img


def generate_labeled_land_tile(text: str, inner_border_col=DARK_GRAY) -> list[tuple[int, int, int, int]]:
    """25x35 black-and-white placeholder map tile (footprint y=11..33)."""
    w, h = 25, 35
    img = make_canvas(w, h, TRANSPARENT)

    for y in range(11, 34):
        for x in range(1, 24):
            if x in (1, 23) or y in (11, 33):
                put(img, w, h, x, y, WHITE)
            elif x in (3, 21) or y in (13, 31):
                put(img, w, h, x, y, inner_border_col)
            else:
                put(img, w, h, x, y, BLACK)

    draw_label_centered(img, w, h, text, 22, col=WHITE, cx=12)
    return img


def generate_cluster_card_face() -> list[tuple[int, int, int, int]]:
    """29x29 Cluster Tile card face showing a 3x3 mini-grid emblem."""
    w, h = 29, 29
    img = make_canvas(w, h, BLACK)

    for x in range(w):
        put(img, w, h, x, 0, WHITE)
        put(img, w, h, x, h - 1, WHITE)
    for y in range(h):
        put(img, w, h, 0, y, WHITE)
        put(img, w, h, w - 1, y, WHITE)

    # 3x3 matrix of 4x4 squares with 2px gaps -> 3*4 + 2*2 = 16px centered at (6..21)
    for gy in range(3):
        for gx in range(3):
            sx = 6 + gx * 6
            sy = 6 + gy * 6
            col = WHITE if (gx == 1 and gy == 1) else LIGHT_GRAY
            for py in range(4):
                for px in range(4):
                    if gx == 1 and gy == 1:
                        put(img, w, h, sx + px, sy + py, WHITE)
                    elif px in (0, 3) or py in (0, 3):
                        put(img, w, h, sx + px, sy + py, col)
    return img


def generate_cluster_land_tile() -> list[tuple[int, int, int, int]]:
    """25x35 Cluster Tile map sprite showing a mini 3x3 grid on the tile."""
    w, h = 25, 35
    img = make_canvas(w, h, TRANSPARENT)

    for y in range(11, 34):
        for x in range(1, 24):
            if x in (1, 23) or y in (11, 33):
                put(img, w, h, x, y, WHITE)
            else:
                put(img, w, h, x, y, BLACK)

    # 3x3 cells of 3x3 pixels separated by 2px gaps -> 13x13 centered at (6..18, 16..28)
    for gy in range(3):
        for gx in range(3):
            sx = 6 + gx * 5
            sy = 16 + gy * 5
            col = WHITE if (gx == 1 and gy == 1) else LIGHT_GRAY
            for py in range(3):
                for px in range(3):
                    put(img, w, h, sx + px, sy + py, col)
    return img


def generate_mega_feature_strips() -> tuple[
    list[tuple[int, int, int, int]],
    list[tuple[int, int, int, int]],
    list[tuple[int, int, int, int]],
]:
    """
    Generate three 225x35 (9 frames of 25x35) strips for the 3x3 Mega Feature.
    Master canvas is 75x85 where:
      - y=2..9  : crown/peak above the top row (drawn on dy=0 only)
      - y=10..34: row dy=0 (frames 0, 1, 2)
      - y=35..59: row dy=1 (frames 3, 4, 5)
      - y=60..84: row dy=2 (frames 6, 7, 8)
    """
    mw, mh = 75, 85
    master = make_canvas(mw, mh, TRANSPARENT)

    # Unified outer monolith footprint spanning x=1..73, y=10..83, plus stepped crown peak at y=2..9
    def in_monolith(x: int, y: int) -> bool:
        if 1 <= x <= 73 and 10 <= y <= 83:
            # Cut 1px chamfers at outer bottom corners for crisp pixel silhouette
            if (x == 1 or x == 73) and (y == 10 or y == 83):
                return False
            return True
        if 2 <= y <= 9:
            half_w = 5 + (y - 2) * 3
            return abs(x - 37) <= half_w
        return False

    for y in range(mh):
        for x in range(mw):
            if in_monolith(x, y):
                put(master, mw, mh, x, y, BLACK)

    # White 2px-feel crisp outer border along monolith perimeter + stepped crown outline
    for y in range(mh):
        for x in range(mw):
            if not in_monolith(x, y):
                continue
            on_edge = False
            for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                if not in_monolith(x + dx, y + dy):
                    on_edge = True
                    break
            if on_edge:
                put(master, mw, mh, x, y, WHITE)

    # Inner dark-gray structural frame + 3x3 cell divider hairlines + corner diagonals
    for x in range(4, 71):
        put(master, mw, mh, x, 13, DARK_GRAY)
        put(master, mw, mh, x, 80, DARK_GRAY)
    for y in range(13, 81):
        put(master, mw, mh, 4, y, DARK_GRAY)
        put(master, mw, mh, 70, y, DARK_GRAY)
    for sep in (25, 49):
        for y in range(14, 80):
            if y % 2 == 0:
                put(master, mw, mh, sep, y, DARK_GRAY)
        for x in range(5, 70):
            if x % 2 == 0:
                put(master, mw, mh, x, sep + 10, DARK_GRAY)

    # Diagonal white buttress ribs from outer corners toward center diamond
    for t in range(7, 25):
        put(master, mw, mh, t, t + 9, LIGHT_GRAY)
        put(master, mw, mh, 74 - t, t + 9, LIGHT_GRAY)
        put(master, mw, mh, t, 83 - t, LIGHT_GRAY)
        put(master, mw, mh, 74 - t, 83 - t, LIGHT_GRAY)

    # Crown vertical accent line + center diamond crest centered at (37, 47)
    for y in range(4, 14):
        put(master, mw, mh, 37, y, WHITE if y % 2 == 0 else LIGHT_GRAY)

    dcx, dcy = 37, 47
    for y in range(dcy - 14, dcy + 15):
        for x in range(dcx - 14, dcx + 15):
            dist = abs(x - dcx) + abs(y - dcy)
            if dist <= 13:
                if dist >= 12:
                    put(master, mw, mh, x, y, WHITE)
                elif dist == 10:
                    put(master, mw, mh, x, y, DARK_GRAY)
                else:
                    put(master, mw, mh, x, y, BLACK)

    # Crisp "3x3" inside center diamond
    for i, ch in enumerate("3x3"):
        draw_bitmap(master, mw, mh, dcx - 5 + i * 4, dcy - 2, GLYPH_DIGITS_3X5[ch], col=WHITE, scale=1)

    master_build, master_glow = frame_build_and_glow(master, mw, mh)

    def slice_master(src: list[tuple[int, int, int, int]]) -> list[list[tuple[int, int, int, int]]]:
        slices = []
        for dy in range(3):
            for dx in range(3):
                fr = make_canvas(25, 35, TRANSPARENT)
                x0 = dx * 25
                if dy == 0:
                    # Top row preserves y=0..9 crown pixels and y=10..34 body
                    for y in range(35):
                        for x in range(25):
                            fr[y * 25 + x] = src[y * mw + (x0 + x)]
                else:
                    # Middle & bottom rows map master y=35..59 / 60..84 into frame y=10..34
                    y_src_base = 10 + dy * 25
                    for y in range(25):
                        for x in range(25):
                            fr[(y + 10) * 25 + x] = src[(y_src_base + y) * mw + (x0 + x)]
                slices.append(fr)
        return slices

    return (
        pack_strip(slice_master(master), 25, 35),
        pack_strip(slice_master(master_build), 25, 35),
        pack_strip(slice_master(master_glow), 25, 35),
    )


def pack_strip(frames: list[list[tuple[int, int, int, int]]], fw: int, fh: int) -> list[tuple[int, int, int, int]]:
    total_w = fw * len(frames)
    strip = make_canvas(total_w, fh, TRANSPARENT)
    for i, fr in enumerate(frames):
        x_off = i * fw
        for y in range(fh):
            for x in range(fw):
                strip[y * total_w + x_off + x] = fr[y * fw + x]
    return strip


def lift_25x25_to_25x35(frame: list[tuple[int, int, int, int]]) -> list[tuple[int, int, int, int]]:
    out = make_canvas(25, 35, TRANSPARENT)
    for y in range(25):
        for x in range(25):
            out[(y + 10) * 25 + x] = frame[y * 25 + x]
    return out


def main() -> None:
    OUT_DIR.mkdir(parents=True, exist_ok=True)

    # Remove old themed PNG assets so only placeholder templates remain
    for old_png in OUT_DIR.glob("*.png"):
        old_png.unlink()

    # Blank padding sprites for unused frame slots
    write_png(OUT_DIR / "blank_29x29.png", 29, 29, make_canvas(29, 29, TRANSPARENT))
    write_png(OUT_DIR / "blank_25x35.png", 25, 35, make_canvas(25, 35, TRANSPARENT))

    # 1. Landscape Tile (id=65)
    l_face = generate_landscape_card_face()
    l_land = generate_landscape_tile()
    l_build, l_glow = frame_build_and_glow(l_land, 25, 35)
    write_png(OUT_DIR / "landscape_card_face.png", 29, 29, l_face)
    write_png(OUT_DIR / "landscape_land.png", 25, 35, l_land)
    write_png(OUT_DIR / "landscape_land_build.png", 25, 35, l_build)
    write_png(OUT_DIR / "landscape_land_glow.png", 25, 35, l_glow)

    # 2. Road Tile (id=66) - 6 orientation frames matching Loop Hero road_img 0..5
    orientations = [
        ("W", "E"),  # 0: Horizontal
        ("N", "S"),  # 1: Vertical
        ("S", "E"),  # 2: Corner South-East
        ("S", "W"),  # 3: Corner South-West
        ("N", "E"),  # 4: Corner North-East
        ("N", "W"),  # 5: Corner North-West
    ]
    road_frames = [generate_road_frame_25x25(dirs) for dirs in orientations]
    road_build_frames = []
    road_glow_frames = []
    for fr in road_frames:
        b, g = frame_build_and_glow(fr, 25, 25)
        road_build_frames.append(b)
        road_glow_frames.append(g)

    r_face = generate_road_card_face()
    write_png(OUT_DIR / "road_card_face.png", 29, 29, r_face)
    write_png(OUT_DIR / "road_tile_6frames.png", 150, 25, pack_strip(road_frames, 25, 25))
    write_png(OUT_DIR / "road_build_6frames.png", 150, 25, pack_strip(road_build_frames, 25, 25))
    write_png(OUT_DIR / "road_glow_6frames.png", 150, 25, pack_strip(road_glow_frames, 25, 25))

    # Fallback 25x35 frame (frame 0) for s_lands / s_lands_build / s_lands_glow sync
    r_land = lift_25x25_to_25x35(road_frames[0])
    r_build, r_glow = frame_build_and_glow(r_land, 25, 35)
    write_png(OUT_DIR / "road_land.png", 25, 35, r_land)
    write_png(OUT_DIR / "road_land_build.png", 25, 35, r_build)
    write_png(OUT_DIR / "road_land_glow.png", 25, 35, r_glow)

    # 3. Cluster Tile (id=67) - combinable into 3x3 Mega Feature
    c_face = generate_cluster_card_face()
    c_land = generate_cluster_land_tile()
    c_build, c_glow = frame_build_and_glow(c_land, 25, 35)
    write_png(OUT_DIR / "cluster_card_face.png", 29, 29, c_face)
    write_png(OUT_DIR / "cluster_land.png", 25, 35, c_land)
    write_png(OUT_DIR / "cluster_land_build.png", 25, 35, c_build)
    write_png(OUT_DIR / "cluster_land_glow.png", 25, 35, c_glow)

    # 4. Mega Feature (id=68) - transformed 3x3 structure (9-slice strips + transparent fallbacks)
    write_png(OUT_DIR / "mega_card_face.png", 29, 29, generate_labeled_card_face("3", corner_diamonds=True))
    write_png(OUT_DIR / "mega_land.png", 25, 35, make_canvas(25, 35, TRANSPARENT))
    write_png(OUT_DIR / "mega_land_build.png", 25, 35, make_canvas(25, 35, TRANSPARENT))
    write_png(OUT_DIR / "mega_land_glow.png", 25, 35, make_canvas(25, 35, TRANSPARENT))
    m_norm, m_build, m_glow = generate_mega_feature_strips()
    write_png(OUT_DIR / "mega_feature_9frames.png", 225, 35, m_norm)
    write_png(OUT_DIR / "mega_feature_build_9frames.png", 225, 35, m_build)
    write_png(OUT_DIR / "mega_feature_glow_9frames.png", 225, 35, m_glow)

    # 5. Extra stress-test placeholders: Landscape 2..5 (ids=69..72)
    for num in ("2", "3", "4", "5"):
        lbl = f"L{num}"
        f = generate_labeled_card_face(lbl, corner_diamonds=False)
        t = generate_labeled_land_tile(lbl, inner_border_col=DARK_GRAY)
        b, g = frame_build_and_glow(t, 25, 35)
        write_png(OUT_DIR / f"land{num}_card_face.png", 29, 29, f)
        write_png(OUT_DIR / f"land{num}_land.png", 25, 35, t)
        write_png(OUT_DIR / f"land{num}_land_build.png", 25, 35, b)
        write_png(OUT_DIR / f"land{num}_land_glow.png", 25, 35, g)

    # 6. Extra stress-test placeholders: Special Tile 1..2 (ids=73..74)
    for num in ("1", "2"):
        lbl = f"S{num}"
        f = generate_labeled_card_face(lbl, corner_diamonds=True)
        t = generate_labeled_land_tile(lbl, inner_border_col=LIGHT_GRAY)
        b, g = frame_build_and_glow(t, 25, 35)
        write_png(OUT_DIR / f"spec{num}_card_face.png", 29, 29, f)
        write_png(OUT_DIR / f"spec{num}_land.png", 25, 35, t)
        write_png(OUT_DIR / f"spec{num}_land_build.png", 25, 35, b)
        write_png(OUT_DIR / f"spec{num}_land_glow.png", 25, 35, g)

    print(f"Generated placeholder PNG assets in {OUT_DIR}")


if __name__ == "__main__":
    main()
