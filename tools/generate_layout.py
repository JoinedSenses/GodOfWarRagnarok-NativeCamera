"""Verify the supported settings chunk and emit layout metadata, never game data."""
import argparse, hashlib
from pathlib import Path
from lua_chunk import Reader, OFFSET, SIZE, WAD_SHA, OP, fnv

def generate(chunk):
    assert hashlib.sha256(chunk).hexdigest() == 'e64d802a88cace3c5c7160bb95f250f6b73a6d5cadec3eba88ae2e324c393306'
    p=Reader(chunk).chunk()['protos'][5]
    assert p['stack']==68 and len(p['code'])==17445 and len(p['const'])==1306
    assert p['code'][-1]&63==OP.index('RETURN')
    assert p['upnames'][3:5]==['_ENV','consts'] and p['upnames'][8]=='settingsUtil' and p['upnames'][10]=='slider'
    def abc(i,op,a,b,c):
        assert p['code'][i]==OP.index(op)|(a<<6)|(b<<23)|(c<<14)
    def load(i,a,value):
        w=p['code'][i]; assert w&63==OP.index('LOADK') and (w>>6)&255==a and p['const'][w>>14]==value
    # CameraSettings is the whole Graphics & Camera list. Its first SETLIST
    # writes 50 consecutive elements from r12..r61. The Camera category
    # header is r43, immediately after Graphics' ReducedFlashing.
    load(8043,10,'CameraSettings'); abc(8044,'NEWTABLE',11,30,0)
    abc(9096,'NEWTABLE',43,0,4); load(9097,44,'Item'); load(9098,45,'CameraSettings')
    abc(9099,'SETTABLE',43,44,45); load(9101,45,'CameraHeader')
    load(9105,44,'ButtonType'); load(9106,45,'category')
    abc(9107,'SETTABLE',43,44,45); abc(9114,'NEWTABLE',44,0,6)
    load(9116,46,'invertYAxisToggle')
    abc(9444,'NEWTABLE',54,0,4); load(9446,56,'motionReductionSettings')
    abc(9696,'SETLIST',11,50,1)
    vals={'originalSize':len(chunk),'stackOffset':p['start']+10,
          'codeCountOffset':p['code_count'],'codeCount':len(p['code']),
          'codeInsertOffset':p['code_start']+4*(len(p['code'])-1),
          'constCountOffset':p['const_count'],'constCount':len(p['const']),
          'constInsertOffset':p['const_end'],'protoCountOffset':p['proto_count'],
          'protoCount':len(p['protos']),'protoInsertOffset':p['proto_end'],'lineCountOffset':p['line_count'],
          'lineCount':len(p['lines']),'lineInsertOffset':p['line_end']-4,
          'lineValue':p['lines'][-1]}
    assert len(p['lines'])==len(p['code'])
    h=['// Generated layout metadata only. No game script is included.','#pragma once','#include <cstddef>','#include <cstdint>','namespace MenuLayout {']
    h += [f'inline constexpr std::size_t {k} = {v};' for k,v in vals.items()]
    h += [f'inline constexpr std::uint64_t originalHash = 0x{fnv(chunk):016x}ULL;','}']
    print('Verified Camera header at 32, first camera option at 33, Motion Reduction header at 43.')
    return '\n'.join(h)+'\n'
if __name__=='__main__':
    parser=argparse.ArgumentParser(); parser.add_argument('wad',type=Path); parser.add_argument('--raw',action='store_true')
    parser.add_argument('--output',type=Path,default=Path(__file__).resolve().parents[1]/'src/menu_layout.h'); a=parser.parse_args()
    b=a.wad.read_bytes()
    if not a.raw:
        assert hashlib.sha256(b).hexdigest()==WAD_SHA
        import lz4.frame
        pos=b.find(bytes.fromhex('04224d18')); assert pos>=0
        b=lz4.frame.decompress(b[pos:])
    a.output.write_text(generate(b[OFFSET:OFFSET+SIZE]))
