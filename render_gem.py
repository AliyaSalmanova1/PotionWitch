#!/usr/bin/env python3
"""
render_gem.py - Software 3D gem renderer for Match 3 texture atlas frames.

Renders a faceted gemstone using a pure-Python software rasterizer.
Produces 8 Y-rotation frames per color for smooth rotation animation.
The geometry, camera, and lighting are deterministic.

No external dependencies -- uses only Python standard library (struct, zlib, math).

Usage:
    python render_gem.py --color ruby --frame 0 --output gem.png
    python render_gem.py --color emerald --frame 3 --size 128
    python render_gem.py --all --output-dir assets/images
"""

import argparse
import math
import struct
import sys
import zlib
from pathlib import Path

# ---------------------------------------------------------------------------
# Color definitions (HSL)
# ---------------------------------------------------------------------------

GEM_COLORS = {
    "red":    {"h": 0,   "s": 0.85, "l": 0.50, "type": "ruby"},
    "blue":   {"h": 220, "s": 0.80, "l": 0.50, "type": "sapphire"},
    "green":  {"h": 140, "s": 0.70, "l": 0.45, "type": "emerald"},
    "yellow": {"h": 52,  "s": 0.95, "l": 0.52, "type": "topaz"},
    "purple": {"h": 280, "s": 0.60, "l": 0.50, "type": "amethyst"},
    "orange": {"h": 15,  "s": 0.95, "l": 0.45, "type": "citrine"},
}

ROTATION_FRAMES = list(range(8))
# Wiggle: sinusoidal X-rotation tilt so the gem rocks side-to-side,
# showing different facet angles.  The 8 frames sample one full
# sine cycle so the animation loops seamlessly.
WIGGLE_AMPLITUDE = 0.35   # Max tilt in radians (~20 degrees)

# ---------------------------------------------------------------------------
# Vector math
# ---------------------------------------------------------------------------

def vec_sub(a, b):
    return (a[0]-b[0], a[1]-b[1], a[2]-b[2])

def vec_add(a, b):
    return (a[0]+b[0], a[1]+b[1], a[2]+b[2])

def vec_scale(v, s):
    return (v[0]*s, v[1]*s, v[2]*s)

def vec_dot(a, b):
    return a[0]*b[0] + a[1]*b[1] + a[2]*b[2]

def vec_cross(a, b):
    return (a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0])

def vec_normalize(v):
    l = math.sqrt(v[0]**2 + v[1]**2 + v[2]**2)
    return (v[0]/l, v[1]/l, v[2]/l) if l > 0 else (0, 0, 1)

def vec_length(v):
    return math.sqrt(v[0]**2 + v[1]**2 + v[2]**2)

# ---------------------------------------------------------------------------
# Color conversion
# ---------------------------------------------------------------------------

def hsl_to_rgb(h, s, l):
    """Convert HSL (h in degrees, s and l in 0-1) to RGB (0-1)."""
    h /= 360.0
    if s == 0:
        return (l, l, l)
    def hue2rgb(p, q, t):
        if t < 0: t += 1
        if t > 1: t -= 1
        if t < 1/6: return p + (q - p) * 6 * t
        if t < 1/2: return q
        if t < 2/3: return p + (q - p) * (2/3 - t) * 6
        return p
    q = l * (1 + s) if l < 0.5 else l + s - l * s
    p = 2 * l - q
    return (hue2rgb(p, q, h + 1/3), hue2rgb(p, q, h), hue2rgb(p, q, h - 1/3))

# ---------------------------------------------------------------------------
# Gem geometry builder
# ---------------------------------------------------------------------------

