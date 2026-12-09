// ============================================================
//  PAGE 10-14 : GAUGE PAGES G1..G5  (UI 5 หน้า ตามภาพต้นฉบับ  -  320x240 เต็มจอ)
//   G1 = วงล้อ RPM + การ์ด TPS/TEMP/AFR + แถว INJ/IGT/BAT
//   G2 = แถบ RPM + ตัวเลข RPM ใหญ่ + AFR + การ์ด TPS/TEMP/MODE
//   G3 = เกจเข็ม + AFR + รายการ TPS/TEMP/INJ/IGT/BAT + แผง RPM
//   G4 = RPM ใหญ่ + แถบ + การ์ด AFR/TEMP/TPS/BAT
//   G5 = ตาราง "ข้อมูลรวม" (ค่าทุกช่องจาก ECU)
//  ปัดซ้าย/ขวา = สลับ G1..G5   แตะ = กลับเมนู   (เข้าจาก MENU > GAUGES / ALL DATA)
//  ไฟล์นี้ถูก #include จาก ui.cpp (ใช้ตัวช่วย/สี/ข้อมูล D ร่วมกับหน้าอื่น)
// ============================================================

// ---------- สีตามภาพ ----------
constexpr uint16_t G_EDGE   = rgb565(0, 163, 252);    // กรอบฟ้า
constexpr uint16_t G_LBL    = rgb565(160, 178, 205);  // หน่วย / ข้อความรอง
constexpr uint16_t G_BAR0   = rgb565(0, 84, 200);     // แถบ RPM ปลายซ้าย
constexpr uint16_t G_BAR1   = rgb565(0, 205, 255);    // แถบ RPM ปลายขวา
constexpr uint16_t G_BAROFF = rgb565(4, 18, 32);
constexpr float    G_A0 = -125.0f, G_SWEEP = 230.0f;  // มุมเริ่ม/มุมกวาดของวงล้อ (0 = ขึ้นบน)

// ---------- พื้นหลังลายธงหมากรุก (ธงเข้าเส้นชัย) ----------
#include "bg_image_dark.h"

// ---------- พื้นหลังรูปภาพ 320x240 ----------
// ตัวช่วยดึงสีภาพพื้นหลัง (พร้อมเร่งแสงให้ชัดบนจอจริง)
// ---------- พื้นหลังหน้า S1-S8 (ภาพ bg_s_image.h) + "พื้นที่พิเศษ" ทับบนภาพ ----------
//  kind 0 = กระจกมืด (สี่เหลี่ยม)  1 = กระจกมืด (วงกลม x,y = จุดศูนย์กลาง, w = รัศมี)
//  kind 2 = สีทึบ c0 (สี่เหลี่ยม)  3 = ไล่สีแนวนอน c0 -> c1
//  ข้อความ/ตัวเลขที่วาดทับจะดึงพื้นหลังจากฟังก์ชันนี้ (ผ่าน gpBgPix) จึงกลืนกับการ์ดเสมอ
#include "bg_s_image.h"
static bool g_sImg = false;
struct SArea { int16_t x, y, w, h; uint8_t kind; uint16_t c0, c1; };
static SArea sAr[40];
static int sArN = 0;
// ความโปร่งของการ์ด: GLASS_LEVEL = 2 -> 25% (ทึบ) / 1 -> 50% / 0 -> 62.5% (โปร่งมาก) ; ภาพพื้นหลังเห็นทะลุการ์ด
#define GLASS_LEVEL 0
static inline uint16_t dim25(uint16_t c) {
#if GLASS_LEVEL == 2
  return (c >> 2) & 0x39E7;
#elif GLASS_LEVEL == 1
  return (c >> 1) & 0x7BEF;
#else
  return (((c >> 1) & 0x7BEF) + ((c >> 3) & 0x18E3));
#endif
}
static uint16_t sPix(int x, int y) {
  const uint16_t c = pgm_read_word(&bg_s_image[y * SCREEN_W + x]);
  for (int i = sArN - 1; i >= 0; i--) {
    const SArea& a = sAr[i];
    if (a.kind == 1) {
      const int dx = x - a.x, dy = y - a.y;
      if (dx * dx + dy * dy <= (int)a.w * a.w) return dim25(c);
      continue;
    }
    if (x < a.x || x >= a.x + a.w || y < a.y || y >= a.y + a.h) continue;
    if (a.kind == 0) return dim25(c);
    if (a.kind == 2) return a.c0;
    return lerpc(a.c0, a.c1, a.w > 1 ? (float)(x - a.x) / (float)(a.w - 1) : 0.0f);
  }
  return c;
}
static inline uint16_t gpBgPix(int x, int y) {
  if (g_sImg) return sPix(x, y);
  uint16_t c = pgm_read_word(&bg_image[y * SCREEN_W + x]);
  uint32_t r = min(31, ((c >> 11) & 0x1F) * 5 / 2);
  uint32_t g = min(63, ((c >> 5) & 0x3F) * 5 / 2);
  uint32_t b = min(31, (c & 0x1F) * 5 / 2);
  return (r << 11) | (g << 5) | b;
}

