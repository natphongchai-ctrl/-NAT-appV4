// ============================================================
//  PAGE 23-27 : GAUGE PAGES H1..H5  (ชุดพื้นดำเรียบ 5 หน้า  -  320x240 เต็มจอ  -  เพิ่มจากไฟล์ gauge_pages.inc ที่ส่งมา)
//   H1 = วงล้อ RPM + การ์ด TPS/TEMP/AFR + แถว INJ/IGT/BAT
//   H2 = แถบ RPM + ตัวเลข RPM ใหญ่ + AFR + การ์ด TPS/TEMP/MODE
//   H3 = เกจเข็ม + AFR + รายการ TPS/TEMP/INJ/IGT/BAT + แผง RPM
//   H4 = RPM ใหญ่ + แถบ + การ์ด AFR/TEMP/TPS/BAT
//   H5 = ตาราง "ข้อมูลรวม" (ค่าทุกช่องจาก ECU)
//  ปัดซ้าย/ขวา = สลับหน้า   แตะ = กลับเมนู   (เข้าจาก MENU > GAUGES H 1-5 / ALL DATA H)
//  ไฟล์นี้ถูก #include จาก ui.cpp ต่อจาก gauge_pages2.inc (ชื่อฟังก์ชัน/ค่าคงที่ใช้ prefix hp*/H*_ ไม่ชนกับ gp*/G*_)
// ============================================================

// ---------- สีตามภาพ ----------
// หน้า H ตามโหมดกลางวัน/กลางคืน -> สีพวกนี้ต้องเปลี่ยนตามธีม (เดิมเป็นค่าคงที่โทนมืด: กลางวันแถบรอบที่ "ดับ" ดำสนิทดูเหมือนติด, ข้อความรองเกือบมองไม่เห็นบนพื้นขาว)
#define H_EDGE   K_BLUE                                                          /* กรอบฟ้า (กลางคืน = 0,163,252 เหมือนเดิม) */
#define H_LBL    (g_themeDay ? rgb565(70, 85, 108) : rgb565(160, 178, 205))      /* หน่วย / ข้อความรอง */
#define H_BAROFF (g_themeDay ? rgb565(200, 212, 228) : rgb565(4, 18, 32))        /* แถบ RPM ส่วนที่ยังไม่ติด */
#define H_TICKMAJ (g_themeDay ? rgb565(25, 35, 50) : rgb565(220, 232, 245))     /* ขีดเกจหลัก */
#define H_TICKMIN (g_themeDay ? rgb565(110, 125, 145) : rgb565(120, 138, 160))   /* ขีดเกจรอง */
constexpr uint16_t H_BAR0   = rgb565(0, 84, 200);     // แถบ RPM ปลายซ้าย
constexpr uint16_t H_BAR1   = rgb565(0, 205, 255);    // แถบ RPM ปลายขวา
constexpr float    H_A0 = -125.0f, H_SWEEP = 230.0f;  // มุมเริ่ม/มุมกวาดของวงล้อ (0 = ขึ้นบน)

// ---------- พื้นหลังลายธงหมากรุก (ธงเข้าเส้นชัย) ----------
constexpr uint16_t H_FLAG = rgb565(44, 52, 68);       // ช่องสว่างของธง (อีกช่องเป็นสีดำ)
constexpr int H_FLAG_SZ = 12;
#define HP_FLAG_BG 0          // 1 = พื้นหลังลายธงหมากรุก, 0 = พื้นดำเรียบ
static void hpBg() {
  g_bgHook = nullptr;                    // พื้นดำเรียบ ไม่ดึงภาพพื้นหลัง
  tft.fillScreen(N_BG);
#if HP_FLAG_BG
  for (int y = 0; y * H_FLAG_SZ < SCREEN_H; y++)
    for (int x = 0; x * H_FLAG_SZ < SCREEN_W; x++)
      if ((x + y) & 1) tft.fillRect(x * H_FLAG_SZ, y * H_FLAG_SZ, H_FLAG_SZ, H_FLAG_SZ, H_FLAG);
#endif
}