def build_gem(subdivisions=3):
    """Build a faceted gemstone as a list of triangular facets."""
    facets = []
    rings = subdivisions + 2
    segments = 8 + subdivisions * 4

    crown_angle = math.pi * 0.28
    pavilion_angle = math.pi * 0.42
    table_radius = 0.35
    girdle_radius = 1.0

    crown_height = (girdle_radius - table_radius) * math.tan(crown_angle) * 0.50
    pavilion_depth = girdle_radius * math.tan(pavilion_angle) * 0.30

    girdle_y = 0.0
    table_y = girdle_y + crown_height
    culet_y = girdle_y - pavilion_depth

    # Table facet
    table_verts = []
    for i in range(segments):
        a = (i / segments) * math.pi * 2
        table_verts.append((math.cos(a) * table_radius, table_y, math.sin(a) * table_radius))
    for i in range(1, segments - 1):
        facets.append({"verts": [table_verts[0], table_verts[i], table_verts[i+1]], "zone": "table"})

    # Crown facets
    crown_rings = max(2, int(rings * 0.4))
    for r in range(crown_rings):
        t0 = r / crown_rings
        t1 = (r + 1) / crown_rings
        r0 = table_radius + (girdle_radius - table_radius) * t0
        r1 = table_radius + (girdle_radius - table_radius) * t1
        y0 = table_y - (table_y - girdle_y) * t0
        y1 = table_y - (table_y - girdle_y) * t1
        for s in range(segments):
            a0 = (s / segments) * math.pi * 2
            a1 = ((s + 1) / segments) * math.pi * 2
            v00 = (math.cos(a0)*r0, y0, math.sin(a0)*r0)
            v10 = (math.cos(a1)*r0, y0, math.sin(a1)*r0)
            v01 = (math.cos(a0)*r1, y1, math.sin(a0)*r1)
            v11 = (math.cos(a1)*r1, y1, math.sin(a1)*r1)
            facets.append({"verts": [v00, v10, v11], "zone": "crown"})
            facets.append({"verts": [v00, v11, v01], "zone": "crown"})

    # Pavilion facets
    pav_rings = max(2, int(rings * 0.6))
    for r in range(pav_rings):
        t0 = r / pav_rings
        t1 = (r + 1) / pav_rings
        r0 = girdle_radius * (1 - t0)
        r1 = girdle_radius * (1 - t1)
        y0 = girdle_y - (girdle_y - culet_y) * t0
        y1 = girdle_y - (girdle_y - culet_y) * t1
        for s in range(segments):
            a0 = (s / segments) * math.pi * 2
            a1 = ((s + 1) / segments) * math.pi * 2
            v00 = (math.cos(a0)*r0, y0, math.sin(a0)*r0)
            v10 = (math.cos(a1)*r0, y0, math.sin(a1)*r0)
            v01 = (math.cos(a0)*r1, y1, math.sin(a0)*r1)
            v11 = (math.cos(a1)*r1, y1, math.sin(a1)*r1)
            if r1 < 0.01:
                culet = (0, culet_y, 0)
                facets.append({"verts": [v00, v10, culet], "zone": "pavilion"})
            else:
                facets.append({"verts": [v00, v10, v11], "zone": "pavilion"})
                facets.append({"verts": [v00, v11, v01], "zone": "pavilion"})

    return facets


# ---------------------------------------------------------------------------
# 3D projection and transforms
# ---------------------------------------------------------------------------

def rotate_y(p, angle):
    """Rotate point around Y axis."""
    c, s = math.cos(angle), math.sin(angle)
    return (p[0]*c - p[2]*s, p[1], p[0]*s + p[2]*c)

def rotate_x(p, angle):
    """Rotate point around X axis."""
    c, s = math.cos(angle), math.sin(angle)
    return (p[0], p[1]*c - p[2]*s, p[1]*s + p[2]*c)

def rotate_z(p, angle):
    """Rotate point around Z axis (screen-space roll)."""
    c, s = math.cos(angle), math.sin(angle)
    return (p[0]*c - p[1]*s, p[0]*s + p[1]*c, p[2])

def project_point(p, rot_x, rot_y, zoom, rot_z=0.0):
    """Project a 3D point to 2D screen coordinates. Returns (sx, sy, z)."""
    p = rotate_y(p, rot_y)
    p = rotate_x(p, rot_x)
    if rot_z != 0.0:
        p = rotate_z(p, rot_z)
    s = zoom / (3.0 + p[2])
    return (p[0] * s, -p[1] * s, p[2])