static bool g_gpSolid = false;   // true = หน้า S1-S8 (พื้นดำล้วน ไม่ดึงภาพพื้นหลัง/ไม่วาดขอบตัวอักษร)
static void gpBg() {
  static uint16_t line[320];
  tft.setSwapBytes(true);
  for (int y = 0; y < SCREEN_H; y++) {
    for (int x = 0; x < SCREEN_W; x++) line[x] = gpBgPix(x, y);
    tft.pushImage(0, y, SCREEN_W, 1, line);
  }
  tft.setSwapBytes(false);
}

// คืนภาพพื้นหลัง (รวมการ์ด/พื้นที่พิเศษ) ลงจอเป็นสี่เหลี่ยม
static void gpRestore(int x, int y, int w, int h) {
  static uint16_t line[320];
  if (x < 0) { w += x; x = 0; }
  if (y < 0) { h += y; y = 0; }
  if (x + w > SCREEN_W) w = SCREEN_W - x;
  if (y + h > SCREEN_H) h = SCREEN_H - y;
  if (w <= 0 || h <= 0) return;
  tft.setSwapBytes(true);
  for (int j = 0; j < h; j++) {
    for (int i = 0; i < w; i++) line[i] = gpBgPix(x + i, y + j);
    tft.pushImage(x, y + j, w, 1, line);
  }
  tft.setSwapBytes(false);
}
// ข้อความบนหน้า S : พื้นหลังของกล่องข้อความดึงจากภาพ/การ์ด (โปร่ง ไม่เป็นกล่องดำ)
static void sHookCopy(int x, int y, int w, int h, uint16_t* buf) {
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++) {
      const int px = x + i, py = y + j;
      buf[j * w + i] = (px < 0 || px >= SCREEN_W || py < 0 || py >= SCREEN_H) ? 0 : gpBgPix(px, py);
    }
}