// ---------- ฟอนต์ตัวเลข anti-alias บนพื้นสีทึบ ----------
static const NumFont* const HP_NF[5] = {&NF_S, &NF_M, &NF_L, &NF_LL, &NF_XL};      // ตัวเลข Oxanium Bold (ฟอนต์เดียวกับหน้า G/S)
static int hpNfWidth(const NumFont& f, const char* s) {
  int w = 0; NfGlyph g;
  for (; *s; s++) { int i = nfIndex(*s); if (i < 0) continue; memcpy_P(&g, &f.g[i], sizeof g); w += g.adv; }
  return w;
}
static inline uint16_t hpBlend(uint16_t bg, uint16_t fg, uint8_t a5) {      // a5 = 0..32
  uint32_t b = ((uint32_t)bg | ((uint32_t)bg << 16)) & 0x07E0F81FUL;
  uint32_t f = ((uint32_t)fg | ((uint32_t)fg << 16)) & 0x07E0F81FUL;
  uint32_t r = (((f - b) * a5) >> 5) + b; r &= 0x07E0F81FUL;
  return (uint16_t)((r & 0xFFFF) | (r >> 16));
}
// al: 0 ซ้าย 1 กลาง 2 ขวา ; pref = ขนาดฟอนต์ที่ต้องการ (0..4) ถ้าไม่พอดีกล่องจะลดลงเอง
static void hpNum(int x, int y, int w, int h, uint8_t al, const char* s, uint16_t col, uint16_t bg, int pref) {
  int fi = pref;
  while (fi > 0 && (hpNfWidth(*HP_NF[fi], s) > w || HP_NF[fi]->asc > h)) fi--;
  const NumFont& f = *HP_NF[fi];
  uint16_t* buf = (uint16_t*)malloc((size_t)w * h * sizeof(uint16_t));
  if (!buf) return;
  for (int i = 0, n = w * h; i < n; i++) buf[i] = bg;
  const int tw = hpNfWidth(f, s);
  int cx = al == 0 ? 0 : (al == 1 ? (w - tw) / 2 : w - tw);
  const int base = (h + f.asc) / 2;
  NfGlyph g;
  for (; *s; s++) {
    int gi = nfIndex(*s); if (gi < 0) continue;
    memcpy_P(&g, &f.g[gi], sizeof g);
    const int nb = (g.w + 1) / 2;
    for (int j = 0; j < g.h; j++) {
      int py = base + g.yo + j; if (py < 0 || py >= h) continue;
      for (int i = 0; i < g.w; i++) {
        int px = cx + g.xo + i; if (px < 0 || px >= w) continue;
        uint8_t v = pgm_read_byte(f.bmp + g.off + j * nb + (i >> 1));
        uint8_t a = (i & 1) ? (v & 15) : (v >> 4);
        if (!a) continue;
        uint16_t& d = buf[py * w + px];
        int v32 = (a * 32 + 7) / 15;                                   // เพิ่มคอนทราสต์ขอบตัวเลข -> คมขึ้น
        v32 = v32 <= 10 ? 0 : (v32 >= 21 ? 32 : (v32 - 10) * 32 / 11);
        if (v32 <= 0) continue;
        d = v32 >= 32 ? col : hpBlend(d, col, (uint8_t)v32);
      }
    }
    cx += g.adv;
  }
  tft.setSwapBytes(true);
  tft.pushImage(x, y, w, h, buf);
  tft.setSwapBytes(false);
  free(buf);
}