def compute_normal(verts):
    """Compute face normal from triangle vertices."""
    e1 = vec_sub(verts[1], verts[0])
    e2 = vec_sub(verts[2], verts[0])
    return vec_normalize(vec_cross(e1, e2))

def centroid(verts):
    """Compute centroid of a list of vertices."""
    n = len(verts)
    return (sum(v[0] for v in verts)/n, sum(v[1] for v in verts)/n, sum(v[2] for v in verts)/n)

def rotate_normal(normal, rot_x, rot_y, rot_z=0.0):
    """Rotate a normal vector by the same rotation as the geometry."""
    n = rotate_y(normal, rot_y)
    n = rotate_x(n, rot_x)
    if rot_z != 0.0:
        n = rotate_z(n, rot_z)
    return n

# ---------------------------------------------------------------------------
# Triangle rasterizer
# ---------------------------------------------------------------------------

def rasterize_triangle(p0, p1, p2, width, height, color, alpha, framebuf, zbuf):
    """Rasterize a filled triangle into the framebuffer with z-buffering.

    p0, p1, p2: screen-space (sx, sy, z) tuples
    color: (r, g, b) floats 0-1
    alpha: float 0-1
    framebuf: list of (r, g, b, a) tuples, length width*height
    zbuf: list of floats, length width*height
    """
    cx, cy = width / 2.0, height / 2.0
    # Convert to pixel coords
    x0, y0, z0 = p0[0] + cx, p0[1] + cy, p0[2]
    x1, y1, z1 = p1[0] + cx, p1[1] + cy, p1[2]
    x2, y2, z2 = p2[0] + cx, p2[1] + cy, p2[2]

    # Bounding box
    min_x = max(0, int(math.floor(min(x0, x1, x2))))
    max_x = min(width - 1, int(math.ceil(max(x0, x1, x2))))
    min_y = max(0, int(math.floor(min(y0, y1, y2))))
    max_y = min(height - 1, int(math.ceil(max(y0, y1, y2))))

    # Edge function denominator
    denom = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2)
    if abs(denom) < 1e-10:
        return

    inv_denom = 1.0 / denom

    for py in range(min_y, max_y + 1):
        for px in range(min_x, max_x + 1):
            # Barycentric coordinates
            w0 = ((y1 - y2) * (px - x2) + (x2 - x1) * (py - y2)) * inv_denom
            w1 = ((y2 - y0) * (px - x2) + (x0 - x2) * (py - y2)) * inv_denom
            w2 = 1.0 - w0 - w1

            if w0 >= -0.001 and w1 >= -0.001 and w2 >= -0.001:
                z = w0 * z0 + w1 * z1 + w2 * z2
                idx = py * width + px
                if z > zbuf[idx]:  # closer to camera = larger z in our projection
                    zbuf[idx] = z
                    # Alpha blend
                    if alpha >= 0.99:
                        framebuf[idx] = (
                            min(255, max(0, int(color[0] * 255))),
                            min(255, max(0, int(color[1] * 255))),
                            min(255, max(0, int(color[2] * 255))),
                            255
                        )
                    else:
                        old = framebuf[idx]
                        a = alpha
                        r = int(color[0] * 255 * a + old[0] * (1 - a))
                        g = int(color[1] * 255 * a + old[1] * (1 - a))
                        b = int(color[2] * 255 * a + old[2] * (1 - a))
                        new_a = int(a * 255 + old[3] * (1 - a))
                        framebuf[idx] = (
                            min(255, max(0, r)),
                            min(255, max(0, g)),
                            min(255, max(0, b)),
                            min(255, max(0, new_a))
                        )

# ---------------------------------------------------------------------------
# Gem renderer
# ---------------------------------------------------------------------------