// ---------- ฟอนต์ตัวเลข anti-alias โปร่งใสบนภาพพื้นหลัง ----------
static const NumFont* const GP_NF[5] = {&NF_S, &NF_M, &NF_L, &NF_LL, &NF_XL};
static int gpNfWidth(const NumFont& f, const char* s) {
  int w = 0; NfGlyph g;
  for (; *s; s++) { int i = nfIndex(*s); if (i < 0) continue; memcpy_P(&g, &f.g[i], sizeof g); w += g.adv; }
  return w;
}
static inline uint16_t gpBlend(uint16_t bg, uint16_t fg, uint8_t a5) {
  uint32_t b = ((uint32_t)bg | ((uint32_t)bg << 16)) & 0x07E0F81FUL;
  uint32_t f = ((uint32_t)fg | ((uint32_t)fg << 16)) & 0x07E0F81FUL;
  uint32_t r = (((f - b) * a5) >> 5) + b; r &= 0x07E0F81FUL;
  return (uint16_t)((r & 0xFFFF) | (r >> 16));
}
static void gpNum(int x, int y, int w, int h, uint8_t al, const char* s, uint16_t col, uint16_t bg, int pref) {
  (void)bg;
  int fi = pref;
  while (fi > 0 && (gpNfWidth(*GP_NF[fi], s) > w || GP_NF[fi]->asc > h)) fi--;
  const NumFont& f = *GP_NF[fi];
  uint16_t* buf = (uint16_t*)malloc((size_t)w * h * sizeof(uint16_t));
  if (!buf) return;
  // ดึงภาพพื้นหลังมาเป็นพื้นหลังของกล่องตัวเลขแทนสีดำ
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++)
      buf[j * w + i] = g_gpSolid ? bg : gpBgPix(x + i, y + j);
  const int tw = gpNfWidth(f, s);
  int cx = al == 0 ? 0 : (al == 1 ? (w - tw) / 2 : w - tw);
  const int base = (h + f.asc) / 2;
  NfGlyph g;

  // รอบที่ 1: วาดขอบดำ (Outline) รอบตัวเลข
  int cx_bg = cx;
  for (const char* p = s; *p; p++) {
    int gi = nfIndex(*p); if (gi < 0) continue;
    memcpy_P(&g, &f.g[gi], sizeof g);
    const int nb = (g.w + 1) / 2;
    for (int j = 0; j < g.h; j++) {
      for (int i = 0; i < g.w; i++) {
        uint8_t v = pgm_read_byte(f.bmp + g.off + j * nb + (i >> 1));
        uint8_t a = (i & 1) ? (v & 15) : (v >> 4);
        if (a < 6) continue;
        for (int dy = -1; dy <= 1; dy++) {
          for (int dx = -1; dx <= 1; dx++) {
            int px = cx_bg + g.xo + i + dx;
            int py = base + g.yo + j + dy;
            if (px >= 0 && px < w && py >= 0 && py < h) buf[py * w + px] = N_BG;
          }
        }
      }
    }
    cx_bg += g.adv;
  }

  // รอบที่ 2: วาดตัวเลขสีจริงทับตรงกลาง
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
        int v32 = (a * 32 + 7) / 15;
        v32 = v32 <= 10 ? 0 : (v32 >= 21 ? 32 : (v32 - 10) * 32 / 11);
        if (v32 <= 0) continue;
        d = v32 >= 32 ? col : gpBlend(d, col, (uint8_t)v32);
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
enum { GV_RPM, GV_TPS, GV_TEMP, GV_AFR, GV_INJ, GV_IGT, GV_BAT, GV_MODE, GV_O2, GV_STFT, GV_LTFT, GV_IAT, GV_MAP, GV_INJ3, GV_SPEED, GV_MAXSPD };
static float g_spdMax = 0;                                     // ความเร็วสูงสุด (หน้า S6)
struct GpV { int16_t x, y, w, h; uint8_t al, pref, id; uint16_t col; uint16_t lc; char last[10]; bool ok; };
static GpV gpv[20];
static int gpvN = 0;
static void gpvAdd(int x, int y, int w, int h, uint8_t al, uint8_t pref, uint8_t id, uint16_t col) {
  if (gpvN >= 20) return;
  GpV& v = gpv[gpvN++];
  v.x = x; v.y = y; v.w = w; v.h = h; v.al = al; v.pref = pref; v.id = id; v.col = col; v.lc = 0; v.last[0] = 0; v.ok = false;
}
static void gpFmt(uint8_t id, char* b, size_t n) {
  switch (id) {
    case GV_RPM:  snprintf(b, n, "%d", ((int)(sRpm + 0.5f) + 5) / 10 * 10); break;      // เหมือน HOME
    case GV_TPS:  fmtInt(b, n, tpsShown()); break;
    case GV_TEMP: fmtInt(b, n, sEot); break;
    case GV_AFR:  snprintf(b, n, "%.1f", sAfr); break;
    case GV_INJ:  snprintf(b, n, "%.2f", D.injMs); break;
    case GV_INJ3: snprintf(b, n, "%.3f", D.injMs); break;
    case GV_IGT:  snprintf(b, n, "%.1f", D.spark); break;
    case GV_BAT:  snprintf(b, n, "%.1f", sBatt); break;
    case GV_MODE: snprintf(b, n, "%u", D.mode); break;
    case GV_O2:   snprintf(b, n, "%.2f", D.o2V); break;
    case GV_STFT: snprintf(b, n, "%.3f", D.stft); break;
    case GV_LTFT: snprintf(b, n, "%.3f", D.ltft); break;
    case GV_SPEED: fmtSpeed(b, n); break;
    case GV_MAXSPD: snprintf(b, n, "%d", (int)(g_spdMax + 0.5f)); break;
    case GV_IAT:  if (D.hasIat) snprintf(b, n, "%d", (int)(D.iatC + 0.5f)); else snprintf(b, n, "--"); break;
    case GV_MAP:  if (D.hasMap) snprintf(b, n, "%d", (int)(D.mapKpa + 0.5f)); else snprintf(b, n, "--"); break;
    default: snprintf(b, n, "--");
  }
}
static void gpvUpdate(bool force = false) {
  char s[10];
  for (int i = 0; i < gpvN; i++) {
    GpV& v = gpv[i];
    gpFmt(v.id, s, sizeof s);
    uint16_t c = v.col;                                     // สี/เงื่อนไขแจ้งเตือนเหมือนหน้า HOME
    switch (v.id) {
      case GV_TEMP: if (sEot >= EOT_CRIT || g_tempAct) c = K_RED; break;
      case GV_MODE: case GV_LTFT: case GV_STFT: if (g_bounceAct) c = K_RED; break;
      case GV_AFR:  c = colAfrN(sAfr); break;
      case GV_RPM:  c = colRpm((float)(((int)(sRpm + 0.5f) + 5) / 10 * 10)); break;
      case GV_SPEED: c = colSpeed(); break;
    }
    if (!force && v.ok && c == v.lc && strcmp(s, v.last) == 0) continue;
    gpNum(v.x, v.y, v.w, v.h, v.al, s, c, N_BG, v.pref);
    strncpy(v.last, s, sizeof v.last - 1); v.last[sizeof v.last - 1] = 0;
    v.lc = c; v.ok = true;
  }
}

