#!/usr/bin/env python3
"""
generate_match3_assets.py - Generate Match 3 game assets using OpenRouter API.

Reads image descriptions from an asset_manifest.json file, calls the OpenRouter
API for each image, post-processes frames (chroma-key transparency, resize),
stitches 48 gem frames into a texture atlas, and generates programmatic fallbacks.

All PNG operations use only the Python standard library (struct, zlib, base64).
No PIL, Pillow, numpy, or any pip-installable dependency is used.

Usage:
    python generate_match3_assets.py
    python generate_match3_assets.py --manifest path/to/asset_manifest.json
    python generate_match3_assets.py --dry-run
    python generate_match3_assets.py --force
"""

import base64
import json
import os
import struct
import sys
import zlib
from pathlib import Path

try:
    import urllib.request
    import urllib.error
except ImportError:
    pass

SCRIPT_DIR = Path(__file__).parent
OPENROUTER_API_URL = "https://openrouter.ai/api/v1/chat/completions"
DEFAULT_MODEL = "google/gemini-2.5-flash-image"

KNOWN_MODELS = {
    "google/gemini-2.5-flash-image":         "Nano Banana - fast, cheap, good quality",
    "google/gemini-2.5-flash-image-preview": "Nano Banana Preview",
    "google/gemini-3-pro-image-preview":     "Nano Banana Pro - best Google model, 2K/4K",
    "google/gemini-3.1-flash-image-preview": "Nano Banana 2 - Pro quality at Flash speed",
    "openai/gpt-5-image":                    "GPT-5 Image - best OpenAI, real PNG transparency",
    "openai/gpt-5-image-mini":               "GPT-5 Image Mini - cheaper OpenAI, real transparency",
}


# ---------------------------------------------------------------------------
# PNG helpers
# ---------------------------------------------------------------------------

def png_chunk(chunk_type: bytes, data: bytes) -> bytes:
    """Create a PNG chunk with length, type, data, and CRC.

    A PNG chunk is structured as:
        4 bytes  - data length (big-endian unsigned int)
        4 bytes  - chunk type (e.g. b"IHDR")
        N bytes  - chunk data
        4 bytes  - CRC-32 of type + data
    """
    chunk = chunk_type + data
    crc = struct.pack(">I", zlib.crc32(chunk) & 0xFFFFFFFF)
    return struct.pack(">I", len(data)) + chunk + crc


def write_rgba_png(pixels, width: int, height: int, path: Path):
    """Write RGBA pixel data as a PNG file using struct + zlib.

    *pixels* is a flat list of ``(r, g, b, a)`` tuples with length
    ``width * height``.  The output is an 8-bit RGBA (color type 6) PNG.
    """
    raw = bytearray()
    for y in range(height):
        raw.append(0)  # filter byte: None
        for x in range(width):
            r, g, b, a = pixels[y * width + x]
            raw.extend((r, g, b, a))

    with open(path, "wb") as f:
        # PNG signature
        f.write(b"\x89PNG\r\n\x1a\n")
        # IHDR: width, height, bit_depth=8, color_type=6 (RGBA), compression=0, filter=0, interlace=0
        ihdr_data = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
        f.write(png_chunk(b"IHDR", ihdr_data))
        # IDAT: zlib-compressed filtered pixel data
        compressed = zlib.compress(bytes(raw), 9)
        f.write(png_chunk(b"IDAT", compressed))
        # IEND
        f.write(png_chunk(b"IEND", b""))


