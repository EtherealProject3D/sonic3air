"""Verify real final-frame captures. Requires Pillow and NumPy; no ROM data is emitted."""
import argparse
import hashlib
import json
from pathlib import Path

import numpy as np
from PIL import Image


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def verify(normal, hd):
    normal, hd = Path(normal), Path(hd)
    runs = [json.loads((p / 'hd-proof/run.json').read_text(encoding='utf-8-sig')) for p in (normal, hd)]
    if [r['scale'] for r in runs] != [1, 8]:
        raise ValueError('Provide scale-1 followed by scale-8 run directories')
    if runs[0]['capture_frame'] != runs[1]['capture_frame'] or runs[0]['capture_frame'] <= 0:
        raise ValueError('Captures must stop on the same positive simulation frame')
    if runs[0]['executable_sha256'] != runs[1]['executable_sha256']:
        raise ValueError('Use the same executable for both render scales')
    frames = []
    for folder, run in zip((normal, hd), runs):
        scale = run['scale']
        with Image.open(folder / 'hd-proof/final.png') as image:
            if image.size != (400 * scale, 224 * scale):
                raise ValueError('Final framebuffer dimensions do not match render scale')
            frames.append(np.asarray(image.convert('RGB')))
        log = (folder / 'savedata/logfile.txt').read_text(encoding='utf-8-sig')
        if f"HD proof: frame={run['capture_frame']}, logical=400x224, physical={400*scale}x{224*scale}, image=1, ram=1" not in log:
            raise ValueError('Missing successful exact-frame capture log')
    source_path = hd / 'hd-proof/jungle-v2.png'
    with Image.open(source_path) as image:
        if image.mode != 'RGBA' or image.size != (1024, 1024):
            raise ValueError('Expected the 1024x1024 RGBA source sample')
        source = np.asarray(image)
    source_hash = digest(source_path)
    if any(r['source_image_sha256'].lower() != source_hash for r in runs):
        raise ValueError('Source artwork differs between runs')
    opaque = source[:, :, 3] == 255
    crop = frames[1][64*8:192*8, 128*8:256*8]
    if not opaque.any() or not np.array_equal(crop[opaque], source[:, :, :3][opaque]):
        raise ValueError('Source detail was changed or downsampled before final composition')
    ram_paths = [p / 'hd-proof/ram.bin' for p in (normal, hd)]
    if any(p.stat().st_size != 65536 for p in ram_paths):
        raise ValueError('Expected full 64 KiB RAM snapshots')
    if ram_paths[0].read_bytes() != ram_paths[1].read_bytes():
        raise ValueError('Simulation RAM differs between rendering scales')
    enlarged = np.asarray(Image.fromarray(frames[0][64:192, 128:256]).resize((1024, 1024), Image.Resampling.NEAREST))
    if np.array_equal(enlarged[opaque], crop[opaque]):
        raise ValueError('HD result is indistinguishable from nearest-neighbor enlargement')
    return {
        'source_baseline': '5121cb9a52aeb96d20812ef77f115ea3d532e7d6',
        'capture_frame': runs[0]['capture_frame'],
        'logical_size': [400, 224], 'final_sizes': [[400, 224], [3200, 1792]],
        'source_image_sha256': source_hash,
        'opaque_source_pixels_compared': int(opaque.sum()),
        'opaque_source_pixels_exact': True,
        'different_from_nearest_neighbor_upscale': True,
        'full_ram_equal': True, 'ram_sha256': digest(ram_paths[0]),
        'executable_sha256': runs[1]['executable_sha256'],
        'final_capture_sha256': [digest(p / 'hd-proof/final.png') for p in (normal, hd)],
        'limits': ['single no-input startup sequence', 'not a playable jungle scene',
                   'no collision replacement', 'no physical controller or remastered audio validation'],
    }


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('normal_run')
    parser.add_argument('hd_run')
    parser.add_argument('--output', type=Path)
    args = parser.parse_args()
    result = json.dumps(verify(args.normal_run, args.hd_run), indent=2) + '\n'
    if args.output:
        args.output.write_text(result, encoding='utf-8')
    print(result)