// ---------- ไฟเปลี่ยนเกียร์ (Shift light) : ถึงรอบที่ตั้งไว้ -> จอทั้งจอกระพริบ (สลับสีกลับขั้วของจอ ไม่ต้องวาดหน้าใหม่) ----------
static bool gpInv = false;
static void gpFlashSet(bool inv) {
  if (inv == gpInv) return;
  gpInv = inv;
  tft.invertDisplay((SCREEN_INVERT ? true : false) != inv);
}
static void gpShiftFlash(uint32_t now) { gpFlashSet(g_shiftAct && ((now / alertPeriod(2)) & 1)); }

// ---------- กรอบ / ป้าย (โปร่งใส) ----------
static void gpCard(int x, int y, int w, int h, uint16_t edge, int c = 7) { tft.drawRoundRect(x, y, w, h, c, edge); }
static void gpLbl(int x, int y, const char* s, uint16_t col, uint8_t font = 2, uint8_t datum = TL_DATUM) {
  if (g_gpSolid) { txt(x, y, s, font, col, N_BG, datum); return; }
  txt(x - 1, y, s, font, N_BG, N_BG, datum);
  txt(x + 1, y, s, font, N_BG, N_BG, datum);
  txt(x, y - 1, s, font, N_BG, N_BG, datum);
  txt(x, y + 1, s, font, N_BG, N_BG, datum);
  txt(x, y, s, font, col, N_BG, datum);
}

// ---------- แถบ RPM (ไล่สีน้ำเงิน -> ฟ้า) ----------
struct GpBar {
  int x = 0, y = 0, w = 0, h = 0, px = -1;
  uint16_t c0 = G_BAR0, c1 = G_BAR1;  // สีปลายซ้าย/ขวา
  uint8_t seg = 0;                    // >0 = เว้นร่องทุก ๆ seg พิกเซล
  bool redZone = false;               // true = ช่วงเกิน RPM_WARN เป็นสีแดง (ติด) / แดงเข้ม (ดับ)
  void init(int x_, int y_, int w_, int h_) { x = x_; y = y_; w = w_; h = h_; px = -1; }
  void set(float f) {
    if (f < 0) f = 0; if (f > 1) f = 1;
    int nx = (int)(f * w + 0.5f);
    int a = px < 0 ? 0 : min(px, nx), b = px < 0 ? w : max(px, nx);
    for (int i = a; i < b; i++) {
      const bool red = redZone && ((float)i / (float)w * RPM_MAX >= RPM_WARN);
      uint16_t c = i < nx ? (red ? rgb565(252, 24, 40) : lerpc(c0, c1, (float)i / (float)(w - 1))) : (red ? rgb565(70, 10, 16) : G_BAROFF);
      if (seg && (i % seg) == seg - 1) c = N_BG;
      tft.drawFastVLine(x + i, y, h, c);
    }
    px = nx;
  }
};
static void gpScale(int x0, int x1, int y, int stepK, uint8_t font = 2) {          // ตัวเลขสเกล 0..RPM_MAX (พันรอบ) เหนือแถบ
  const int kmax = (int)(RPM_MAX / 1000.0f + 0.5f);
  char b[4];
  for (int k = 0; k <= kmax; k += stepK) {
    snprintf(b, sizeof b, "%d", k);
    int x = x0 + (int)((float)(x1 - x0) * k / kmax);
    gpLbl(x, y, b, C_TXT, font, k == 0 ? TL_DATUM : (k == kmax ? TR_DATUM : TC_DATUM));
  }
}

