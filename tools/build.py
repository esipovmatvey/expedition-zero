"""Rebuild art.h and the offline simulator from the same C source. Python 3.9+."""
from pathlib import Path
import re
from art import atlas, glyphs, glyph_id

root = Path(__file__).resolve().parents[1]
from chapter import chapter
data = atlas()
chapter(data)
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
import json
from functools import lru_cache
tools=root/'tools'
tiles=[list(bytes.fromhex(t)) for t in json.loads((tools/'scenes.json').read_text('utf8'))]
data.pop('bg_world')
data.pop('bg_vista')
data['views']=sum(tiles[:3],[])
data['shots']=sum(tiles[4:7],[])
data['coast']=tiles[3]
data['skyline']=list(bytes.fromhex((tools/'horizon.hex').read_text('utf8')))
assert len(data['skyline'])==1024
assert list(map(len,(data['views'],data['shots'],data['coast'])))==[3072,2112,4608]
data.update(json.loads((tools/'layout.json').read_text('utf8')))
offsets={k:int(v) for k,v in re.findall(r'#define UI_(\w+) (\d+)', '\n'.join(header))}
data['node_names']=[b for k in 'CAMP LIGHT WOOD PIER MARKET CAMP TOWN RUIN CAVE ARCHIVE ALTAR BRIDGE CAMP BELLS CLINIC JETTY CAMP GATE_SITE'.split() for b in (offsets[k]&255,offsets[k]>>8)]
data['route_names']=[b for k in 'CAMP R_LIGHT R_WOOD R_PIER R_MARKET CAMP TOWN RUIN CAVE R_ARCHIVE ALTAR R_BRIDGE CAMP BELLS CLINIC JETTY CAMP R_GATE'.split() for b in (offsets[k]&255,offsets[k]>>8)]
data['journal']=[]
data['chapters']=[]
for pair in json.loads((tools/'journal.json').read_text('utf8')):
    for sentence in pair:
        t=sentence.upper().replace('’',"'").replace('«','"').replace('»','"').replace('“','"').replace('”','"')
        assert set(t.replace(chr(10),""))<=set(glyphs),set(t)-set(glyphs)
        # Balance each paragraph without splitting words or leaving particles behind.
        def balance(paragraph):
            words=paragraph.split()
            @lru_cache(None)
            def best(i,rows):
                if i==len(words):return (0,[])
                if not rows:return (10**8,[])
                options=[]
                for stop in range(i+1,len(words)+1):
                    line=' '.join(words[i:stop])
                    if len(line)>21:break
                    score,tail=best(stop,rows-1)
                    score+=60+(21-len(line))**2
                    if tail and words[stop-1].strip('"') in 'И В С К А О У Я НО НА ИЗ ЗА ОТ ДО ПО НЕ THE OF TO A AN MY AT BY IN AND'.split():score+=480
                    if not tail and len(line)<6:score+=95
                    if tail and line[-1] in '.?!':score-=18
                    options.append((score,[line]+tail))
                return min(options,default=(10**8,[]))
            score,lines=best(0,6)
            assert score<10**8,paragraph
            return lines
        lines=[]
        for para in t.splitlines():
            if lines:lines.append('')
            lines.extend(balance(para))
        assert len(lines)<=6,(t,lines)
        if len(data['chapters'])<12:assert len(lines)<=(1,2,6)[len(data['chapters'])//4],lines
        pos=len(data['journal'])
        data['chapters'].extend([pos&255,pos>>8])
        for line in lines:
            assert len(line)<=21
            data['journal'].extend(map(glyph_id,line))
            data['journal'].append(0)
        data['journal'].append(255)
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