// ---------- ช่องค่าสด (วาดใหม่เฉพาะตอนค่า/สีเปลี่ยน) ----------
enum { HV_RPM, HV_TPS, HV_TEMP, HV_AFR, HV_INJ, HV_IGT, HV_BAT, HV_MODE, HV_O2, HV_STFT, HV_LTFT, HV_IAT, HV_MAP, HV_INJ3 };
struct HpV { int16_t x, y, w, h; uint8_t al, pref, id; uint16_t col; uint16_t lc; char last[10]; bool ok; };
static HpV hpv[16];
static int hpvN = 0;
static void hpvAdd(int x, int y, int w, int h, uint8_t al, uint8_t pref, uint8_t id, uint16_t col) {
  if (hpvN >= 16) return;
  HpV& v = hpv[hpvN++];
  v.x = x; v.y = y; v.w = w; v.h = h; v.al = al; v.pref = pref; v.id = id; v.col = col; v.lc = 0; v.last[0] = 0; v.ok = false;
}
static void hpFmt(uint8_t id, char* b, size_t n) {
  switch (id) {
    case HV_RPM:  snprintf(b, n, "%d", ((int)(sRpm + 0.5f) + 5) / 10 * 10); break;      // เหมือน HOME
    case HV_TPS:  fmtInt(b, n, tpsShown()); break;
    case HV_TEMP: fmtInt(b, n, sEot); break;
    case HV_AFR:  snprintf(b, n, "%.1f", sAfr); break;
    case HV_INJ:  snprintf(b, n, "%.2f", D.injMs); break;
    case HV_INJ3: snprintf(b, n, "%.3f", D.injMs); break;
    case HV_IGT:  snprintf(b, n, "%.1f", D.spark); break;
    case HV_BAT:  snprintf(b, n, "%.1f", sBatt); break;
    case HV_MODE: snprintf(b, n, "%u", D.mode); break;
    case HV_O2:   snprintf(b, n, "%.2f", D.o2V); break;
    case HV_STFT: snprintf(b, n, "%.3f", D.stft); break;
    case HV_LTFT: snprintf(b, n, "%.3f", D.ltft); break;
    case HV_IAT:  if (D.hasIat) snprintf(b, n, "%d", (int)(D.iatC + 0.5f)); else snprintf(b, n, "--"); break;
    case HV_MAP:  if (D.hasMap) snprintf(b, n, "%d", (int)(D.mapKpa + 0.5f)); else snprintf(b, n, "--"); break;
    default: snprintf(b, n, "--");
  }
}
static void hpvUpdate(bool force = false) {
  char s[10];
  for (int i = 0; i < hpvN; i++) {
    HpV& v = hpv[i];
    hpFmt(v.id, s, sizeof s);
    uint16_t c = v.col;                                     // สี/เงื่อนไขแจ้งเตือนเหมือนหน้า HOME
    switch (v.id) {
      case HV_TEMP: if (sEot >= EOT_CRIT || g_tempAct) c = K_RED; break;
      case HV_MODE: case HV_LTFT: case HV_STFT: if (g_bounceAct) c = K_RED; break;
      case HV_AFR:  c = colAfrN(sAfr); break;
      case HV_RPM:  c = colRpm((float)(((int)(sRpm + 0.5f) + 5) / 10 * 10)); break;
    }
    if (!force && v.ok && c == v.lc && strcmp(s, v.last) == 0) continue;
    hpNum(v.x, v.y, v.w, v.h, v.al, s, c, N_BG, v.pref);
    strncpy(v.last, s, sizeof v.last - 1); v.last[sizeof v.last - 1] = 0;
    v.lc = c; v.ok = true;
  }
}

// ---------- ไฟเปลี่ยนเกียร์ (Shift light) : ถึงรอบที่ตั้งไว้ -> จอทั้งจอกระพริบ (สลับสีกลับขั้วของจอ ไม่ต้องวาดหน้าใหม่) ----------
static bool hpInv = false;
static void hpFlashSet(bool inv) {
  if (inv == hpInv) return;
  hpInv = inv;
  tft.invertDisplay((SCREEN_INVERT ? true : false) != inv);
}
static void hpShiftFlash(uint32_t now) { hpFlashSet(g_shiftAct && ((now / alertPeriod(2)) & 1)); }

// ---------- กรอบ / ป้าย ----------
static void hpCard(int x, int y, int w, int h, uint16_t edge, int c = 7) { chamfer2(x, y, w, h, c, edge, N_BG); }
static void hpLbl(int x, int y, const char* s, uint16_t col, uint8_t font = 2, uint8_t datum = TL_DATUM) { txt(x, y, s, font, col, N_BG, datum); }

// ---------- แถบ RPM (ไล่สีน้ำเงิน -> ฟ้า) ----------
struct HpBar {
  int x = 0, y = 0, w = 0, h = 0, px = -1;
  void init(int x_, int y_, int w_, int h_) { x = x_; y = y_; w = w_; h = h_; px = -1; }
  void set(float f) {
    if (f < 0) f = 0; if (f > 1) f = 1;
    int nx = (int)(f * w + 0.5f);
    int a = px < 0 ? 0 : min(px, nx), b = px < 0 ? w : max(px, nx);
    for (int i = a; i < b; i++) {
      uint16_t c = i < nx ? lerpc(H_BAR0, H_BAR1, (float)i / (float)(w - 1)) : H_BAROFF;
      tft.drawFastVLine(x + i, y, h, c);
    }
    px = nx;
  }
};
static void hpScale(int x0, int x1, int y, int stepK, uint8_t font = 2) {          // ตัวเลขสเกล 0..RPM_MAX (พันรอบ) เหนือแถบ
  const int kmax = (int)(RPM_MAX / 1000.0f + 0.5f);
  char b[4];
  for (int k = 0; k <= kmax; k += stepK) {
    snprintf(b, sizeof b, "%d", k);
    int x = x0 + (int)((float)(x1 - x0) * k / kmax);
    hpLbl(x, y, b, C_TXT, font, k == 0 ? TL_DATUM : (k == kmax ? TR_DATUM : TC_DATUM));
  }
}