// ---------- วงล้อ RPM ----------
static uint16_t gpArcZone(float f) {                         // น้ำเงิน -> แดง (โซนแดงเริ่ม RPM_WARN)
  float r = f * RPM_MAX;
  if (r >= RPM_WARN) return rgb565(252, 24, 40);
  return lerpc(rgb565(0, 120, 255), rgb565(0, 190, 255), r / RPM_WARN);
}
static void gpTicks(int cx, int cy, int r0, int r1, int major, int minorPer, uint16_t cMaj, uint16_t cMin) {
  const int kmax = (int)(RPM_MAX / 1000.0f + 0.5f);
  const int n = kmax * minorPer;
  for (int i = 0; i <= n; i++) {
    bool mj = (i % minorPer) == 0;
    float a = (G_A0 + G_SWEEP * i / n) * (float)DEG_TO_RAD;
    int rr = mj ? r0 : r0 + (r1 - r0) / 3;
    tft.drawLine(cx + (int)lroundf(rr * sinf(a)), cy - (int)lroundf(rr * cosf(a)),
                 cx + (int)lroundf(r1 * sinf(a)), cy - (int)lroundf(r1 * cosf(a)), mj ? cMaj : cMin);
  }
  (void)major;
}
static void gpNeedle(int cx, int cy, float frac, int len, int hw, uint16_t col) {
  float a = (G_A0 + G_SWEEP * frac) * (float)DEG_TO_RAD;
  float sa = sinf(a), ca = cosf(a);
  int tx = cx + (int)lroundf(len * sa), ty = cy - (int)lroundf(len * ca);
  int bx1 = cx + (int)lroundf(hw * ca), by1 = cy + (int)lroundf(hw * sa);
  int bx2 = cx - (int)lroundf(hw * ca), by2 = cy - (int)lroundf(hw * sa);
  tft.fillTriangle(tx, ty, bx1, by1, bx2, by2, col);
}
// ลบเข็มเก่าด้วยการคืนภาพพื้นหลังเฉพาะพิกเซลของสามเหลี่ยมเข็ม (ไม่ทิ้งรอยดำบนภาพ)
static void gpNeedleErase(int cx, int cy, float frac, int len, int hw) {
  float a = (G_A0 + G_SWEEP * frac) * (float)DEG_TO_RAD;
  float sa = sinf(a), ca = cosf(a);
  int X[3] = { cx + (int)lroundf(len * sa), cx + (int)lroundf(hw * ca), cx - (int)lroundf(hw * ca) };
  int Y[3] = { cy - (int)lroundf(len * ca), cy + (int)lroundf(hw * sa), cy - (int)lroundf(hw * sa) };
  int y0 = min(Y[0], min(Y[1], Y[2])) - 1, y1 = max(Y[0], max(Y[1], Y[2])) + 1;
  static uint16_t line[320];
  tft.setSwapBytes(true);
  for (int y = y0; y <= y1; y++) {
    if (y < 0 || y >= SCREEN_H) continue;
    int xa = 9999, xb = -9999;
    for (int e = 0; e < 3; e++) {
      int ax = X[e], ay = Y[e], bx = X[(e + 1) % 3], by = Y[(e + 1) % 3];
      if ((y < min(ay, by) - 1) || (y > max(ay, by) + 1)) continue;
      if (ay == by) { xa = min(xa, min(ax, bx)); xb = max(xb, max(ax, bx)); continue; }
      int yy = constrain(y, min(ay, by), max(ay, by));
      int xx = ax + (bx - ax) * (yy - ay) / (by - ay);
      xa = min(xa, xx); xb = max(xb, xx);
    }
    if (xa > xb) continue;
    xa = max(0, xa - 2); xb = min(SCREEN_W - 1, xb + 2);
    int w = xb - xa + 1; if (w <= 0) continue;
    for (int i = 0; i < w; i++) line[i] = gpBgPix(xa + i, y);
    tft.pushImage(xa, y, w, 1, line);
  }
  tft.setSwapBytes(false);
}
static void gpStripe(int x0, int x1, uint16_t c) {                // แถบเฉียงขอบล่างจอ
  tft.fillTriangle(x0 + 16, 222, x1 + 16, 222, x1, 239, c);
  tft.fillTriangle(x0 + 16, 222, x1, 239, x0, 239, c);
}
static float gpRpmFrac() { float f = sRpm / RPM_MAX; return f < 0 ? 0 : (f > 1 ? 1 : f); }