def render_gem(color_name="red", frame_index=0, size=64, rot_x=0.75,
               subdivisions=1, bg_color=(0, 0, 0, 255)):
    """Render a gem to an RGBA pixel buffer at a given rotation frame.

    Returns a list of (r, g, b, a) tuples, length size*size.
    """
    col = GEM_COLORS[color_name]
    base_r, base_g, base_b = hsl_to_rgb(col["h"], col["s"], col["l"])

    # Compute wiggle: sinusoidal Z-rotation (screen-space roll) so the
    # gem tilts side-to-side as seen by the viewer.  This is the most
    # visually obvious wiggle because it moves the silhouette.
    t = frame_index / len(ROTATION_FRAMES)  # 0.0 to 0.875
    z_wiggle = WIGGLE_AMPLITUDE * math.sin(2 * math.pi * t)
    actual_rot_x = rot_x
    rot_y = 0.35  # Fixed slight Y offset for visual interest

    facets = build_gem(subdivisions)
    zoom = size * 1.05  # Fill most of the cell

    # Initialize framebuffer and z-buffer
    framebuf = [bg_color] * (size * size)
    zbuf = [-999.0] * (size * size)

    light_dir = vec_normalize((0.2, 1.0, 0.3))
    light_dir2 = vec_normalize((-0.3, 0.8, -0.5))
    light_dir3 = vec_normalize((-0.6, 1.0, 0.7))
    light_dir4 = vec_normalize((0.8, 1.0, -0.4))
    view_dir = (0, 0, 1)

    # Project and sort facets
    projected = []
    for idx, f in enumerate(facets):
        verts = f["verts"]
        proj = [project_point(v, actual_rot_x, rot_y, zoom, z_wiggle) for v in verts]
        c = centroid(proj)
        normal = compute_normal(verts)
        rot_normal = rotate_normal(normal, actual_rot_x, rot_y, z_wiggle)

        projected.append({
            "proj": proj, "z": c[2], "zone": f["zone"],
            "rot_normal": rot_normal, "idx": idx
        })

    # Sort back-to-front (painter's algorithm)
    projected.sort(key=lambda f: f["z"])

    for f in projected:
        rot_normal = f["rot_normal"]

        # Lighting
        diff1 = max(0, vec_dot(rot_normal, light_dir))
        diff2 = max(0, vec_dot(rot_normal, light_dir2)) * 0.4
        diff3 = max(0, vec_dot(rot_normal, light_dir3)) * 0.3
        diff4 = max(0, vec_dot(rot_normal, light_dir4)) * 0.3
        ambient = 0.40

        half_vec = vec_normalize(vec_add(light_dir, view_dir))
        spec = max(0, vec_dot(rot_normal, half_vec)) ** 40 * 0.8
        half_vec2 = vec_normalize(vec_add(light_dir2, view_dir))
        spec2 = max(0, vec_dot(rot_normal, half_vec2)) ** 30 * 0.3
        half_vec3 = vec_normalize(vec_add(light_dir3, view_dir))
        spec3 = max(0, vec_dot(rot_normal, half_vec3)) ** 35 * 0.25
        half_vec4 = vec_normalize(vec_add(light_dir4, view_dir))
        spec4 = max(0, vec_dot(rot_normal, half_vec4)) ** 35 * 0.25

        intensity = ambient + diff1 + diff2 + diff3 + diff4
        r = min(1.0, max(0.0, base_r * intensity + spec + spec2 + spec3 + spec4))
        g = min(1.0, max(0.0, base_g * intensity + spec + spec2 + spec3 + spec4))
        b = min(1.0, max(0.0, base_b * intensity + spec + spec2 + spec3 + spec4))

        rasterize_triangle(
            f["proj"][0], f["proj"][1], f["proj"][2],
            size, size, (r, g, b), 1.0, framebuf, zbuf
        )

    return framebuf






# ---------------------------------------------------------------------------
# PNG writer
# ---------------------------------------------------------------------------

def png_chunk(chunk_type: bytes, data: bytes) -> bytes:
    chunk = chunk_type + data
    crc = struct.pack(">I", zlib.crc32(chunk) & 0xFFFFFFFF)
    return struct.pack(">I", len(data)) + chunk + crc


