"""Rasterize Mist Current and the Barlow help face into alpha masks at the panel's pixel sizes."""
from PIL import Image, ImageFont, ImageDraw
from pathlib import Path
import panel
root=Path(__file__).resolve().parents[1]
(root/'build').mkdir(exist_ok=True)
with (root/'build/type.h').open('w') as f:
 print('#pragma once\n#include <cstdint>\nnamespace riptide::type {',file=f)
 print('struct Glyph {int start,width;};',file=f)
 data=bytearray()
 for name,size in [('font',s) for s in (12,14,16,18,21,24)] + [('body',s) for s in (16,18,21)]:
  file = 'Barlow-SemiBold.ttf' if name=='body' else 'MistCurrent-Regular.ttf'
  font=ImageFont.truetype(str(root/'assets'/file),size)
  print(f'constexpr Glyph {name}{size}[]={{',file=f)
  for i in range(32,127):
   c=chr(i)
   width=round(font.getlength(c))
   canvas=Image.new('L',(width+2,size+5))
   ImageDraw.Draw(canvas).text((1,size),c,font=font,fill=255,anchor='ls')
   print('{%d,%d},'%(len(data),width),end='',file=f)
   data+=canvas.tobytes()
  print('};',file=f)
 print('constexpr unsigned char alpha[]={',file=f)
 for i in range(0,len(data),40):
  print(','.join(map(str,data[i:i+40]))+',',file=f)
 print('};\n}',file=f)
 panel.generate(root, f)
