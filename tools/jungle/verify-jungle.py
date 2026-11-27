"""Verify actual A.I.R. scene traces, render-scale independence and retained HD detail."""
import argparse
import hashlib
import json
from pathlib import Path
import struct

import numpy as np
from PIL import Image


def trace(folder):
    raw = (Path(folder) / 'savedata/output/jungle-trace.bin').read_bytes()
    if len(raw) != 600*24:
        raise ValueError('Expected 600 complete recorded frames')
    rows = np.array([struct.unpack('>HHHhhhBBBBHHI', raw[i:i+24]) for i in range(0, len(raw), 24)], dtype=int)
    if not np.array_equal(rows[:, 0], np.arange(1, 601)):
        raise ValueError('Non-sequential trace')
    if rows[:, 1].min() < 16 or rows[:, 1].max() > 368 or np.any(rows[:, 11] >= 6):
        raise ValueError('Out-of-bounds or dead character in trace')
    return raw, rows


def verify(primary, low, secondary, underside):
    raw, rows = trace(primary)
    low_raw, _ = trace(low)
    _, path2 = trace(secondary)
    _, below = trace(underside)
    if raw != low_raw:
        raise ValueError('Gameplay trace depends on rendering resolution')
    grounded = (rows[:, 6] & 2) == 0
    landings = np.flatnonzero(grounded[1:] & ~grounded[:-1]) + 2
    if rows[:, 1].max()-rows[:, 1].min() < 300 or rows[:, 3].min() >= -500 or rows[:, 3].max() <= 500:
        raise ValueError('Traversal did not cover both directions and the test strip')
    if len(landings) < 3 or not grounded[-1]:
        raise ValueError('Expected spawn landing, two jump landings and stable final contact')
    if not np.any((path2[:, 8] == 1) & ((path2[:, 6] & 2) == 0)):
        raise ValueError('No top-only path contacts')
    if below[0, 2] != 160 or below[:, 2].min() >= 100 or not np.all(below[-30:, 8] == 1) or np.any(below[-30:, 6] & 2):
        raise ValueError('Failed upward passage from below followed by stable top-only landing')
    root = Path(primary)
    source = np.asarray(Image.open(root / 'hd-proof/jungle-v2.png').convert('RGBA'))[:912]
    with Image.open(root / 'hd-proof/final.png') as image:
        if image.size != (3200, 1792):
            raise ValueError('Expected final 8x framebuffer')
        pixels = np.asarray(image.convert('RGB'))
    crop = pixels[96*8:210*8, 128*8:256*8]
    opaque = source[:, :, 3] == 255
    if not np.array_equal(crop[opaque], source[:, :, :3][opaque]):
        raise ValueError('Visible central source sample lost HD detail')
    return {
        'baseline': 'f90ca4f479da2a5264bfad685ddf1389f2db9ea8',
        'scene_logical_size': [384, 224], 'terrain_origin': [0, 96],
        'recorded_frames_per_scenario': 600, 'capture_simulation_frame': 1000,
        'x_range': [int(rows[:, 1].min()), int(rows[:, 1].max())],
        'grounded_primary_frames': int(grounded.sum()), 'primary_landing_frames': landings.tolist(),
        'render_scale_trace_equal': True, 'trace_sha256': hashlib.sha256(raw).hexdigest(),
        'top_only_grounded_frames': int(((path2[:, 8] == 1) & ((path2[:, 6] & 2) == 0)).sum()),
        'underside_start_y': int(below[0, 2]), 'underside_min_y': int(below[:, 2].min()),
        'underside_final_y': int(below[-1, 2]), 'underside_pass_then_land': True,
        'exact_visible_source_pixels': int(opaque.sum()),
        'movement_implementation': 'Existing A.I.R. Sonic routines; authored mask sensor adapter',
        'limits': ['three-cell lab only', 'original Sonic sprites', 'placeholder background',
                   'physical controller and pause/options checks not completed', 'Rust Classic unchanged'],
    }


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('primary', 'low_scale', 'secondary', 'underside'):
        parser.add_argument(name)
    parser.add_argument('--output', type=Path)
    args = parser.parse_args()
    result = json.dumps(verify(args.primary, args.low_scale, args.secondary, args.underside), indent=2)+'\n'
    if args.output:
        args.output.write_text(result, encoding='utf-8')
    print(result)
