#!/usr/bin/env python3
"""
Generate original, clean-room Android app icons, adaptive icon layers,
hero banner, emblem badge, and textured launch backdrop for FUEL Portable.

Zero external Python packages required (pure stdlib math + struct + zlib PNG).
"""

from __future__ import annotations

import math
import os
import struct
import time
import zlib


def write_png_rgba(path: str, width: int, height: int, rgba_rows: list[bytes]) -> None:
    os.makedirs(os.path.dirname(path), exist_ok=True)
    raw = b"".join(b"\x00" + row for row in rgba_rows)
    comp = zlib.compress(raw, level=6)

    def chunk(tag: bytes, data: bytes) -> bytes:
        crc = zlib.crc32(tag + data) & 0xFFFFFFFF
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", crc)

    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", comp) + chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


def clamp_u8(v: float) -> int:
    if v <= 0.0:
        return 0
    if v >= 255.0:
        return 255
    return int(v + 0.5)


def smoothstep(edge0: float, edge1: float, x: float) -> float:
    if edge0 == edge1:
        return 0.0
    t = (x - edge0) / (edge1 - edge0)
    if t <= 0.0:
        return 0.0
    if t >= 1.0:
        return 1.0
    return t * t * (3.0 - 2.0 * t)


def sd_rounded_box(px: float, py: float, bx: float, by: float, rad: float) -> float:
    qx = abs(px) - bx + rad
    qy = abs(py) - by + rad
    ox = max(qx, 0.0)
    oy = max(qy, 0.0)
    return math.hypot(ox, oy) + min(max(qx, qy), 0.0) - rad


def sd_segment(px: float, py: float, ax: float, ay: float, bx: float, by: float) -> float:
    pax, pay = px - ax, py - ay
    bax, bay = bx - ax, by - ay
    denom = bax * bax + bay * bay
    h = 0.0 if denom <= 1e-9 else max(0.0, min(1.0, (pax * bax + pay * bay) / denom))
    return math.hypot(pax - bax * h, pay - bay * h)