// ---------- วงล้อ RPM ----------
static uint16_t hpArcZone(float f) {                         // น้ำเงิน -> แดง (โซนแดงเริ่ม RPM_WARN)
  float r = f * RPM_MAX;
  if (r >= RPM_WARN) return rgb565(252, 24, 40);
  return lerpc(rgb565(0, 120, 255), rgb565(0, 190, 255), r / RPM_WARN);
}
static void hpTicks(int cx, int cy, int r0, int r1, int major, int minorPer, uint16_t cMaj, uint16_t cMin) {
  const int kmax = (int)(RPM_MAX / 1000.0f + 0.5f);
  const int n = kmax * minorPer;
  for (int i = 0; i <= n; i++) {
    bool mj = (i % minorPer) == 0;
    float a = (H_A0 + H_SWEEP * i / n) * (float)DEG_TO_RAD;
    int rr = mj ? r0 : r0 + (r1 - r0) / 3;
    tft.drawLine(cx + (int)lroundf(rr * sinf(a)), cy - (int)lroundf(rr * cosf(a)),
                 cx + (int)lroundf(r1 * sinf(a)), cy - (int)lroundf(r1 * cosf(a)), mj ? cMaj : cMin);
  }
  (void)major;
}
static void hpNeedle(int cx, int cy, float frac, int len, int hw, uint16_t col) {
  float a = (H_A0 + H_SWEEP * frac) * (float)DEG_TO_RAD;
  float sa = sinf(a), ca = cosf(a);
  int tx = cx + (int)lroundf(len * sa), ty = cy - (int)lroundf(len * ca);
  int bx1 = cx + (int)lroundf(hw * ca), by1 = cy + (int)lroundf(hw * sa);
  int bx2 = cx - (int)lroundf(hw * ca), by2 = cy - (int)lroundf(hw * sa);
  tft.fillTriangle(tx, ty, bx1, by1, bx2, by2, col);
}
static void hpStripe(int x0, int x1, uint16_t c) {                // แถบเฉียงขอบล่างจอ
  tft.fillTriangle(x0 + 16, 222, x1 + 16, 222, x1, 239, c);
  tft.fillTriangle(x0 + 16, 222, x1, 239, x0, 239, c);
}
static float hpRpmFrac() { float f = sRpm / RPM_MAX; return f < 0 ? 0 : (f > 1 ? 1 : f); }