def write_rgba_png(pixels, width, height, path):
    """Write RGBA pixel data as a PNG file."""
    raw = bytearray()
    for y in range(height):
        raw.append(0)  # filter: None
        for x in range(width):
            r, g, b, a = pixels[y * width + x]
            raw.extend((r, g, b, a))
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
        f.write(png_chunk(b"IHDR", ihdr))
        f.write(png_chunk(b"IDAT", zlib.compress(bytes(raw), 9)))
        f.write(png_chunk(b"IEND", b""))


# ---------------------------------------------------------------------------
# Atlas stitcher
# ---------------------------------------------------------------------------

def stitch_atlas(frames_dir, output_path, frame_size=64):
    """Stitch all gem frames into a 512x384 atlas (8 cols x 6 rows)."""
    colors = ["red", "blue", "green", "yellow", "purple", "orange"]
    atlas_w = 8 * frame_size
    atlas_h = 6 * frame_size
    canvas = [(0, 0, 0, 0)] * (atlas_w * atlas_h)

    composited = 0
    for row, color in enumerate(colors):
        for col, frame_idx in enumerate(ROTATION_FRAMES):
            fname = f"{color}_rot{frame_idx}.png"
            fpath = frames_dir / fname
            if not fpath.exists():
                print(f"  Warning: Missing {fname}")
                continue
            pixels = _read_simple_rgba_png(fpath, frame_size)
            if pixels is None:
                continue
            for py in range(frame_size):
                for px in range(frame_size):
                    src = pixels[py * frame_size + px]
                    dx = col * frame_size + px
                    dy = row * frame_size + py
                    canvas[dy * atlas_w + dx] = src
            composited += 1

    write_rgba_png(canvas, atlas_w, atlas_h, output_path)
    print(f"  Atlas: {output_path.name} ({atlas_w}x{atlas_h}, {composited}/48 frames)")


def _read_simple_rgba_png(path, expected_size):
    """Read a simple RGBA PNG written by our own writer. Returns pixel list or None."""
    try:
        with open(path, "rb") as f:
            sig = f.read(8)
            if sig != b"\x89PNG\r\n\x1a\n":
                return None
            width = height = 0
            idat_chunks = []
            while True:
                header = f.read(8)
                if len(header) < 8:
                    break
                length = struct.unpack(">I", header[:4])[0]
                ct = header[4:8]
                data = f.read(length)
                f.read(4)
                if ct == b"IHDR":
                    width, height = struct.unpack(">II", data[:8])
                elif ct == b"IDAT":
                    idat_chunks.append(data)
                elif ct == b"IEND":
                    break
            raw = zlib.decompress(b"".join(idat_chunks))
            pixels = []
            stride = width * 4
            offset = 0
            for _ in range(height):
                offset += 1  # skip filter byte
                for x in range(width):
                    r = raw[offset]; g = raw[offset+1]; b = raw[offset+2]; a = raw[offset+3]
                    pixels.append((r, g, b, a))
                    offset += 4
            return pixels
    except Exception as e:
        print(f"  Warning: Failed to read {path}: {e}")
        return None


# ---------------------------------------------------------------------------
# CLI
# ---------------------------------------------------------------------------

# ---------------------------------------------------------------------------
# Tiny bitmap font (5x7 glyphs, uppercase + digits + underscore)
# ---------------------------------------------------------------------------

