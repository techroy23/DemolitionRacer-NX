import json
from pathlib import Path
import sys

root = Path(__file__).resolve().parents[1]
out = Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)
for src, dst, symbol in [
    ('replay/raster.comp', 'live_raster.inc', 'shader_source'),
    ('src/platform/switch/race_gpu_scanout.frag', 'live_scanout.inc', 'scanout_source'),
]:
    lines = (root/src).read_text(encoding='utf-8').splitlines(keepends=True)
    body = '\n'.join(json.dumps(line) for line in lines)
    perspective_lines = [lines[0], '#define PRESENT_PERSPECTIVE 1\n', *lines[1:]]
    perspective_body = '\n'.join(json.dumps(line) for line in perspective_lines)
    (out/dst).write_text(f'static const char {symbol}[] =\n{body};\n'
                         f'static const char {symbol}_perspective[] =\n{perspective_body};\n',
                         encoding='utf-8', newline='\n')
    if symbol == 'shader_source':
        snippet = (root/'src/platform/switch/race_track_af.glsl').read_text(encoding='utf-8')
        variant = ''.join(perspective_lines).replace('uint perspectiveTexel(uint x,uint y){',
                    '#define PRESENT_TRACK_AF 1\nuint perspectiveTexel(uint x,uint y){', 1)
        marker = '#endif\nvoid writeDisplay'
        assert variant.count(marker) == 1
        variant = variant.replace(marker, snippet+'\n'+marker, 1)
        with (out/dst).open('a', encoding='utf-8', newline='\n') as stream:
            stream.write('static const char shader_source_perspective_af[] =\n'+
                         '\n'.join(json.dumps(line) for line in variant.splitlines(keepends=True))+';\n')