// ============================================================
//  G1 : วงล้อ RPM + การ์ด
// ============================================================
static SegArc g1Arc;
constexpr int G1_CX = 93, G1_CY = 95;
static void g1Enter() {
  gpBg();
 // tft.fillCircle(G1_CX, G1_CY, 86, N_BG);
  tft.drawCircle(G1_CX, G1_CY, 87, rgb565(0, 140, 215));
  tft.drawCircle(G1_CX, G1_CY, 86, dimc(G_EDGE, 2));
  g1Arc.init(G1_CX, G1_CY, 60, 72, G_A0, G_SWEEP, 64, gpArcZone); g1Arc.dimN = 2; g1Arc.gap = -0.35f;   // ต่อเนื่อง ไม่มีขีดคั่น
  gpLbl(G1_CX, G1_CY + 12, "RPM", G_LBL, 2, TC_DATUM);
  gpLbl(G1_CX, G1_CY + 36, "x1000", G_LBL, 1, TC_DATUM);
  gpvN = 0;
  gpvAdd(G1_CX - 40, G1_CY - 26, 80, 38, 1, 4, GV_RPM, C_TXT);
  // การ์ดขวา
  gpCard(190, 6, 126, 52, G_EDGE);   gpLbl(198, 10, "TPS", K_SKY);  gpLbl(308, 12, "%", G_LBL, 1, TR_DATUM);
  gpCard(190, 63, 126, 52, K_ORG);   gpLbl(198, 67, "TEMP", K_ORG); gpLbl(308, 69, "C", G_LBL, 1, TR_DATUM);
  gpCard(190, 120, 126, 60, K_LIME); gpLbl(198, 124, "AFR", K_LIME); gpLbl(308, 126, "A/F", G_LBL, 1, TR_DATUM);
  gpvAdd(232, 24, 76, 32, 2, 3, GV_TPS, C_TXT);
  gpvAdd(232, 81, 76, 32, 2, 3, GV_TEMP, C_TXT);
  gpvAdd(222, 138, 86, 40, 2, 4, GV_AFR, K_LIME);
  // แถวล่าง
  gpCard(4, 188, 100, 48, G_EDGE);   gpLbl(12, 192, "INJ", C_TXT);  gpLbl(98, 194, "ms", G_LBL, 1, TR_DATUM);
  gpCard(110, 188, 100, 48, G_EDGE); gpLbl(118, 192, "IGT", C_TXT); gpLbl(204, 194, "deg", G_LBL, 1, TR_DATUM);
  gpCard(216, 188, 100, 48, G_EDGE); gpLbl(224, 192, "BAT", C_TXT); gpLbl(310, 194, "V", G_LBL, 1, TR_DATUM);
  gpvAdd(10, 207, 88, 28, 2, 2, GV_INJ, C_TXT);
  gpvAdd(116, 207, 88, 28, 2, 2, GV_IGT, C_TXT);
  gpvAdd(222, 207, 88, 28, 2, 2, GV_BAT, C_TXT);
  gpvUpdate(true);
  g1Arc.set(gpRpmFrac());
}
static void g1Update(uint32_t now) { gpShiftFlash(now); g1Arc.set(gpRpmFrac()); gpvUpdate(); }

// ============================================================
//  G2 : แถบ RPM + การ์ด
// ============================================================
static GpBar g2Bar;
static void g2Enter() {
  gpBg();
 // tft.fillRect(0, 0, 320, 19, N_BG);
  gpScale(12, 308, 3, 2, 2);
  gpCard(6, 20, 308, 22, G_EDGE, 6);
  g2Bar.init(10, 24, 300, 14);
  gpvN = 0;
  gpCard(6, 48, 188, 78, G_EDGE);
  gpLbl(186, 121, "RPM", G_LBL, 2, BR_DATUM);
  gpvAdd(14, 56, 172, 48, 1, 4, GV_RPM, C_TXT);
  gpCard(6, 132, 188, 80, K_LIME);
  gpLbl(14, 138, "AFR", K_LIME, 4); gpLbl(186, 206, "A/F", G_LBL, 1, BR_DATUM);
  gpvAdd(62, 154, 120, 46, 2, 4, GV_AFR, K_LIME);
  gpCard(200, 48, 114, 52, G_EDGE);  gpLbl(208, 55, "TPS", K_SKY);   gpvAdd(236, 68, 72, 30, 2, 3, GV_TPS, C_TXT);
  gpCard(200, 106, 114, 52, K_ORG);  gpLbl(208, 113, "TEMP", K_ORG); gpvAdd(236, 126, 72, 30, 2, 3, GV_TEMP, C_TXT);
  gpCard(200, 164, 114, 52, K_PURP); gpLbl(208, 171, "MODE", K_PURP); gpvAdd(236, 184, 72, 30, 2, 3, GV_MODE, C_TXT);
  gpvUpdate(true);
  g2Bar.set(gpRpmFrac());
}
static void g2Update(uint32_t now) { gpShiftFlash(now); g2Bar.set(gpRpmFrac()); gpvUpdate(); }

