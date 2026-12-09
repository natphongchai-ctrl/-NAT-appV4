#!/usr/bin/env python3
"""สร้างภาพพื้นหลังหน้า S1-S8 : src/bg_s_image.h  (320x240 RGB565)
ใช้:  python3 tools/img2bg.py assets/bg_s_original.jpg src/bg_s_image.h [gain=1.8]
  gain = คูณความสว่าง (ภาพต้นฉบับมืดอยู่แล้ว) ; ถ้าจอจริงสว่าง/มืดไป แก้ค่านี้แล้วรันใหม่
"""
import sys
from PIL import Image
src, out = sys.argv[1], sys.argv[2]
gain = float(sys.argv[3]) if len(sys.argv) > 3 else 1.8
W, H = 320, 240
im = Image.open(src).convert("RGB").resize((W, H), Image.LANCZOS)
px = im.load()
vals = []
prev = Image.new("RGB", (W, H))
pp = prev.load()
for y in range(H):
    for x in range(W):
        r, g, b = (min(255, int(c * gain)) for c in px[x, y])
        vals.append(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3))
        pp[x, y] = (r, g, b)
with open(out, "w") as f:
    f.write("#pragma once\n#include <pgmspace.h>\n\n")
    f.write("// พื้นหลังหน้า S1-S8 %dx%d RGB565 (gain %.2f) สร้างด้วย tools/img2bg.py\n" % (W, H, gain))
    f.write("const uint16_t bg_s_image[%d] PROGMEM = {\n" % (W * H))
    for i in range(0, len(vals), 16):
        f.write("  " + ", ".join("0x%04X" % v for v in vals[i:i + 16]) + ",\n")
    f.write("};\n")
prev.save("assets/bg_s_preview.png")
print("ok", out)