// ============================================================
//  G1 : วงล้อ RPM + การ์ด
// ============================================================
static SegArc h1Arc;
constexpr int H1_CX = 93, H1_CY = 95;
static void h1Enter() {
  hpBg();
  tft.fillCircle(H1_CX, H1_CY, 86, N_BG);
  tft.drawCircle(H1_CX, H1_CY, 87, rgb565(0, 140, 215));
  tft.drawCircle(H1_CX, H1_CY, 86, dimc(H_EDGE, 2));
  h1Arc.init(H1_CX, H1_CY, 60, 72, H_A0, H_SWEEP, 64, hpArcZone); h1Arc.dimN = 2; h1Arc.gap = -0.35f;   // ต่อเนื่อง ไม่มีขีดคั่น
  hpLbl(H1_CX, H1_CY + 12, "RPM", H_LBL, 2, TC_DATUM);
  hpLbl(H1_CX, H1_CY + 36, "x1000", H_LBL, 1, TC_DATUM);
  hpvN = 0;
  hpvAdd(H1_CX - 40, H1_CY - 26, 80, 38, 1, 4, HV_RPM, C_TXT);
  // การ์ดขวา
  hpCard(190, 6, 126, 52, H_EDGE);   hpLbl(198, 10, "TPS", K_SKY);  hpLbl(308, 12, "%", H_LBL, 1, TR_DATUM);
  hpCard(190, 63, 126, 52, K_ORG);   hpLbl(198, 67, "TEMP", K_ORG); hpLbl(308, 69, "C", H_LBL, 1, TR_DATUM);
  hpCard(190, 120, 126, 60, K_LIME); hpLbl(198, 124, "AFR", K_LIME); hpLbl(308, 126, "A/F", H_LBL, 1, TR_DATUM);
  hpvAdd(232, 24, 76, 32, 2, 3, HV_TPS, C_TXT);
  hpvAdd(232, 81, 76, 32, 2, 3, HV_TEMP, C_TXT);
  hpvAdd(222, 138, 86, 40, 2, 4, HV_AFR, K_LIME);
  // แถวล่าง
  hpCard(4, 188, 100, 48, H_EDGE);   hpLbl(12, 192, "INJ", C_TXT);  hpLbl(98, 194, "ms", H_LBL, 1, TR_DATUM);
  hpCard(110, 188, 100, 48, H_EDGE); hpLbl(118, 192, "IGT", C_TXT); hpLbl(204, 194, "deg", H_LBL, 1, TR_DATUM);
  hpCard(216, 188, 100, 48, H_EDGE); hpLbl(224, 192, "BAT", C_TXT); hpLbl(310, 194, "V", H_LBL, 1, TR_DATUM);
  hpvAdd(10, 207, 88, 28, 2, 2, HV_INJ, C_TXT);
  hpvAdd(116, 207, 88, 28, 2, 2, HV_IGT, C_TXT);
  hpvAdd(222, 207, 88, 28, 2, 2, HV_BAT, C_TXT);
  hpvUpdate(true);
  h1Arc.set(hpRpmFrac());
}
static void h1Update(uint32_t now) { hpShiftFlash(now); h1Arc.set(hpRpmFrac()); hpvUpdate(); }

// ============================================================
//  G2 : แถบ RPM + การ์ด
// ============================================================
static HpBar h2Bar;
static void h2Enter() {
  hpBg();
  tft.fillRect(0, 0, 320, 19, N_BG);
  hpScale(12, 308, 3, 2, 2);
  hpCard(6, 20, 308, 22, H_EDGE, 6);
  h2Bar.init(10, 24, 300, 14);
  hpvN = 0;
  hpCard(6, 48, 188, 78, H_EDGE);
  hpLbl(186, 121, "RPM", H_LBL, 2, BR_DATUM);
  hpvAdd(14, 56, 172, 48, 1, 4, HV_RPM, C_TXT);
  hpCard(6, 132, 188, 80, K_LIME);
  hpLbl(14, 138, "AFR", K_LIME, 4); hpLbl(186, 206, "A/F", H_LBL, 1, BR_DATUM);
  hpvAdd(62, 154, 120, 46, 2, 4, HV_AFR, K_LIME);
  hpCard(200, 48, 114, 52, H_EDGE);  hpLbl(208, 55, "TPS", K_SKY);   hpvAdd(236, 70, 72, 28, 2, 3, HV_TPS, C_TXT);
  hpCard(200, 106, 114, 52, K_ORG);  hpLbl(208, 113, "TEMP", K_ORG); hpvAdd(236, 128, 72, 28, 2, 3, HV_TEMP, C_TXT);
  hpCard(200, 164, 114, 52, K_PURP); hpLbl(208, 171, "MODE", K_PURP); hpvAdd(236, 186, 72, 28, 2, 3, HV_MODE, C_TXT);
  hpvUpdate(true);
  h2Bar.set(hpRpmFrac());
}
static void h2Update(uint32_t now) { hpShiftFlash(now); h2Bar.set(hpRpmFrac()); hpvUpdate(); }