// ============================================================
//  G3 : เกจเข็ม + รายการ
// ============================================================
constexpr int G3_CX = 94, G3_CY = 90;
static float g3Frac = -1;
static void g3Static() {
 // tft.fillCircle(G3_CX, G3_CY, 85, N_BG);
  tft.drawCircle(G3_CX, G3_CY, 86, rgb565(0, 150, 225));
  tft.drawCircle(G3_CX, G3_CY, 85, dimc(G_EDGE, 2));
  gpTicks(G3_CX, G3_CY, 71, 80, 1, 2, rgb565(220, 232, 245), rgb565(120, 138, 160));
  {                                                       // ตัวเลขรอบ 0..12 (พันรอบ) ในวงเกจ
    const int kmax = (int)(RPM_MAX / 1000.0f + 0.5f);
    char nb[4];
    for (int k = 0; k <= kmax; k++) {
      float a = (G_A0 + G_SWEEP * k / kmax) * (float)DEG_TO_RAD;
      snprintf(nb, sizeof nb, "%d", k);
      gpLbl(G3_CX + (int)lroundf(54 * sinf(a)), G3_CY - (int)lroundf(54 * cosf(a)), nb,
            (k * 1000.0f >= RPM_WARN) ? K_RED : C_TXT, 1, MC_DATUM);
    }
  }
  // โซนแดง (ขวา) เริ่ม RPM_WARN
  SegArc z; z.init(G3_CX, G3_CY, 62, 68, G_A0, G_SWEEP, 48, gpArcZone);
  for (int i = 0; i < 48; i++) if ((i + 0.5f) / 48.0f * RPM_MAX >= RPM_WARN) z.drawSeg(i, 1);
}
static void g3Pivot() {
  tft.fillCircle(G3_CX, G3_CY, 8, K_RED);
  tft.fillCircle(G3_CX, G3_CY, 4, C_TXT);
  gpLbl(G3_CX, G3_CY + 40, "RPM x1000", C_TXT, 2, TC_DATUM);
}
static void g3Enter() {
  gpBg();
  g3Static();
  g3Frac = -1;
  gpvN = 0;
  gpCard(190, 6, 126, 62, K_LIME);
  gpLbl(198, 10, "AFR", K_LIME); gpLbl(308, 12, "A/F", G_LBL, 1, TR_DATUM);
  gpvAdd(214, 26, 94, 40, 2, 4, GV_AFR, K_LIME);
  static const char* L[5]   = {"TPS", "TEMP", "INJ", "IGT", "BAT"};
  static const char* U[5]   = {"%", "C", "ms", "deg", "V"};
  static const uint8_t ID[5] = {GV_TPS, GV_TEMP, GV_INJ, GV_IGT, GV_BAT};
  const uint16_t LC[5] = {K_SKY, K_YEL, C_TXT, C_TXT, C_TXT};
  const uint16_t VC[5] = {K_SKY, K_YEL, C_TXT, C_TXT, C_TXT};
  for (int i = 0; i < 5; i++) {
    int y = 74 + i * 26;
    gpCard(190, y, 126, 24, G_EDGE, 5);
    gpLbl(196, y + 12, L[i], LC[i], 1, ML_DATUM);
    gpLbl(311, y + 12, U[i], G_LBL, 1, MR_DATUM);
    gpvAdd(234, y + 4, 48, 16, 2, 1, ID[i], VC[i]);
  }
  gpCard(4, 190, 176, 46, G_EDGE);
  gpLbl(14, 213, "RPM", C_TXT, 4, ML_DATUM);
  gpvAdd(76, 194, 98, 38, 2, 3, GV_RPM, C_TXT);
  gpvUpdate(true);
  g3Pivot();
}
static void g3Update(uint32_t now) { gpShiftFlash(now);
  float f = gpRpmFrac();
  if (fabsf(f - g3Frac) > 0.002f) {
    if (g3Frac >= 0) gpNeedleErase(G3_CX, G3_CY, g3Frac, 44, 3);        // ลบเข็มเก่า (คืนภาพพื้นหลัง)
    gpNeedle(G3_CX, G3_CY, f, 44, 3, K_RED);
    g3Pivot();
    g3Frac = f;
  }
  gpvUpdate();
}