_FONT_GLYPHS = {
    'A': ["01110","10001","10001","11111","10001","10001","10001"],
    'B': ["11110","10001","10001","11110","10001","10001","11110"],
    'C': ["01110","10001","10000","10000","10000","10001","01110"],
    'D': ["11110","10001","10001","10001","10001","10001","11110"],
    'E': ["11111","10000","10000","11110","10000","10000","11111"],
    'F': ["11111","10000","10000","11110","10000","10000","10000"],
    'G': ["01110","10001","10000","10111","10001","10001","01110"],
    'H': ["10001","10001","10001","11111","10001","10001","10001"],
    'I': ["01110","00100","00100","00100","00100","00100","01110"],
    'J': ["00111","00010","00010","00010","00010","10010","01100"],
    'K': ["10001","10010","10100","11000","10100","10010","10001"],
    'L': ["10000","10000","10000","10000","10000","10000","11111"],
    'M': ["10001","11011","10101","10101","10001","10001","10001"],
    'N': ["10001","10001","11001","10101","10011","10001","10001"],
    'O': ["01110","10001","10001","10001","10001","10001","01110"],
    'P': ["11110","10001","10001","11110","10000","10000","10000"],
    'Q': ["01110","10001","10001","10001","10101","10010","01101"],
    'R': ["11110","10001","10001","11110","10100","10010","10001"],
    'S': ["01110","10001","10000","01110","00001","10001","01110"],
    'T': ["11111","00100","00100","00100","00100","00100","00100"],
    'U': ["10001","10001","10001","10001","10001","10001","01110"],
    'V': ["10001","10001","10001","10001","01010","01010","00100"],
    'W': ["10001","10001","10001","10101","10101","10101","01010"],
    'X': ["10001","10001","01010","00100","01010","10001","10001"],
    'Y': ["10001","10001","01010","00100","00100","00100","00100"],
    'Z': ["11111","00001","00010","00100","01000","10000","11111"],
    '0': ["01110","10001","10011","10101","11001","10001","01110"],
    '1': ["00100","01100","00100","00100","00100","00100","01110"],
    '2': ["01110","10001","00001","00110","01000","10000","11111"],
    '3': ["01110","10001","00001","00110","00001","10001","01110"],
    '4': ["00010","00110","01010","10010","11111","00010","00010"],
    '5': ["11111","10000","11110","00001","00001","10001","01110"],
    '6': ["01110","10001","10000","11110","10001","10001","01110"],
    '7': ["11111","00001","00010","00100","01000","01000","01000"],
    '8': ["01110","10001","10001","01110","10001","10001","01110"],
    '9': ["01110","10001","10001","01111","00001","10001","01110"],
    ' ': ["00000","00000","00000","00000","00000","00000","00000"],
    '_': ["00000","00000","00000","00000","00000","00000","11111"],
}

def _draw_text(canvas, canvas_w, canvas_h, text, x, y, color=(200, 200, 200, 255), scale=1):
    """Draw text onto a pixel canvas using the tiny bitmap font."""
    text = text.upper()
    cx = x
    for ch in text:
        glyph = _FONT_GLYPHS.get(ch)
        if glyph is None:
            cx += 6 * scale
            continue
        for gy, row in enumerate(glyph):
            for gx, bit in enumerate(row):
                if bit == '1':
                    for sy in range(scale):
                        for sx in range(scale):
                            px = cx + gx * scale + sx
                            py = y + gy * scale + sy
                            if 0 <= px < canvas_w and 0 <= py < canvas_h:
                                canvas[py * canvas_w + px] = color
        cx += 6 * scale


