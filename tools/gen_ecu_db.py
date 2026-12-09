#!/usr/bin/env python3
"""สร้างตารางรหัส ECU -> รุ่นรถ/เบอร์กล่อง : src/ecu_db.h
ใช้:  python3 tools/gen_ecu_db.py docs/ecu_list.txt src/ecu_db.h
ไฟล์ต้นทาง = TSV  รุ่น<TAB>ปี<TAB>ECU ID(hex 5 ไบต์)<TAB>เบอร์ชิ้นส่วน<TAB>ผู้ผลิต<TAB>MCU<TAB>ขนาด...
แถวที่ ECU ID ไม่ใช่ hex 10 หลัก (พิมพ์ผิด) หรือซ้ำ จะถูกข้ามและแจ้งไว้ตอนรัน"""
import re, sys
src, out = sys.argv[1], sys.argv[2]
rows, skipped, seen = [], [], {}
for ln, line in enumerate(open(src, encoding="utf-8"), 1):
    f = line.rstrip("\r\n").split("\t")
    if len(f) < 4:
        continue
    model = re.sub(r"\s+", " ", f[0]).strip()
    year = f[1].strip()
    ident = f[2].strip().upper()
    part = re.sub(r"\s+", " ", f[3]).strip()
    part = part.replace("KOW", "K0W")                       # พิมพ์ O แทน 0 ในเบอร์ Honda
    if part in ("—", "-"):
        part = ""
    if not re.fullmatch(r"[0-9A-F]{10}", ident):
        skipped.append("แถว %d  %s  ID=%r  (ไม่ใช่ hex 10 หลัก)" % (ln, model, ident)); continue
    if ident in seen:
        skipped.append("แถว %d  %s  ID=%s ซ้ำกับแถว %d" % (ln, model, ident, seen[ident])); continue
    seen[ident] = ln
    name = model if year in ("", "—", "-") else "%s %s" % (model, year)
    rows.append((ident, name, part))
rows.sort()
q = lambda s: '"' + s.replace("\\", "\\\\").replace('"', "'") + '"'
with open(out, "w", encoding="utf-8") as o:
    o.write("#pragma once\n#include <Arduino.h>\n\n")
    o.write("// ตารางรหัส ECU Honda (5 ไบต์) -> รุ่นรถ / เบอร์ชิ้นส่วน  %d รุ่น  สร้างด้วย tools/gen_ecu_db.py จาก docs/ecu_list.txt\n" % len(rows))
    o.write("// เรียงตาม ID จากน้อยไปมาก\n")
    o.write("struct EcuDbEntry { uint8_t id[5]; const char* model; const char* part; };\n")
    o.write("static const EcuDbEntry ECU_DB[] = {\n")
    for ident, name, part in rows:
        b = ", ".join("0x" + ident[i:i + 2] for i in range(0, 10, 2))
        o.write("  {{%s}, %s, %s},\n" % (b, q(name), q(part)))
    o.write("};\nstatic const size_t ECU_DB_N = sizeof(ECU_DB) / sizeof(ECU_DB[0]);\n")
print("ok", out, len(rows), "รายการ")
for s in skipped: print("ข้าม:", s)
