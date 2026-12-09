#!/usr/bin/env python3
"""สร้างภาพพื้นหลังหน้า G1-G5 : src/bg_image_dark.h  (320x240 RGB565, ภาพ "มืด 20%")
ใช้:  python3 tools/img2bg_g.py assets/bg_dark_wiangkaen_320x240.png src/bg_image_dark.h
  - ภาพต้นทางต้องเป็นภาพที่ลดความสว่างเหลือ ~20% อยู่แล้ว  (เฟิร์มแวร์ gpBgPix() จะคูณ 2.5 เท่าตอนแสดง -> ~50%)
  - ปัดสีเป็น RGB565 แบบ Floyd-Steinberg กันเป็นแถบสี (ภาพมืดมีระดับสีน้อย พอคูณ 2.5 จะเห็นเป็นขั้น)
  - เซฟภาพจำลองสิ่งที่จอจะแสดงจริงไว้ที่ assets/bg_g_preview.png"""
import sys
import numpy as np
from PIL import Image
src, out = sys.argv[1], sys.argv[2]
im = Image.open(src).convert("RGB").resize((320, 240), Image.LANCZOS)
a = np.asarray(im, dtype=np.float64).copy()
h, w, _ = a.shape
mx = np.array([31.0, 63.0, 31.0])
codes = np.zeros((h, w, 3), dtype=np.int64)
for y in range(h):
    rng = range(w) if y % 2 == 0 else range(w - 1, -1, -1)
    d = 1 if y % 2 == 0 else -1
    for x in rng:
        old = a[y, x]
        q = np.clip(np.rint(old / 255.0 * mx), 0, mx)
        codes[y, x] = q
        err = old - q / mx * 255.0
        if 0 <= x + d < w: a[y, x + d] += err * 7 / 16
        if y + 1 < h:
            if 0 <= x - d < w: a[y + 1, x - d] += err * 3 / 16
            a[y + 1, x] += err * 5 / 16
            if 0 <= x + d < w: a[y + 1, x + d] += err * 1 / 16
vals = ((codes[..., 0] << 11) | (codes[..., 1] << 5) | codes[..., 2]).flatten()
with open(out, "w") as f:
    f.write("#pragma once\n#include <pgmspace.h>\n\n")
    f.write("// Image size: 320x240, RGB565 format (20% brightness for high contrast)\n")
    f.write("// พื้นหลังหน้า G1-G5 (สร้างด้วย tools/img2bg_g.py ; gpBgPix() คูณความสว่าง 2.5 เท่าตอนแสดง)\n")
    f.write("const uint16_t bg_image[76800] PROGMEM = {\n")
    for i in range(0, len(vals), 16):
        f.write("  " + ", ".join("0x%04X" % v for v in vals[i:i + 16]) + ",\n")
    f.write("};\n")
shown = np.minimum(mx.astype(np.int64), codes * 5 // 2) / mx * 255.0          # ตรงกับ gpBgPix() ในเฟิร์มแวร์
Image.fromarray(np.rint(shown).astype(np.uint8)).save("assets/bg_g_preview.png")
print("ok", out)