def render_emblem_sample(nx: float, ny: float, adaptive_fg: bool, round_mask: bool) -> tuple[int, int, int, int]:
    """Evaluate normalized [-1, 1] x [-1, 1] pixel of FUEL Portable crest."""
    r = math.hypot(nx, ny)
    bg_alpha = 1.0
    if round_mask:
        bg_alpha = 1.0 - smoothstep(0.94, 0.98, r)
    elif not adaptive_fg:
        d_box = sd_rounded_box(nx, ny, 0.95, 0.95, 0.24)
        bg_alpha = 1.0 - smoothstep(-0.02, 0.02, d_box)

    if adaptive_fg:
        scale = 1.48  # Keep crest safely inside 66/108 adaptive safe zone
        sx, sy = nx * scale, ny * scale
    else:
        sx, sy = nx, ny

    sr = math.hypot(sx, sy)
    # Brushed carbon + warm core glow
    glow = math.exp(-sr * sr * 3.1)
    grain = ((math.sin(sx * 42.0 + sy * 42.0) * 0.5 + 0.5) * 8.0) - 4.0
    br = 12.0 + 30.0 * glow + grain * 0.5
    bg = 16.0 + 18.0 * glow + grain * 0.5
    bb = 24.0 + 12.0 * glow + grain * 0.6

    # Outer metallic titanium ring + inner glowing amber ring
    ring_outer = 1.0 - smoothstep(0.035, 0.065, abs(sr - 0.72))
    ring_inner = 1.0 - smoothstep(0.018, 0.042, abs(sr - 0.63))
    spec = max(0.0, (-sx * 0.6 - sy * 0.8) * 0.5 + 0.5)
    if ring_outer > 0.01:
        t = ring_outer
        mr = 72.0 + 125.0 * spec
        mg = 85.0 + 120.0 * spec
        mb = 104.0 + 125.0 * spec
        br = br * (1.0 - t) + mr * t
        bg = bg * (1.0 - t) + mg * t
        bb = bb * (1.0 - t) + mb * t
    if ring_inner > 0.01:
        t = ring_inner
        br = br * (1.0 - t) + 245.0 * t
        bg = bg * (1.0 - t) + 148.0 * t
        bb = bb * (1.0 - t) + 32.0 * t

    # Stylized motorsport twin-wing / 'F' turbine emblem
    d_stem = sd_segment(sx, sy, -0.22, -0.34, -0.30, 0.36) - 0.075
    d_top = sd_segment(sx, sy, -0.22, -0.34, 0.34, -0.34) - 0.070
    d_mid = sd_segment(sx, sy, -0.25, -0.02, 0.20, -0.02) - 0.062
    d_arc = sd_segment(sx, sy, -0.08, 0.24, 0.34, -0.10) - 0.032
    d_f = min(d_stem, d_top, d_mid)

    f_cov = 1.0 - smoothstep(-0.02, 0.02, d_f)
    arc_cov = 1.0 - smoothstep(-0.015, 0.015, d_arc)

    if arc_cov > 0.01:
        br = br * (1.0 - arc_cov) + 56.0 * arc_cov
        bg = bg * (1.0 - arc_cov) + 189.0 * arc_cov
        bb = bb * (1.0 - arc_cov) + 248.0 * arc_cov

    if f_cov > 0.01:
        # Vertical metallic-amber gradient inside the F emblem
        v = max(0.0, min(1.0, (sy + 0.40) / 0.80))
        fr = 255.0 - 20.0 * v
        fg = 224.0 - 115.0 * v
        fb = 110.0 - 92.0 * v
        br = br * (1.0 - f_cov) + fr * f_cov
        bg = bg * (1.0 - f_cov) + fg * f_cov
        bb = bb * (1.0 - f_cov) + fb * f_cov

    if adaptive_fg:
        # Transparent outside outer ring/emblem so launcher adapts clean background
        fg_alpha = max(
            1.0 - smoothstep(0.70, 0.78, sr),
            ring_outer,
            ring_inner,
            f_cov,
            arc_cov,
        )
        # Blend only subtle inner disc + crest
        if sr > 0.77 and max(ring_outer, ring_inner, f_cov, arc_cov) < 0.02:
            return (0, 0, 0, 0)
        return (clamp_u8(br), clamp_u8(bg), clamp_u8(bb), clamp_u8(fg_alpha * 255.0))

    return (clamp_u8(br), clamp_u8(bg), clamp_u8(bb), clamp_u8(bg_alpha * 255.0))


def generate_icon_png(path: str, size: int, adaptive_fg: bool = False, round_mask: bool = False) -> None:
    rows: list[bytes] = []
    inv = 2.0 / float(size)
    for y in range(size):
        row = bytearray(size * 4)
        ny = (y + 0.5) * inv - 1.0
        for x in range(size):
            nx = (x + 0.5) * inv - 1.0
            r, g, b, a = render_emblem_sample(nx, ny, adaptive_fg, round_mask)
            idx = x * 4
            row[idx] = r
            row[idx + 1] = g
            row[idx + 2] = b
            row[idx + 3] = a
        rows.append(bytes(row))
    write_png_rgba(path, size, size, rows)