def render_debug_atlas(frames_dir, output_path, frame_size=64):
    """Render a labeled debug atlas with color names on the left and frame indices on top."""
    colors = ["red", "blue", "green", "yellow", "purple", "orange"]
    label_left_w = 60
    label_top_h = 16
    padding = 2

    atlas_w = label_left_w + 8 * frame_size
    atlas_h = label_top_h + 6 * frame_size

    canvas = [(20, 20, 30, 255)] * (atlas_w * atlas_h)

    # Draw top labels (frame indices)
    for col, frame_idx in enumerate(ROTATION_FRAMES):
        tx = label_left_w + col * frame_size + padding
        _draw_text(canvas, atlas_w, atlas_h, str(frame_idx), tx, 3, color=(180, 180, 200, 255), scale=1)

    # Draw left labels and composite frames
    for row, color in enumerate(colors):
        ly = label_top_h + row * frame_size + frame_size // 2 - 3
        col_info = GEM_COLORS[color]
        cr, cg, cb = hsl_to_rgb(col_info["h"], col_info["s"], min(0.75, col_info["l"] + 0.2))
        label_color = (int(cr * 255), int(cg * 255), int(cb * 255), 255)
        _draw_text(canvas, atlas_w, atlas_h, color, 3, ly, color=label_color, scale=1)

        for col_idx, frame_idx in enumerate(ROTATION_FRAMES):
            fname = f"{color}_rot{frame_idx}.png"
            fpath = frames_dir / fname
            if not fpath.exists():
                continue
            pixels = _read_simple_rgba_png(fpath, frame_size)
            if pixels is None:
                continue
            for py in range(frame_size):
                for px in range(frame_size):
                    src = pixels[py * frame_size + px]
                    if src[3] > 10:
                        dx = label_left_w + col_idx * frame_size + px
                        dy = label_top_h + row * frame_size + py
                        canvas[dy * atlas_w + dx] = src

    write_rgba_png(canvas, atlas_w, atlas_h, output_path)
    print(f"  Debug atlas: {output_path.name} ({atlas_w}x{atlas_h})")


def main():
    parser = argparse.ArgumentParser(description="Render 3D gem sprites for Match 3 texture atlas")
    parser.add_argument("--color", choices=list(GEM_COLORS.keys()), default="red",
                        help="Gem color (default: red)")
    parser.add_argument("--frame", type=int, default=0, choices=range(8),
                        help="Rotation frame index 0-7 (default: 0)")
    parser.add_argument("--size", type=int, default=64, help="Output image size in pixels (default: 64)")
    parser.add_argument("--output", type=Path, default=None, help="Output PNG path")
    parser.add_argument("--rot-x", type=float, default=0.75, help="X rotation in radians (default: 0.75, angled side view)")
    parser.add_argument("--subdivisions", type=int, default=1, help="Gem detail level 1-6 (default: 1)")
    parser.add_argument("--bg", choices=["black", "transparent"], default="black",
                        help="Background color (default: black)")
    parser.add_argument("--all", action="store_true",
                        help="Render all 48 frames (6 colors x 8 rotation frames) and stitch atlas")
    parser.add_argument("--output-dir", type=Path, default=None,
                        help="Output directory for --all mode (default: assets/images)")
    args = parser.parse_args()

    bg = (0, 0, 0, 255) if args.bg == "black" else (0, 0, 0, 0)

    if args.all:
        out_dir = args.output_dir or (Path(__file__).parent / "assets" / "images")
        out_dir.mkdir(parents=True, exist_ok=True)
        print(f"Rendering all 48 gem frames at {args.size}x{args.size}...\n")

        total = 0
        for color in GEM_COLORS:
            for frame_idx in ROTATION_FRAMES:
                fname = f"{color}_rot{frame_idx}.png"
                out_path = out_dir / fname
                print(f"  {fname}...", end=" ", flush=True)
                pixels = render_gem(color, frame_idx, args.size, args.rot_x,
                                    args.subdivisions, bg)
                write_rgba_png(pixels, args.size, args.size, out_path)
                print("OK")
                total += 1

        print(f"\n  Rendered {total} frames to {out_dir}")

        # Stitch atlas
        print(f"\nStitching atlas...")
        atlas_path = out_dir / "gems_atlas.png"
        stitch_atlas(out_dir, atlas_path, args.size)

        # Debug labeled atlas
        debug_path = out_dir / "debug.png"
        render_debug_atlas(out_dir, debug_path, args.size)
        print("Done.")

    else:
        out_path = args.output or Path(f"{args.color}_rot{args.frame}.png")
        print(f"Rendering {args.color} frame {args.frame} at {args.size}x{args.size}...")
        pixels = render_gem(args.color, args.frame, args.size, args.rot_x,
                            args.subdivisions, bg)
        write_rgba_png(pixels, args.size, args.size, out_path)
        print(f"Saved to {out_path}")


if __name__ == "__main__":
    main()