// ============================================================
//  G3 : เกจเข็ม + รายการ
// ============================================================
constexpr int H3_CX = 94, H3_CY = 90;
static float h3Frac = -1;
static void h3Static() {
  tft.fillCircle(H3_CX, H3_CY, 85, N_BG);
  tft.drawCircle(H3_CX, H3_CY, 86, rgb565(0, 150, 225));
  tft.drawCircle(H3_CX, H3_CY, 85, dimc(H_EDGE, 2));
  hpTicks(H3_CX, H3_CY, 71, 80, 1, 2, H_TICKMAJ, H_TICKMIN);
  {                                                       // ตัวเลขรอบ 0..12 (พันรอบ) ในวงเกจ
    const int kmax = (int)(RPM_MAX / 1000.0f + 0.5f);
    char nb[4];
    for (int k = 0; k <= kmax; k++) {
      float a = (H_A0 + H_SWEEP * k / kmax) * (float)DEG_TO_RAD;
      snprintf(nb, sizeof nb, "%d", k);
      hpLbl(H3_CX + (int)lroundf(54 * sinf(a)), H3_CY - (int)lroundf(54 * cosf(a)), nb,
            (k * 1000.0f >= RPM_WARN) ? K_RED : C_TXT, 1, MC_DATUM);
    }
  }
  // โซนแดง (ขวา) เริ่ม RPM_WARN
  SegArc z; z.init(H3_CX, H3_CY, 62, 68, H_A0, H_SWEEP, 48, hpArcZone);
  for (int i = 0; i < 48; i++) if ((i + 0.5f) / 48.0f * RPM_MAX >= RPM_WARN) z.drawSeg(i, 1);
}
static void h3Pivot() {
  tft.fillCircle(H3_CX, H3_CY, 8, K_RED);
  tft.fillCircle(H3_CX, H3_CY, 4, C_TXT);
  hpLbl(H3_CX, H3_CY + 40, "RPM x1000", C_TXT, 2, TC_DATUM);
}
static void h3Enter() {
  hpBg();
  h3Static();
  h3Frac = -1;
  hpvN = 0;
  hpCard(190, 6, 126, 62, K_LIME);
  hpLbl(198, 10, "AFR", K_LIME); hpLbl(308, 12, "A/F", H_LBL, 1, TR_DATUM);
  hpvAdd(214, 26, 94, 40, 2, 4, HV_AFR, K_LIME);
  static const char* L[5]   = {"TPS", "TEMP", "INJ", "IGT", "BAT"};
  static const char* U[5]   = {"%", "C", "ms", "deg", "V"};
  static const uint8_t ID[5] = {HV_TPS, HV_TEMP, HV_INJ, HV_IGT, HV_BAT};
  const uint16_t LC[5] = {K_SKY, K_YEL, C_TXT, C_TXT, C_TXT};
  const uint16_t VC[5] = {K_SKY, K_YEL, C_TXT, C_TXT, C_TXT};
  for (int i = 0; i < 5; i++) {
    int y = 74 + i * 26;
    hpCard(190, y, 126, 24, H_EDGE, 5);
    hpLbl(196, y + 12, L[i], LC[i], 1, ML_DATUM);
    hpLbl(311, y + 12, U[i], H_LBL, 1, MR_DATUM);
    hpvAdd(234, y + 4, 48, 16, 2, 1, ID[i], VC[i]);
  }
  hpCard(4, 190, 176, 46, H_EDGE);
  hpLbl(14, 213, "RPM", C_TXT, 4, ML_DATUM);
  hpvAdd(76, 194, 98, 38, 2, 3, HV_RPM, C_TXT);
  hpvUpdate(true);
  h3Pivot();
}
static void h3Update(uint32_t now) { hpShiftFlash(now);
  float f = hpRpmFrac();
  if (fabsf(f - h3Frac) > 0.002f) {
    if (h3Frac >= 0) hpNeedle(H3_CX, H3_CY, h3Frac, 44, 3, N_BG);       // ลบเข็มเก่า
    hpNeedle(H3_CX, H3_CY, f, 44, 3, K_RED);
    h3Pivot();
    h3Frac = f;
  }
  hpvUpdate();
}