def generate_hero_banner(path: str, width: int = 1200, height: int = 360) -> None:
    rows: list[bytes] = []
    for y in range(height):
        row = bytearray(width * 4)
        vy = (y / float(height - 1)) * 2.0 - 1.0
        for x in range(width):
            vx = (x / float(width - 1)) * 2.0 - 1.0
            # Diagonal carbon-fiber micro-weave + amber turbo arc
            weave = ((x // 4 + y // 4) % 2) * 5 + (((x - y) // 8) % 2) * 4
            dx = vx + 0.42
            dy = vy * 0.65
            rad = math.hypot(dx, dy)
            glow = math.exp(-rad * rad * 4.5)
            arc = math.exp(-abs(rad - 0.52) * 32.0)
            cyan_arc = math.exp(-abs(vx * 0.5 - vy * 0.8 + 0.15) * 18.0) * max(0.0, 1.0 - abs(vx))
            horizon = math.exp(-abs(vy - 0.52) * 28.0)

            r = 14.0 + weave + 145.0 * glow + 215.0 * arc + 190.0 * horizon
            g = 19.0 + weave + 68.0 * glow + 118.0 * arc + 95.0 * horizon + 95.0 * cyan_arc
            b = 29.0 + weave * 1.2 + 25.0 * glow + 22.0 * arc + 30.0 * horizon + 150.0 * cyan_arc

            # Border hairline
            if x < 3 or x >= width - 3 or y < 3 or y >= height - 3:
                r, g, b = 232.0, 106.0, 23.0

            idx = x * 4
            row[idx] = clamp_u8(r)
            row[idx + 1] = clamp_u8(g)
            row[idx + 2] = clamp_u8(b)
            row[idx + 3] = 255
        rows.append(bytes(row))
    write_png_rgba(path, width, height, rows)


def generate_splash_bg(path: str, width: int = 1920, height: int = 1200) -> None:
    """Fast scanline-assisted textured obsidian/carbon studio backdrop."""
    rows: list[bytes] = []
    cx_lut = [((x / float(width - 1)) * 2.0 - 1.0) ** 2 for x in range(width)]
    tex_lut = [(((x * 37) ^ (x * 17)) & 7) - 3 for x in range(width)]
    for y in range(height):
        row = bytearray(width * 4)
        ny = (y / float(height - 1)) * 2.0 - 1.0
        ny2 = ny * ny
        grid_y = 6 if (y % 48) < 2 else 0
        row_seed = ((y * 53) & 7) - 3
        for x in range(width):
            dist2 = cx_lut[x] * 0.65 + ny2 * 0.85
            vig = math.exp(-dist2 * 1.35)
            grain = ((tex_lut[x] + row_seed) & 7) - 3
            grid = grid_y if (x % 48) >= 2 else 6
            # Subtle warm top-right amber bloom + cool bottom-left steel sheen
            amber = max(0.0, 1.0 - math.hypot((x / float(width)) - 0.85, (y / float(height)) - 0.15) * 1.4)
            steel = max(0.0, 1.0 - math.hypot((x / float(width)) - 0.18, (y / float(height)) - 0.82) * 1.3)

            r = 9.0 + 9.0 * vig + 38.0 * (amber ** 2) + 8.0 * steel + grid + grain
            g = 13.0 + 11.0 * vig + 19.0 * (amber ** 2) + 18.0 * steel + grid + grain
            b = 20.0 + 16.0 * vig + 6.0 * (amber ** 2) + 32.0 * steel + grid * 1.3 + grain

            idx = x * 4
            row[idx] = clamp_u8(r)
            row[idx + 1] = clamp_u8(g)
            row[idx + 2] = clamp_u8(b)
            row[idx + 3] = 255
        rows.append(bytes(row))
    write_png_rgba(path, width, height, rows)


def main() -> None:
    t0 = time.monotonic()
    res_dir = os.path.join("android", "app", "src", "main", "res")

    densities = [
        ("mipmap-mdpi", 48),
        ("mipmap-hdpi", 72),
        ("mipmap-xhdpi", 96),
        ("mipmap-xxhdpi", 144),
        ("mipmap-xxxhdpi", 192),
    ]
    for folder, px in densities:
        generate_icon_png(os.path.join(res_dir, folder, "ic_launcher.png"), px, adaptive_fg=False, round_mask=False)
        generate_icon_png(os.path.join(res_dir, folder, "ic_launcher_round.png"), px, adaptive_fg=False, round_mask=True)

    generate_icon_png(
        os.path.join(res_dir, "mipmap-xxxhdpi", "ic_launcher_foreground.png"),
        432,
        adaptive_fg=True,
        round_mask=False,
    )
    generate_icon_png(
        os.path.join(res_dir, "drawable-nodpi", "fuel_emblem_badge.png"),
        512,
        adaptive_fg=False,
        round_mask=True,
    )
    generate_hero_banner(os.path.join(res_dir, "drawable-nodpi", "fuel_hero_banner.png"), 1200, 360)
    generate_splash_bg(os.path.join(res_dir, "drawable-nodpi", "fuel_splash_bg.png"), 1920, 1200)
    print(f"Generated Android icons, banner, emblem & splash backdrop cleanly in {time.monotonic() - t0:.2f}s")


if __name__ == "__main__":
    main()