// ============================================================
//  G4 : RPM ใหญ่ + แถบ + การ์ด
// ============================================================
static GpBar g4Bar;
static void g4Enter() {
  gpBg();
  gpvN = 0;
  gpCard(4, 4, 312, 92, G_EDGE, 8);
  gpvAdd(40, 10, 240, 56, 1, 4, GV_RPM, C_TXT);
  gpLbl(160, 76, "RPM", G_LBL, 2, TC_DATUM);
  gpCard(4, 100, 312, 46, G_EDGE, 6);
  gpScale(14, 304, 103, 2, 2);
  g4Bar.init(12, 120, 296, 18);
  gpCard(4, 150, 150, 40, K_LIME);  gpLbl(12, 170, "AFR", K_LIME, 2, ML_DATUM);  gpLbl(148, 183, "A/F", G_LBL, 1, BR_DATUM);
  gpCard(166, 150, 150, 40, G_EDGE); gpLbl(174, 170, "TEMP", C_TXT, 2, ML_DATUM); gpLbl(310, 183, "C", G_LBL, 1, BR_DATUM);
  gpCard(4, 196, 150, 40, G_EDGE);  gpLbl(12, 216, "TPS", C_TXT, 2, ML_DATUM);   gpLbl(148, 229, "%", G_LBL, 1, BR_DATUM);
  gpCard(166, 196, 150, 40, G_EDGE); gpLbl(174, 216, "BAT", C_TXT, 2, ML_DATUM);  gpLbl(310, 229, "V", G_LBL, 1, BR_DATUM);
  gpvAdd(66, 154, 62, 32, 2, 3, GV_AFR, K_LIME);
  gpvAdd(228, 154, 66, 32, 2, 3, GV_TEMP, C_TXT);
  gpvAdd(66, 200, 66, 32, 2, 3, GV_TPS, C_TXT);
  gpvAdd(228, 200, 66, 32, 2, 3, GV_BAT, C_TXT);
  gpvUpdate(true);
  g4Bar.set(gpRpmFrac());
}
static void g4Update(uint32_t now) { gpShiftFlash(now); g4Bar.set(gpRpmFrac()); gpvUpdate(); }

// ============================================================
//  G5 : ตาราง "ข้อมูลรวม"
// ============================================================
static Field fG5St;
static void g5Status(bool force) {
  const char* s; uint16_t c;
  switch (ST) {
    case ECU_ONLINE: s = "พร้อม";     c = K_LIME; break;
    case ECU_CONNECTING:           s = "เชื่อมต่อ"; c = K_YEL;  break;
    default:                       s = "ปิด";       c = G_LBL;  break;
  }
  if (force) fG5St.reset();
  fG5St.draw(s, c);
}
static void g5Enter() {
  gpBg();
  gpvN = 0;
 // tft.fillRect(0, 0, 320, 31, N_BG);
  gpLbl(8, 3, "ข้อมูลรวม", C_TXT, 4);
  tft.drawRoundRect(196, 6, 44, 20, 4, K_LIME);
  gpLbl(218, 16, "ECU", K_LIME, 2, MC_DATUM);
  fG5St.set(312, 16, 0, 2, MR_DATUM, N_BG); fG5St.reset();
  static const char* L[12]   = {"RPM", "TPS", "TEMP", "VBAT", "AFR", "O2", "INJ", "IGT", "STFT", "LTFT", "MODE", "IAT"};
  static const char* U[12]   = {"rpm", "%", "C", "V", "A/F", "V", "ms", "deg", "x", "x", "x", "C"};
  static const uint8_t ID[12] = {GV_RPM, GV_TPS, GV_TEMP, GV_BAT, GV_AFR, GV_O2, GV_INJ3, GV_IGT, GV_STFT, GV_LTFT, GV_MODE, GV_IAT};
  for (int i = 0; i < 12; i++) {                       // เรียงซ้ายก่อนขวาทีละแถว
    int col = i % 2, row = i / 2;
    int x = col ? 163 : 5, y = 33 + row * 29, w = 152, h = 26;
    bool lime = ID[i] == GV_AFR;
    uint16_t ec = lime ? K_LIME : G_EDGE, tc = lime ? K_LIME : C_TXT;
    gpCard(x, y, w, h, ec, 5);
    gpLbl(x + 8, y + h / 2, L[i], tc, 2, ML_DATUM);
    gpLbl(x + w - 7, y + h / 2 + 3, U[i], G_LBL, 1, MR_DATUM);
    gpvAdd(x + 56, y + 3, w - 56 - 36, h - 6, 2, 1, ID[i], tc);
  }
  gpCard(5, 208, 310, 26, K_LIME, 5);
  gpLbl(13, 221, "MAP", K_LIME, 2, ML_DATUM);
  gpLbl(308, 224, "kPa", G_LBL, 1, MR_DATUM);
  gpvAdd(90, 211, 180, 20, 2, 1, GV_MAP, K_LIME);
  gpvUpdate(true);
  g5Status(true);
}
static void g5Update(uint32_t now) { gpShiftFlash(now); gpvUpdate(); g5Status(false); }

// ---------- แตะไม่ทำอะไร (เปลี่ยนหน้าด้วยการปัดซ้าย-ขวา) ----------
static bool gpTap(int, int) { return true; }
static void gpLeave() { gpFlashSet(false); }
