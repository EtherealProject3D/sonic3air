"""Adapt the published authored sample to an isolated A.I.R. mod; no art source is committed."""
import argparse
import hashlib
import json
from pathlib import Path
import runpy
import shutil

import numpy as np
from PIL import Image

BUILDER_SHA = 'c22bc90880ff4ee4a8c392e585c372460ff74cbfca3c57c752c7d23d629fd31d'
IMAGE_SHA = '6b385c18dac4744590f4e3ccacebf4abbb0fdb19c3b277d58928b022d18d173f'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def prepare(production, output, test):
    production, output = Path(production), Path(output)
    builder = production / 'build.py'
    builder_hash = hashlib.sha256(builder.read_bytes().replace(b'\r\n', b'\n')).hexdigest()
    if builder_hash != BUILDER_SHA or sha(production / 'jungle-v2.png') != IMAGE_SHA:
        raise ValueError('Source differs from the published jungle-v2 contract; review changes before adapting')
    api = runpy.run_path(str(builder))
    material = api['load_material']()
    strip = api['render'](-1024, 3072, material)
    reference = np.asarray(Image.open(production / 'jungle-v2.png').convert('RGBA'))
    if not np.array_equal(strip[:, 1024:2048], reference):
        raise ValueError('Canonical renderer does not reproduce the sample')
    masks = api['masks']()
    if [int(m.sum()) for m in masks] != [10880, 255]:
        raise ValueError('Unexpected authored collision masks')
    source_mod = Path(__file__).parent / 'mod'
    shutil.copytree(source_mod, output, dirs_exist_ok=True)
    sprites = output / 'sprites'
    sprites.mkdir(exist_ok=True)
    Image.fromarray(strip).save(sprites / 'terrain.png')
    priority = strip.copy()
    priority[46*8:] = 0
    Image.fromarray(priority).save(sprites / 'priority.png')
    (sprites / 'terrain.json').write_text(json.dumps({
        'jungle.terrain': {'File': 'terrain.png', 'Center': [0, 0]},
        'jungle.priority': {'File': 'priority.png', 'Center': [0, 0]},
    }, indent=2), encoding='utf-8')
    arrays = []
    for index, mask in enumerate(masks, 1):
        words = [sum(int(mask[y, x+k]) << k for k in range(16)) for y in range(128) for x in range(0, 128, 16)]
        arrays.append((f'mask{index}', 'u16', words))
    top2 = [int(np.flatnonzero(masks[1][:, x])[0]) if masks[1][:, x].any() else 255 for x in range(128)]
    # Same analytic normal as the authoring surface, rounded to A.I.R.'s even-angle convention.
    x = np.arange(128) + 0.5
    slope = 8*np.pi/64*np.cos(x*np.pi/64) + 5*np.pi/32*np.sin(x*np.pi/32)
    angles = (np.rint(np.arctan(slope)*128/np.pi/2).astype(int)*2 % 256).tolist()
    arrays += [('top2', 'u8', top2), ('angles', 'u8', angles)]
    text = '// Generated from the pinned authoring masks; geometry is never derived from artwork alpha.\n'
    text += f'constant u8 Jungle.test = {test}\n'
    for name, kind, values in arrays:
        text += f'constant array<{kind}> Jungle.{name} =\n{{\n'
        text += ',\n'.join('    ' + ', '.join(map(str, values[i:i+32])) for i in range(0, len(values), 32))
        text += '\n}\n'
    (output / 'scripts/terrain_data.lemon').write_text(text, encoding='utf-8')
    contract = {
        'source_image_sha256': IMAGE_SHA, 'builder_lf_normalized_sha256': BUILDER_SHA,
        'scene_size_logical': [384, 224], 'image_origin': [0, 96], 'spawn': [64, 72],
        'source_strip_origin_x': -128, 'path_pixels': [10880, 255],
        'source_cell_size': [128, 128], 'source_scale': 8,
        'path1_solidity': 'all sides', 'path2_solidity': 'top only with swept boundary',
        'rom_chunk_id': None, 'art_source': 'Canonical published builder and saved material; generated test neighbors',
        'test_scenario': test,
        'terrain_sha256': sha(sprites / 'terrain.png'),
    }
    (output / 'scene.json').write_text(json.dumps(contract, indent=2)+'\n', encoding='utf-8')
    return contract


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--production', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--test', type=int, choices=(0, 1, 2, 3), default=0)
    args = parser.parse_args()
    print(json.dumps(prepare(args.production, args.output, args.test), indent=2))
