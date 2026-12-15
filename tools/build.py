"""Rebuild art.h and the offline simulator from the same C source. Python 3.9+."""
from pathlib import Path
import re
from art import atlas, glyphs, glyph_id

root = Path(__file__).resolve().parents[1]
data = atlas()
header = ['// Generated from tools/art.py', '#pragma once', '#include <stdint.h>']
js = []
# Encode one byte per glyph. The leading byte skips over the English string.
strings = []
for line in (root/'tools'/'strings.txt').read_text('utf-8').splitlines():
    name, en, ru = line.split('|')
    header.append(f'#define UI_{name} {len(strings)}')
    js.append(f'const UI_{name} = {len(strings)};')
    strings.append(len(en)+2)
    for label in (en,ru):
        assert 0 < len(label) <= 21, (label, len(label))
        assert all(c in glyphs for c in label), (label, set(label)-set(glyphs))
        strings.extend(map(glyph_id, label))
        strings.append(0)
data['e0_strings'] = strings
for name, values in data.items():
    header.append('static const uint8_t '+name+'[] = {')
    for offset in range(0, len(values), 20):
        header.append('    '+','.join(map(str, values[offset:offset+20]))+',')
    header.append('};')
    js.append('const '+name+' = new Uint8Array(['+','.join(map(str,values))+']);')
(root/'art.h').write_text('\n'.join(header)+'\n', encoding='utf-8')

# battle.c uses only integer operations, byte arrays, string literals, and functions.
src = (root/'battle.c').read_text(encoding='utf-8')
decl = (root/'battle.h').read_text(encoding='utf-8')
for name,value in re.findall(r'^#define (\w+) (\d+)$', decl+'\n'+src, re.M):
    js.append(f'const {name} = {value};')

def convert_function(m):
    name, args = m.groups()
    names = [arg.split()[-1] for arg in args.split(',') if arg != 'void']
    return 'function '+name+'('+', '.join(names)+') {'

src = re.sub(r'^#.*\n', '', src, flags=re.M)
assert chr(34) not in src, 'Put all UI text in strings.txt'
src = re.sub(r'^(?:static )?(?:void|int) (\w+)\(([^()\n]+)\) \{', convert_function, src, flags=re.M)
src = src.replace('uint8_t e0_pixels[E0_SIZE];','const e0_pixels = new Uint8Array(E0_SIZE);')
src = src.replace('return a / b;', 'return Math.trunc(a / b);')
src = re.sub(r'\b(?:static )?int ', 'let ',src)
assert not re.search(r'\b(?:int|static|void|uint8_t)\b', src)
js.append(src)
template = (root/'tools'/'simulator.in').read_text(encoding='utf-8')
assert template.count('/* BATTLE */') == 1
(root/'Expedition-0.html').write_text(template.replace('/* BATTLE */','\n'.join(js)),encoding='utf-8')
print('OK. Sprite and font data:', sum(map(len,data.values())), 'bytes')


# FAP launcher icon: 10 x 10, grayscale 1-bit PNG with no dependencies.
import struct, zlib
def chunk(name, value):
    u32 = lambda x: struct.pack('>I', x)
    return u32(len(value)) + name + value + u32(zlib.crc32(name+value))
rows = ['#...##...#','##..##..##','##########','.##.##.##.','..#..#.#..',
        '#.#.#..#.#','####..####','..######..','##..##..##','.#..##..#.']
bits = b''.join(b'\0'+struct.pack('>H',int(s.replace('#','0').replace('.','1'),2)<<6) for s in rows)
(root/'expedition.png').write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',10,10,1,0,0,0,0))+chunk(b'IDAT',zlib.compress(bits))+chunk(b'IEND',b''))