def read_png_rgba(path: Path):
    """Read a PNG file and return ``(width, height, pixels)`` as RGBA tuples.

    Supports PNG color types 0 (grayscale), 2 (RGB), 3 (indexed), 4
    (grayscale + alpha), and 6 (RGBA).  Handles all five standard PNG row
    filter types: None (0), Sub (1), Up (2), Average (3), and Paeth (4).

    Returns
    -------
    tuple[int, int, list[tuple[int, int, int, int]]]
        ``(width, height, pixels)`` where *pixels* is a flat list of
        ``(r, g, b, a)`` tuples with length ``width * height``.
    """
    with open(path, "rb") as f:
        sig = f.read(8)
        if sig != b"\x89PNG\r\n\x1a\n":
            raise ValueError(f"{path} is not a valid PNG file")

        width = height = 0
        bit_depth = color_type = 0
        idat_chunks = []
        palette = []
        trns = None

        while True:
            header = f.read(8)
            if len(header) < 8:
                break
            length = struct.unpack(">I", header[:4])[0]
            chunk_type = header[4:8]
            data = f.read(length)
            f.read(4)  # CRC

            if chunk_type == b"IHDR":
                width, height, bit_depth, color_type = struct.unpack(">IIBB", data[:10])
            elif chunk_type == b"PLTE":
                palette = [data[i:i + 3] for i in range(0, len(data), 3)]
            elif chunk_type == b"tRNS":
                trns = data
            elif chunk_type == b"IDAT":
                idat_chunks.append(data)
            elif chunk_type == b"IEND":
                break

        raw = zlib.decompress(b"".join(idat_chunks))

        # Bytes per pixel for the stored color type
        if color_type == 6:    # RGBA
            bpp = 4
        elif color_type == 2:  # RGB
            bpp = 3
        elif color_type == 3:  # Indexed
            bpp = 1
        elif color_type == 4:  # Grayscale + Alpha
            bpp = 2
        elif color_type == 0:  # Grayscale
            bpp = 1
        else:
            raise ValueError(f"Unsupported PNG color type {color_type}")

        stride = bpp * width
        pixels = []
        prev_row = bytes(stride)
        offset = 0

        for _y in range(height):
            filter_byte = raw[offset]
            offset += 1
            row_data = bytearray(raw[offset:offset + stride])
            offset += stride

            # Reconstruct filtered row
            if filter_byte == 1:    # Sub
                for i in range(stride):
                    left = row_data[i - bpp] if i >= bpp else 0
                    row_data[i] = (row_data[i] + left) & 0xFF
            elif filter_byte == 2:  # Up
                for i in range(stride):
                    row_data[i] = (row_data[i] + prev_row[i]) & 0xFF
            elif filter_byte == 3:  # Average
                for i in range(stride):
                    left = row_data[i - bpp] if i >= bpp else 0
                    row_data[i] = (row_data[i] + (left + prev_row[i]) // 2) & 0xFF
            elif filter_byte == 4:  # Paeth
                for i in range(stride):
                    left = row_data[i - bpp] if i >= bpp else 0
                    up = prev_row[i]
                    up_left = prev_row[i - bpp] if i >= bpp else 0
                    p = left + up - up_left
                    pa, pb, pc = abs(p - left), abs(p - up), abs(p - up_left)
                    if pa <= pb and pa <= pc:
                        pred = left
                    elif pb <= pc:
                        pred = up
                    else:
                        pred = up_left
                    row_data[i] = (row_data[i] + pred) & 0xFF
            # filter_byte == 0 (None) requires no reconstruction

            prev_row = bytes(row_data)

            # Convert row bytes to RGBA tuples
            for x in range(width):
                if color_type == 6:    # RGBA
                    r = row_data[x * 4]
                    g = row_data[x * 4 + 1]
                    b = row_data[x * 4 + 2]
                    a = row_data[x * 4 + 3]
                elif color_type == 2:  # RGB
                    r = row_data[x * 3]
                    g = row_data[x * 3 + 1]
                    b = row_data[x * 3 + 2]
                    a = 255
                elif color_type == 3:  # Indexed
                    idx = row_data[x]
                    pal = palette[idx] if idx < len(palette) else b"\x00\x00\x00"
                    r, g, b = pal[0], pal[1], pal[2]
                    a = trns[idx] if trns and idx < len(trns) else 255
                elif color_type == 4:  # Grayscale + Alpha
                    r = g = b = row_data[x * 2]
                    a = row_data[x * 2 + 1]
                elif color_type == 0:  # Grayscale
                    r = g = b = row_data[x]
                    a = 255
                pixels.append((r, g, b, a))

    return (width, height, pixels)


def generate_checkerboard_png(width: int, height: int, output_path: Path, cell_size: int = 8):
    """Generate a magenta/black checkerboard PNG programmatically (no API call).

    Alternating ``cell_size × cell_size`` pixel cells of magenta and black.
    A cell is magenta when ``((x // cell_size) + (y // cell_size)) % 2 == 0``.

    Parameters
    ----------
    width : int
        Image width in pixels.
    height : int
        Image height in pixels.
    output_path : Path
        Destination file path for the PNG.
    cell_size : int, optional
        Size of each checkerboard cell in pixels (default 8).
    """
    magenta = (255, 0, 255, 255)
    black = (0, 0, 0, 255)

    pixels = []
    for y in range(height):
        for x in range(width):
            is_magenta = ((x // cell_size) + (y // cell_size)) % 2 == 0
            pixels.append(magenta if is_magenta else black)

    write_rgba_png(pixels, width, height, output_path)


def postprocess_chroma_key(image_path: Path, target_width: int, target_height: int,
                           key_color: tuple = (0, 0, 0), tolerance: int = 30):
    """Replace magenta background with transparency and resize to target dimensions.

    Reads the PNG at *image_path*, replaces pixels within *tolerance*
    Manhattan distance of *key_color* with fully transparent, resizes via
    nearest-neighbor interpolation, and writes the result back.

    Parameters
    ----------
    image_path : Path
        PNG file to process (modified in place).
    target_width : int
        Desired output width in pixels.
    target_height : int
        Desired output height in pixels.
    key_color : tuple, optional
        ``(r, g, b)`` of the chroma-key color (default magenta).
    tolerance : int, optional
        Manhattan distance threshold for key matching (default 60).
    """
    width, height, pixels = read_png_rgba(image_path)

    kr, kg, kb = key_color

    # Chroma-key: replace matching pixels with transparent
    keyed = []
    for (r, g, b, a) in pixels:
        dist = abs(r - kr) + abs(g - kg) + abs(b - kb)
        if dist < tolerance:
            keyed.append((0, 0, 0, 0))
        else:
            keyed.append((r, g, b, a))

    # Nearest-neighbor resize
    resized = []
    for ty in range(target_height):
        sy = int(ty * height / target_height)
        for tx in range(target_width):
            sx = int(tx * width / target_width)
            resized.append(keyed[sy * width + sx])

    write_rgba_png(resized, target_width, target_height, image_path)


# ---------------------------------------------------------------------------
# API key and repo root
# ---------------------------------------------------------------------------

def find_repo_root() -> Path:
    """Walk up from script directory to find the repo root (contains .git)."""
    current = SCRIPT_DIR
    while current != current.parent:
        if (current / ".git").exists():
            return current
        current = current.parent
    return SCRIPT_DIR.parent.parent


def load_api_key() -> str:
    """Load OpenRouter API key from environment or .env/OpenRouter.md."""
    key = os.environ.get("OPENROUTER_API_KEY", "")
    if key:
        return key

    repo_root = find_repo_root()
    key_file = repo_root / ".env" / "OpenRouter.md"
    if not key_file.exists():
        return ""

    with open(key_file) as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("#") or line.startswith("```"):
                continue
            if "=" in line:
                k, _, v = line.partition("=")
                k = k.strip()
                v = v.strip().strip("'\"")
                if k == "OPENROUTER_API_KEY" and v:
                    return v
            elif line.startswith("sk-"):
                return line
    return ""


# ---------------------------------------------------------------------------
# Image generation API
# ---------------------------------------------------------------------------

def _save_data_url(data_url: str, output_path: Path) -> bool:
    """Decode a base64 data URL and save to file."""
    try:
        if "," in data_url:
            b64_data = data_url.split(",", 1)[1]
        else:
            b64_data = data_url
        raw = base64.b64decode(b64_data)
        with open(output_path, "wb") as f:
            f.write(raw)
        return True
    except Exception as e:
        print(f"  Error decoding image data: {e}")
        return False


def generate_image_api(image_spec: dict, output_path: Path, api_key: str,
                       model: str = DEFAULT_MODEL) -> bool:
    """Call OpenRouter chat completions API with image modality to generate an image."""
    prompt = image_spec["prompt"]
    width = image_spec.get("width", 64)
    height = image_spec.get("height", 64)

    full_prompt = f"{prompt}. Output a single {width}x{height} pixel PNG image."

    payload = json.dumps({
        "model": model,
        "modalities": ["image", "text"],
        "messages": [{"role": "user", "content": full_prompt}],
    }).encode("utf-8")

    req = urllib.request.Request(
        OPENROUTER_API_URL,
        data=payload,
        headers={
            "Authorization": f"Bearer {api_key}",
            "Content-Type": "application/json",
        },
        method="POST",
    )

    try:
        with urllib.request.urlopen(req, timeout=120) as resp:
            result = json.loads(resp.read().decode("utf-8"))

        choices = result.get("choices", [])
        if not choices:
            print("  Error: No choices in response")
            return False

        message = choices[0].get("message", {})

        # Check images array first
        images = message.get("images", [])
        if images:
            img = images[0]
            if isinstance(img, str):
                return _save_data_url(img, output_path)
            elif isinstance(img, dict):
                if img.get("type") == "image_url":
                    url = img.get("image_url", {}).get("url", "")
                    if url:
                        return _save_data_url(url, output_path)
                url = img.get("url", "")
                if url:
                    return _save_data_url(url, output_path)
                b64 = img.get("b64_json", "") or img.get("data", "") or img.get("b64", "")
                if b64:
                    raw = base64.b64decode(b64)
                    with open(output_path, "wb") as f:
                        f.write(raw)
                    return True
                print(f"  Error: Unknown image dict format, keys: {list(img.keys())}")
                return False

        # Fall back to content parsing
        content = message.get("content", "")
        if isinstance(content, list):
            for part in content:
                if isinstance(part, dict):
                    if part.get("type") == "image_url":
                        url = part.get("image_url", {}).get("url", "")
                        if url.startswith("data:image"):
                            return _save_data_url(url, output_path)
            for part in content:
                if isinstance(part, dict) and "inline_data" in part:
                    b64 = part["inline_data"].get("data", "")
                    if b64:
                        raw = base64.b64decode(b64)
                        with open(output_path, "wb") as f:
                            f.write(raw)
                        return True
        elif isinstance(content, str) and "data:image" in content:
            start = content.find("data:image")
            end = len(content)
            for delim in ['"', "'", " ", "\n", ")"]:
                idx = content.find(delim, start)
                if idx != -1 and idx < end:
                    end = idx
            return _save_data_url(content[start:end], output_path)

        print("  Error: No image found in response")
        return False

    except urllib.error.HTTPError as e:
        body = e.read().decode("utf-8", errors="replace")
        print(f"  HTTP Error {e.code}: {body[:500]}")
        return False
    except urllib.error.URLError as e:
        print(f"  URL Error: {e.reason}")
        return False
    except Exception as e:
        print(f"  Error: {e}")
        return False


# ---------------------------------------------------------------------------
# Atlas stitcher
# ---------------------------------------------------------------------------

def stitch_atlas(manifest: dict, output_dir: Path, dry_run: bool = False) -> bool:
    """Read 48 individual gem frame PNGs and composite into a texture atlas.

    The atlas layout is defined by the ``atlas`` section of the manifest:
    rows correspond to gem colors, columns to animation frame types.
    Missing frames are filled with a magenta/black checkerboard pattern.

    Returns True on success.
    """
    atlas_cfg = manifest.get("atlas")
    if not atlas_cfg:
        print("  Warning: No atlas config in manifest, skipping atlas stitching")
        return False

    fw = atlas_cfg["frame_width"]
    fh = atlas_cfg["frame_height"]
    cols = atlas_cfg["columns"]
    rows = atlas_cfg["rows"]
    atlas_w = cols * fw
    atlas_h = rows * fh
    color_order = atlas_cfg["color_order"]
    frame_order = atlas_cfg["frame_order"]
    output_filename = atlas_cfg["output_filename"]

    if dry_run:
        print(f"\n=== Atlas Assembly Plan ===\n")
        print(f"  Output: {output_filename} ({atlas_w}x{atlas_h})")
        for r, color in enumerate(color_order):
            print(f"    Row {r}: {color} - {', '.join(frame_order)}")
        return True

    print(f"\n=== Atlas Assembly ===\n")

    # Initialize canvas: all transparent
    canvas = [(0, 0, 0, 0)] * (atlas_w * atlas_h)
    frames_composited = 0
    missing_frames = 0

    for row_idx, color in enumerate(color_order):
        for col_idx, frame_type in enumerate(frame_order):
            filename = f"{color}_{frame_type}.png"
            frame_path = output_dir / filename

            if frame_path.exists():
                try:
                    fw_actual, fh_actual, pixels = read_png_rgba(frame_path)
                except Exception as e:
                    print(f"  Warning: Failed to read {filename}: {e}, filling with checkerboard")
                    _fill_checkerboard_cell(canvas, atlas_w, col_idx * fw, row_idx * fh, fw, fh)
                    missing_frames += 1
                    continue

                if fw_actual != fw or fh_actual != fh:
                    print(f"  Warning: {filename} is {fw_actual}x{fh_actual}, expected {fw}x{fh}")

                # Composite frame into canvas
                for py in range(min(fh, fh_actual)):
                    for px in range(min(fw, fw_actual)):
                        src_idx = py * fw_actual + px
                        dst_x = col_idx * fw + px
                        dst_y = row_idx * fh + py
                        canvas[dst_y * atlas_w + dst_x] = pixels[src_idx]
                frames_composited += 1
            else:
                print(f"  Warning: Missing {filename}, filling with checkerboard")
                _fill_checkerboard_cell(canvas, atlas_w, col_idx * fw, row_idx * fh, fw, fh)
                missing_frames += 1

    atlas_path = output_dir / output_filename
    write_rgba_png(canvas, atlas_w, atlas_h, atlas_path)
    print(f"  Atlas: {output_filename} ({atlas_w}x{atlas_h}, "
          f"{frames_composited} frames composited, {missing_frames} missing)")
    return True


def _fill_checkerboard_cell(canvas: list, canvas_width: int,
                            x_offset: int, y_offset: int,
                            cell_w: int, cell_h: int, checker_size: int = 8):
    """Fill a rectangular region of the canvas with a magenta/black checkerboard."""
    magenta = (255, 0, 255, 255)
    black = (0, 0, 0, 255)
    for py in range(cell_h):
        for px in range(cell_w):
            is_magenta = ((px // checker_size) + (py // checker_size)) % 2 == 0
            dst_x = x_offset + px
            dst_y = y_offset + py
            canvas[dst_y * canvas_width + dst_x] = magenta if is_magenta else black


# ---------------------------------------------------------------------------
# Manifest loader
# ---------------------------------------------------------------------------

def load_manifest(manifest_path: Path) -> dict:
    """Load and validate the asset manifest."""
    if not manifest_path.exists():
        print(f"Error: Manifest not found: {manifest_path}")
        sys.exit(1)
    with open(manifest_path) as f:
        return json.load(f)


def _read_png_dimensions(path: Path) -> tuple:
    """Read width and height from a PNG file's IHDR chunk."""
    with open(path, "rb") as f:
        sig = f.read(8)
        if sig != b"\x89PNG\r\n\x1a\n":
            raise ValueError("Not a PNG file")
        length_bytes = f.read(4)
        chunk_type = f.read(4)
        if chunk_type != b"IHDR":
            raise ValueError("Missing IHDR chunk")
        data = f.read(struct.unpack(">I", length_bytes)[0])
        width, height = struct.unpack(">II", data[:8])
        return (width, height)


# ---------------------------------------------------------------------------
# CLI and main
# ---------------------------------------------------------------------------

def main():
    """Entry point. Parses CLI args, orchestrates the full generation pipeline."""
    import argparse
    import shutil

    parser = argparse.ArgumentParser(
        description="Generate Match 3 game assets via OpenRouter API and stitch texture atlas",
    )
    parser.add_argument("--manifest", type=Path, default=None,
                        help="Path to asset_manifest.json (default: assets/asset_manifest.json)")
    parser.add_argument("--dry-run", action="store_true",
                        help="Print what would be generated without calling the API")
    parser.add_argument("--force", action="store_true",
                        help="Regenerate images even if they already exist")
    parser.add_argument("--model", type=str, default=None,
                        help="Override the image generation model")
    parser.add_argument("--list-models", action="store_true",
                        help="List known image generation models and exit")
    args = parser.parse_args()

    if args.list_models:
        print("Known image generation models (OpenRouter):\n")
        for model_id, desc in KNOWN_MODELS.items():
            default_tag = " [DEFAULT]" if model_id == DEFAULT_MODEL else ""
            print(f"  {model_id:<45} {desc}{default_tag}")
        return

    # Resolve manifest path
    if args.manifest:
        manifest_path = args.manifest
    else:
        manifest_path = SCRIPT_DIR / "assets" / "asset_manifest.json"

    manifest = load_manifest(manifest_path)
    manifest_dir = manifest_path.parent
    output_dir = manifest_dir / manifest["output_directory"]
    output_dir.mkdir(parents=True, exist_ok=True)

    api_key = load_api_key()
    display_model = args.model or manifest.get("model") or DEFAULT_MODEL

    # --- Programmatic assets ---
    programmatic = manifest.get("programmatic", [])
    if programmatic:
        print("=== Programmatic Assets ===\n")
        for spec in programmatic:
            out_path = output_dir / spec["filename"]
            if args.dry_run:
                print(f"  [DRY RUN] Would generate: {spec['filename']} ({spec['width']}x{spec['height']})")
                continue
            if out_path.exists() and not args.force:
                print(f"  Skipping {spec['filename']} (already exists)")
                continue
            print(f"  Generating {spec['filename']}...", end=" ")
            generate_checkerboard_png(spec["width"], spec["height"], out_path)
            print(f"OK ({out_path})")

    # --- API-generated assets ---
    api_images = manifest.get("images", [])
    if api_images:
        llm_source_dir = output_dir / "LLM-source"
        if not args.dry_run:
            llm_source_dir.mkdir(parents=True, exist_ok=True)

        print(f"\n=== API-Generated Assets ({display_model}) ===\n")

        if not api_key and not args.dry_run:
            has_any_cache = any((llm_source_dir / s["filename"]).exists() for s in api_images)
            if not has_any_cache:
                print("  Error: OPENROUTER_API_KEY not set and no cached LLM sources.")
                print("  Set environment variable: export OPENROUTER_API_KEY='sk-or-v1-...'")
                print("  Or add key to .env/OpenRouter.md at the repo root")
                sys.exit(1)
            else:
                print("  Note: No API key set. Will resize from cached LLM sources where available.\n")

        success_count = 0
        fail_count = 0
        cache_count = 0

        for spec in api_images:
            out_path = output_dir / spec["filename"]
            cache_path = llm_source_dir / spec["filename"]
            w = spec.get("width", 256)
            h = spec.get("height", 256)

            if args.dry_run:
                print(f"  [DRY RUN] Would generate: {spec['filename']} ({w}x{h})")
                print(f"            Prompt: {spec['prompt'][:80]}...")
                continue

            # Skip if output exists and no force
            if out_path.exists() and not args.force:
                if cache_path.exists():
                    try:
                        cur_w, cur_h = _read_png_dimensions(out_path)
                        if cur_w != w or cur_h != h:
                            print(f"  Re-resizing {spec['filename']} from LLM cache ({w}x{h})...", end=" ", flush=True)
                            shutil.copy2(cache_path, out_path)
                            postprocess_chroma_key(out_path, w, h)
                            print("OK")
                            success_count += 1
                            cache_count += 1
                            continue
                    except Exception:
                        pass
                print(f"  Skipping {spec['filename']} (already exists)")
                success_count += 1
                continue

            # Resize from cache if available and no force
            if cache_path.exists() and not args.force:
                print(f"  Resizing {spec['filename']} from LLM cache...", end=" ", flush=True)
                try:
                    shutil.copy2(cache_path, out_path)
                    postprocess_chroma_key(out_path, w, h)
                    print(f"OK ({w}x{h} from cache)")
                    success_count += 1
                    cache_count += 1
                    continue
                except Exception as e:
                    print(f"FAILED ({e}), will re-fetch from API")

            # Generate via API
            resolved_model = args.model or spec.get("model") or manifest.get("model") or DEFAULT_MODEL

            if not api_key:
                print(f"  Skipping {spec['filename']} (no API key, no cache)")
                fail_count += 1
                continue

            print(f"  Generating {spec['filename']} (model: {resolved_model})...", end=" ", flush=True)
            if generate_image_api(spec, cache_path, api_key, model=resolved_model):
                print("OK", end="")
                shutil.copy2(cache_path, out_path)
                try:
                    postprocess_chroma_key(out_path, w, h)
                    print(f" --> resized to {w}x{h}")
                except Exception as e:
                    print(f" --> post-process failed ({e})")
                success_count += 1
            else:
                print("FAILED")
                fail_count += 1

        if not args.dry_run:
            print(f"\n  Summary: {success_count} success"
                  + (f" ({cache_count} from cache)" if cache_count else "")
                  + f", {fail_count} failed")
            print(f"  Output:  {output_dir}")

    # --- Atlas stitching ---
    stitch_atlas(manifest, output_dir, dry_run=args.dry_run)


if __name__ == "__main__":
    main()
