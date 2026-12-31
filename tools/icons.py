# SPDX-License-Identifier: GPL-3.0-or-later
# Reads the icon codes from Phosphor and writes core/icons.h. Called by fonts.sh.
import re,sys
def m(st,names):
    css=open(f'../node_modules/@phosphor-icons/web/src/{st}/style.css').read()
    r={}
    for n in names:
        x=re.search(r'\.ph-'+st+r'\.ph-'+n+r':before\s*\{\s*content:\s*"\\([0-9a-f]+)"',css)
        assert x,(st,n); r[n]=int(x[1],16)
    return r
fill=m('fill',['play','pause','skip-back','skip-forward','heart','shuffle','music-notes','lightning'])
bold=m('bold',['vinyl-record','microphone','book-open-text','playlist','gear-six','user','music-notes','shuffle','repeat','heart','bluetooth','wifi-high','moon','speaker-high','speaker-x','sun','equalizer','waves','check','arrow-counter-clockwise','arrow-clockwise','info','queue','gauge','clock','battery-low','caret-up','disc','text-aa'])
h='/* Made by tools/fonts.sh: names for the Phosphor icons in fonts/i24.c and fonts/i34.c. */\n#pragma once\n'
def u(c): return ''.join('\\x%02x'%b for b in chr(c).encode())
for k,v in fill.items(): h+=f'#define IF_{k.replace("-","_").upper()} "{u(v)}"\n'
# bold icons are shifted to E000+ to stay clear of the filled ones
rb=[];
for i,(k,v) in enumerate(bold.items()): c=0xF000+i; rb.append(f'{v}=>{c}'); h+=f'#define IB_{k.replace("-","_").upper()} "{u(c)}"\n'
open('../../core/icons.h','w').write(h)
print(','.join(map(str,fill.values()))); print(','.join(rb))