// ============================================================
//  G4 : RPM ใหญ่ + แถบ + การ์ด
// ============================================================
static HpBar h4Bar;
static void h4Enter() {
  hpBg();
  hpvN = 0;
  hpCard(4, 4, 312, 92, H_EDGE, 8);
  hpvAdd(40, 10, 240, 56, 1, 4, HV_RPM, C_TXT);
  hpLbl(160, 76, "RPM", H_LBL, 2, TC_DATUM);
  hpCard(4, 100, 312, 46, H_EDGE, 6);
  hpScale(14, 304, 103, 3, 2);
  h4Bar.init(12, 120, 296, 18);
  hpCard(4, 150, 150, 40, K_LIME);  hpLbl(12, 170, "AFR", K_LIME, 2, ML_DATUM);  hpLbl(148, 183, "A/F", H_LBL, 1, BR_DATUM);
  hpCard(166, 150, 150, 40, H_EDGE); hpLbl(174, 170, "TEMP", C_TXT, 2, ML_DATUM); hpLbl(310, 183, "C", H_LBL, 1, BR_DATUM);
  hpCard(4, 196, 150, 40, H_EDGE);  hpLbl(12, 216, "TPS", C_TXT, 2, ML_DATUM);   hpLbl(148, 229, "%", H_LBL, 1, BR_DATUM);
  hpCard(166, 196, 150, 40, H_EDGE); hpLbl(174, 216, "BAT", C_TXT, 2, ML_DATUM);  hpLbl(310, 229, "V", H_LBL, 1, BR_DATUM);
  hpvAdd(62, 154, 66, 32, 2, 3, HV_AFR, K_LIME);
  hpvAdd(226, 154, 74, 32, 2, 3, HV_TEMP, C_TXT);
  hpvAdd(70, 200, 68, 32, 2, 3, HV_TPS, C_TXT);
  hpvAdd(226, 200, 74, 32, 2, 3, HV_BAT, C_TXT);
  hpvUpdate(true);
  h4Bar.set(hpRpmFrac());
}
static void h4Update(uint32_t now) { hpShiftFlash(now); h4Bar.set(hpRpmFrac()); hpvUpdate(); }

// ============================================================
//  G5 : ตาราง "ข้อมูลรวม"
// ============================================================
static Field fH5St;
static void h5Status(bool force) {
  const char* s; uint16_t c;
  switch (ST) {
    case ECU_ONLINE: s = "พร้อม";     c = K_LIME; break;
    case ECU_CONNECTING:           s = "เชื่อมต่อ"; c = K_YEL;  break;
    default:                       s = "ปิด";       c = H_LBL;  break;
  }
  if (force) fH5St.reset();
  fH5St.draw(s, c);
}
static void h5Enter() {
  hpBg();
  hpvN = 0;
  tft.fillRect(0, 0, 320, 31, N_BG);
  hpLbl(8, 3, "ข้อมูลรวม", C_TXT, 4);
  tft.drawRoundRect(196, 6, 44, 20, 4, K_LIME);
  hpLbl(218, 16, "ECU", K_LIME, 2, MC_DATUM);
  fH5St.set(312, 16, 0, 2, MR_DATUM, N_BG); fH5St.reset();
  static const char* L[12]   = {"RPM", "TPS", "TEMP", "VBAT", "AFR", "O2", "INJ", "IGT", "STFT", "LTFT", "MODE", "IAT"};
  static const char* U[12]   = {"rpm", "%", "C", "V", "A/F", "V", "ms", "deg", "x", "x", "x", "C"};
  static const uint8_t ID[12] = {HV_RPM, HV_TPS, HV_TEMP, HV_BAT, HV_AFR, HV_O2, HV_INJ3, HV_IGT, HV_STFT, HV_LTFT, HV_MODE, HV_IAT};
  for (int i = 0; i < 12; i++) {                       // เรียงซ้ายก่อนขวาทีละแถว
    int col = i % 2, row = i / 2;
    int x = col ? 163 : 5, y = 33 + row * 29, w = 152, h = 26;
    bool lime = ID[i] == HV_AFR;
    uint16_t ec = lime ? K_LIME : H_EDGE, tc = lime ? K_LIME : C_TXT;
    hpCard(x, y, w, h, ec, 5);
    hpLbl(x + 8, y + h / 2, L[i], tc, 2, ML_DATUM);
    hpLbl(x + w - 7, y + h / 2 + 3, U[i], H_LBL, 1, MR_DATUM);
    hpvAdd(x + 60, y + 3, w - 60 - 34, h - 6, 2, 1, ID[i], tc);
  }
  hpCard(5, 208, 310, 26, K_LIME, 5);
  hpLbl(13, 221, "MAP", K_LIME, 2, ML_DATUM);
  hpLbl(308, 224, "kPa", H_LBL, 1, MR_DATUM);
  hpvAdd(90, 211, 180, 20, 2, 1, HV_MAP, K_LIME);
  hpvUpdate(true);
  h5Status(true);
}
static void h5Update(uint32_t now) { hpShiftFlash(now); hpvUpdate(); h5Status(false); }

// ---------- แตะไม่ทำอะไร (เปลี่ยนหน้าด้วยการปัดซ้าย-ขวา) ----------
static bool hpTap(int, int) { return true; }
static void hpLeave() { hpFlashSet(false); }
