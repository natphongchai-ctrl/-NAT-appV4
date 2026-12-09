#include "ui.h"
#include "config.h"
#include "map.h"
#include "splash_logo.h"
#include "splash_chang.h"
#include "thai_font.h"
#include "race_font.h"
#include "num_font.h"
#if HOME_USE_BG
#include "home_bg.h"
#endif
#include "mobile.h"
#include "qr_code.h"
#include <Preferences.h>
#include <math.h>

// ============================================================
//  Dark Racing UI  -  320x240 landscape
//  หน้า: HOME / MAP GRID / PLOT / DATA / DTC / SYS / MENU   (NAT ssk Remap)
// ============================================================

MirrorTFT tft;
static Preferences prefs;

// ---------------- สี ----------------
constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}
static bool g_dayMode = false;     // ผู้ใช้เลือกโหมดกลางวัน (บันทึกใน flash)
static bool g_themeDay = false;    // ธีมที่ใช้งานจริงกับหน้าปัจจุบัน (HOME / G / S พื้นหลังเป็นภาพมืด -> บังคับธีมกลางคืนเสมอ)
static uint16_t C_BG    = 0x0000;
static uint16_t C_PANEL = rgb565(20, 25, 36);
static uint16_t C_EDGE  = rgb565(70, 82, 104);
static uint16_t C_GRID  = rgb565(34, 40, 52);
static uint16_t C_TXT   = rgb565(245, 248, 255);
static uint16_t C_DIM   = rgb565(165, 176, 196);
// สีสถานะ (เปลี่ยนเป็นโทนเข้มอัตโนมัติในโหมดกลางวัน ผ่าน applyTheme)
static uint16_t C_CYAN  = rgb565(2, 240, 253);
static uint16_t C_GREEN = rgb565(42, 249, 51);
static uint16_t C_YEL   = rgb565(253, 238, 3);
static uint16_t C_ORG   = rgb565(254, 144, 2);
static uint16_t C_RED   = rgb565(252, 10, 32);
static uint16_t C_BLUE  = rgb565(0, 163, 252);
static uint16_t C_PURP  = rgb565(199, 26, 249);
static uint16_t C_MAG   = rgb565(250, 14, 252);

static uint16_t lerpc(uint16_t a, uint16_t b, float t) {
  if (t < 0) t = 0; if (t > 1) t = 1;
  int ar = (a >> 11) & 31, ag = (a >> 5) & 63, ab = a & 31;
  int br = (b >> 11) & 31, bg = (b >> 5) & 63, bb = b & 31;
  return (uint16_t)(((int)(ar + (br - ar) * t) << 11) | ((int)(ag + (bg - ag) * t) << 5) | (int)(ab + (bb - ab) * t));
}
// ทำให้สีจางลง n ขั้น : กลางคืน = เข้าหาสีดำ, กลางวัน = เข้าหาพื้นหลังสว่าง (ไม่งั้นช่องที่ "ดับ" จะดูเข้มเหมือนติด)
static inline uint16_t dimc(uint16_t c, uint8_t n) {
  if (g_themeDay) return lerpc(c, C_BG, 1.0f - 1.0f / (float)(1 << n));
  while (n--) c = (c & 0xF7DE) >> 1;
  return c;
}

// ---------------- layout ----------------
constexpr int TOP_H = 22;
constexpr int NAV_Y = 212;
constexpr int CT = TOP_H;            // content top
constexpr int CH = NAV_Y - TOP_H;    // content height = 190
constexpr int NPAGES = 29;     // ทุกหน้าอยู่ในวงปัดเดียวกัน (รวมหน้าตั้งค่า 5 หน้า) ไม่มีเมนู ไม่ต้องกดเข้า
enum { P_HOME = 0, P_GRID, P_PLOT, P_DATA, P_DTC, P_SYS, P_ST_ALERT, P_ST_CAR, P_ST_DISP, P_ST_WIFI, P_ST_QR, P_G1, P_G2, P_G3, P_G4, P_G5, P_S1, P_S2, P_S3, P_S4, P_S5, P_S6, P_S7, P_S8, P_H1, P_H2, P_H3, P_H4, P_H5 };
static const char* PAGE_NAMES[NPAGES] = {"HOME", "GRID", "PLOT", "DATA", "DTC", "SYS", "ALERT", "VEHICLE", "DISPLAY", "PHONE", "QR", "G1", "G2", "G3", "G4", "G5", "S1", "S2", "S3", "S4", "S5", "S6", "S7", "S8", "H1", "H2", "H3", "H4", "H5"};
// ลำดับปัดซ้าย->ขวา (วนครบทุกหน้า) : หน้าเกจ -> GRID/PLOT/DATA/DTC/SYS -> หน้าตั้งค่า 5 หน้า -> กลับ HOME
static const uint8_t PAGE_SEQ[NPAGES] = {P_HOME, P_G1, P_G2, P_G3, P_G4, P_G5, P_S1, P_S2, P_S3, P_S4, P_S5, P_S6, P_S7, P_S8, P_H1, P_H2, P_H3, P_H4, P_H5,
                                         P_GRID, P_PLOT, P_DATA, P_DTC, P_SYS, P_ST_ALERT, P_ST_CAR, P_ST_DISP, P_ST_WIFI, P_ST_QR};
static int seqIndex(int p) { for (int i = 0; i < NPAGES; i++) if (PAGE_SEQ[i] == p) return i; return 0; }
static void gotoPage(int p);

// ---------------- สถานะเครื่อง -> สี ----------------
static uint16_t colEot(float c) {
  if (c < EOT_COLD) return c < 40 ? C_BLUE : C_CYAN;
  if (c <= EOT_HOT) return C_GREEN;
  if (c <= EOT_CRIT) return C_YEL;
  return C_RED;
}
static uint16_t colBatt(float v) {
  if (v < 1.0f) return C_DIM;
  if (v < BATT_LOW) return C_RED;
  if (v < BATT_WARN_LOW) return C_ORG;
  if (v <= BATT_HIGH) return C_GREEN;
  return C_RED;
}
static uint16_t colAfr(float a) {
  if (a < 1.0f) return C_DIM;
  if (a < 12.0f) return C_RED;
  if (a < 13.5f) return C_ORG;
  if (a <= 15.5f) return C_GREEN;
  if (a <= 17.0f) return C_YEL;
  return C_ORG;
}
static uint16_t colRpm(float r) {
  if (r >= RPM_REDLINE) return C_RED;
  if (r >= RPM_WARN) return C_ORG;
  return C_TXT;
}


// ============================================================
//  ภาษา EN / TH  : แปลข้อความตอนวาด (txt) ด้วยตารางคำแปล + ฟอนต์ไทยบิตแมป (thai_font.h)
//  ข้อความที่ไม่มีในตาราง (เช่น RPM, TPS, AFR) จะแสดงเป็นอังกฤษตามเดิม
// ============================================================
static uint8_t g_lang = 0;                 // 0 = EN, 1 = TH
static void savePrefs();
static void langApply();

struct ThTr { const char* en; const char* th; };
static const ThTr TH_TR[] = {
  {"HOME", "หน้าหลัก"}, {"MAP GRID", "กริดแมพ"}, {"PLOT", "กราฟ"}, {"DATA", "ข้อมูล"},
  {"SYS", "ระบบ"}, {"MENU", "เมนู"}, {"BACK", "กลับ"}, {"< BACK", "< กลับ"},
  {"SMART GAUGE", "เกจอัจฉริยะ"}, {"GAUGE", "เกจอัจฉริยะ"}, {"SPEED", "ความเร็ว"},
  {"DEMO MODE", "โหมดทดลอง"}, {"DEMO", "ทดลอง"}, {"ONLINE", "ออนไลน์"}, {"CONNECT", "กำลังต่อ"},
  {"CONNECTING", "กำลังเชื่อมต่อ"}, {"CONNECTING...", "กำลังเชื่อมต่อ..."},
  {"ECU CONNECTED", "ECU เชื่อมต่อแล้ว"}, {"ECU OFFLINE", "ECU ออฟไลน์"},
  {"OFF", "ปิด"}, {"ON", "เปิด"}, {"DISABLED", "ปิดใช้งาน"},
  {"NO ECU", "ไม่ต่อ"}, {"READY", "พร้อม"}, {"WAIT", "รอ"},
  {"REC", "บันทึก"}, {"REC  ON", "บันทึก: เปิด"}, {"SAVE", "เซฟ"}, {"CLEAR", "ล้าง"},
  {"SURE?", "แน่ใจ?"}, {"CONFIRM?", "ยืนยัน?"},
  {"LIVE ON", "ตามสด: เปิด"}, {"LIVE OFF", "ตามสด: ปิด"},
  {"RECORDING AFR / INJ / IGT", "กำลังบันทึก AFR / INJ / IGT"},
  {"REC OFF - SAVED", "หยุดบันทึก - เซฟแล้ว"}, {"REC OFF - SAVE FAILED", "หยุดบันทึก - เซฟไม่สำเร็จ"},
  {"MAP CLEARED", "ล้างแมพแล้ว"}, {"SAVING...", "กำลังเซฟ..."}, {"SAVE FAILED", "เซฟไม่สำเร็จ"},
  {"CSV -> SERIAL 115200", "ส่ง CSV ออก Serial 115200"}, {"CSV SENT", "ส่ง CSV แล้ว"},
  {"NO MEMORY FOR GRAPH", "หน่วยความจำไม่พอสำหรับกราฟ"},
  {"MODE", "โหมด"}, {"GEAR", "เกียร์"}, {"NEUTRAL", "เกียร์ว่าง"}, {"IN GEAR", "ติดเกียร์"},
  {"STATUS", "สถานะ"}, {"ECU ID", "รหัส ECU"}, {"FLASH COUNT", "จำนวนแฟลช"}, {"UPDATE RATE", "อัตราอัปเดต"},
  {"ERRORS", "ข้อผิดพลาด"}, {"FREE HEAP", "หน่วยความจำว่าง"}, {"UPTIME", "เวลาเปิดเครื่อง"}, {"LIGHT", "สว่าง"},
  {"DEMO: ON", "ทดลอง: เปิด"}, {"DEMO: OFF", "ทดลอง: ปิด"}, {"RECONNECT", "ต่อใหม่"},
  {"ECU: ON", "ECU: เปิด"}, {"ECU: OFF", "ECU: ปิด"},
  {"CURRENT", "ปัจจุบัน"}, {"HISTORY", "ประวัติ"}, {"READ", "อ่านรหัส"}, {"RESET ECU", "รีเซ็ต ECU"},
  {"PRESS READ", "กดอ่านรหัส"}, {"NO CODES", "ไม่มีรหัสเสีย"},
  {"Reading codes...", "กำลังอ่านรหัส..."}, {"Read failed (no ECU reply)", "อ่านไม่สำเร็จ (ECU ไม่ตอบ)"},
  {"Clearing codes...", "กำลังลบรหัส..."}, {"Codes cleared OK", "ลบรหัสสำเร็จ"}, {"Clear failed", "ลบไม่สำเร็จ"},
  {"Resetting ECU...", "กำลังรีเซ็ต ECU..."}, {"ECU reset OK", "รีเซ็ต ECU สำเร็จ"}, {"Reset failed", "รีเซ็ตไม่สำเร็จ"},
  {"ECU not connected", "ยังไม่ได้ต่อ ECU"},
  {"ALERT SETTINGS", "ตั้งค่าแจ้งเตือน"}, {"HIGH TEMP ALERT (C)", "แจ้งเตือนเครื่องร้อน (C)"},
  {"SHIFT ALERT (RPM)", "แจ้งเตือนเปลี่ยนเกียร์ (รอบ)"}, {"HIGH TEMP", "เครื่องร้อน!"}, {"SHIFT UP!", "เปลี่ยนเกียร์!"},
  {"HOT!", "ร้อน!"}, {"SHIFT!", "เปลี่ยน!"},
  {"PHONE LINK", "เชื่อมมือถือ"}, {"WI-FI", "ไวไฟ"}, {"NAME", "ชื่อ"}, {"PASS", "รหัส"}, {"OPEN", "เปิดที่"},
  {"PHONES", "มือถือที่ต่อ"}, {"GPS SPEED", "ความเร็ว GPS"}, {"AUTO", "อัตโนมัติ"}, {"PHONE", "มือถือ"},
  {"BOUNCE MODE", "โหมดเด้ง"}, {"QUICK LOCK", "ล็อกโหมดด่วน"}, {"BOUNCE", "เด้ง!"}, {"LOCK", "ล็อก"},
  {"MODEL: AUTO", "รุ่น: ออโต้"}, {"MODEL: AUTO-CTS", "รุ่น: ออโต้-CTS"}, {"MODEL: MANUAL", "รุ่น: เกียร์"}, {"ALERT", "แจ้งเตือน"},
  {"SETTINGS", "ตั้งค่า"}, {"TEMP ALERT", "เตือนเครื่องร้อน"}, {"SHIFT ALERT", "เตือนเปลี่ยนเกียร์"}, {"BOUNCE ALRT", "เตือนโหมดเด้ง"},
  {"MODEL", "รุ่นรถ"}, {"MANUAL", "เกียร์"}, {"LANGUAGE", "ภาษา"}, {"DAY MODE", "โหมดกลางวัน"}, {"MAP REC", "บันทึกแมพ"}, {"DEMO", "ทดลอง"},
  {"NEXT >", "ถัดไป >"}, {"< PREV", "< ก่อนหน้า"}, {"QR", "คิวอาร์"},
  {"VEHICLE", "ตั้งค่ารถ"}, {"DISPLAY", "การแสดงผล"}, {"SCAN QR", "สแกน QR"}, {"SWIPE FOR QR", "ปัดไปหน้า QR"},
  {"WI-FI IS OFF", "ไวไฟปิดอยู่ (เปิดที่หน้าก่อนหน้า)"},
};
// แปลทีละคำ (สำหรับข้อความที่มีตัวเลขปนอยู่ เช่น "CEL 0/15914", "SAVED 120 PTS")
static const ThTr TH_WORDS[] = {
  {"CEL", "ช่อง"}, {"PTS", "จุด"}, {"STEP", "ระยะ"}, {"SAVED", "เซฟแล้ว"}, {"ZOOM", "ซูม"},
  {"Read", "อ่าน"}, {"OK:", "สำเร็จ:"}, {"now", "ปัจจุบัน"}, {"history", "ประวัติ"},
};
[[maybe_unused]] static const char* PAGE_NAMES_TH[NPAGES]  = {"หลัก", "กริด", "กราฟ", "ข้อมูล", "DTC", "ระบบ", "แจ้งเตือน", "รถ", "แสดงผล", "มือถือ", "QR", "G1", "G2", "G3", "G4", "G5", "S1", "S2", "S3", "S4", "S5", "S6", "S7", "S8", "H1", "H2", "H3", "H4", "H5"};            // แถบเมนูล่าง (ช่องแคบ)
static const char* PAGE_TITLES_TH[NPAGES] = {"หน้าหลัก", "กริดแมพ", "กราฟ", "ข้อมูล", "รหัสเสีย (DTC)", "ระบบ", "ตั้งค่าแจ้งเตือน", "ตั้งค่ารถ", "การแสดงผล", "เชื่อมมือถือ", "สแกน QR", "เกจ 1", "เกจ 2", "เกจ 3", "เกจ 4", "ข้อมูลรวม", "แบบ 1", "แบบ 2", "แบบ 3", "แบบ 4", "แบบ 5", "แบบ 6", "แบบ 7", "แบบ 8", "เกจ H1", "เกจ H2", "เกจ H3", "เกจ H4", "ข้อมูลรวม H"};   // หัวเรื่อง

static bool thHasNonAscii(const char* s) { for (; *s; s++) if ((uint8_t)*s >= 0x80) return true; return false; }

// true = out มีข้อความไทย (แปลแล้ว หรือ ต้นฉบับเป็นไทยอยู่แล้ว)
static bool thTranslate(const char* s, char* out, size_t n) {
  if (thHasNonAscii(s)) { strncpy(out, s, n - 1); out[n - 1] = 0; return true; }
  for (const ThTr& t : TH_TR) if (!strcmp(s, t.en)) { strncpy(out, t.th, n - 1); out[n - 1] = 0; return true; }
  bool any = false; size_t o = 0; const char* p = s;
  while (*p && o + 1 < n) {
    if (*p == ' ') { out[o++] = ' '; p++; continue; }
    const char* q = p; while (*q && *q != ' ') q++;
    size_t len = (size_t)(q - p); const char* r = nullptr;
    for (const ThTr& t : TH_WORDS) if (strlen(t.en) == len && !strncmp(p, t.en, len)) { r = t.th; break; }
    if (r) { any = true; for (const char* c = r; *c && o + 1 < n; c++) out[o++] = *c; }
    else   { for (const char* c = p; c < q && o + 1 < n; c++) out[o++] = *c; }
    p = q;
  }
  out[o] = 0;
  return any;
}

static uint32_t thNext(const char*& p) {          // UTF-8 -> code point
  uint8_t c = (uint8_t)*p++;
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0 && *p) { uint32_t u = (c & 0x1F) << 6; u |= (uint8_t)*p++ & 0x3F; return u; }
  if ((c & 0xF0) == 0xE0 && p[0] && p[1]) { uint32_t u = (c & 0x0F) << 12; u |= ((uint8_t)*p++ & 0x3F) << 6; u |= (uint8_t)*p++ & 0x3F; return u; }
  return '?';
}
static bool thGlyphOf(const ThFont& f, uint32_t cp, ThGlyph& g) {
  int i;
  if (cp >= 0x20 && cp <= 0x7E) i = (int)cp - 0x20;
  else if (cp >= 0x0E01 && cp <= 0x0E5B) i = 95 + (int)cp - 0x0E01;
  else return false;
  memcpy_P(&g, &f.g[i], sizeof(ThGlyph));
  return true;
}
// ดึงกลิฟ: อังกฤษ/ตัวเลข (ASCII) ใช้ฟอนต์สปอร์ต RF_*  /  ภาษาไทยใช้ฟอนต์ไทยเดิม TH_*
static bool glyphAny(const ThFont& tf, const ThFont& rf, uint32_t cp, ThGlyph& g, const uint8_t*& bmp) {
  if (cp >= 0x20 && cp <= 0x7E) { memcpy_P(&g, &rf.g[cp - 0x20], sizeof(ThGlyph)); bmp = rf.bmp; return true; }
  if (thGlyphOf(tf, cp, g)) { bmp = tf.bmp; return true; }
  return false;
}
static inline bool thAboveVowel(uint32_t c) { return c == 0x0E31 || (c >= 0x0E34 && c <= 0x0E37) || c == 0x0E47 || c == 0x0E33; }
static inline bool thTone(uint32_t c) { return c >= 0x0E48 && c <= 0x0E4B; }

static int thWidth(const ThFont& tf, const ThFont& rf, const char* s) {
  int w = 0; ThGlyph g; const uint8_t* bm;
  while (*s) { uint32_t cp = thNext(s); if (glyphAny(tf, rf, cp, g, bm)) w += g.adv; }
  return w;
}
// ถ้าตั้งไว้ (หน้า HOME) พื้นหลังของข้อความจะดึงจากภาพพื้นหลังแทนสีทึบ
static void (*g_bgHook)(int x, int y, int w, int h, uint16_t* buf) = nullptr;
// วาดข้อความ (อังกฤษ/ตัวเลข = ฟอนต์สปอร์ต, ไทย = ฟอนต์ไทยเดิม) ประกอบลงบัฟเฟอร์แล้วส่งทีเดียว (ไม่กระพริบ)
static void thDraw(int x, int y, const char* s, uint8_t font, uint16_t fg, uint16_t bg, uint8_t datum, int pad) {
  const ThFont& tf = font <= 1 ? TH_S : (font >= 4 ? TH_L : TH_M);
  const ThFont& rf = font <= 1 ? RF_S : (font >= 4 ? RF_L : RF_M);
  const bool hasTh = thHasNonAscii(s);
  ThGlyph g; const uint8_t* bm;
  thGlyphOf(tf, 0x0E01, g);
  const int thCap = g.h, thLow = tf.desc, raise = font <= 1 ? 2 : (font >= 4 ? 4 : 3);
  thGlyphOf(rf, 'H', g);
  const int rfCap = g.h, topPad = font <= 1 ? 0 : (font >= 4 ? 4 : 3);
  const int capH = hasTh ? thCap : rfCap;
  int w = thWidth(tf, rf, s), W = max(w, pad);
  int col = datum % 3, row = datum / 3; if (datum > 8) { col = 0; row = 0; }
  int lowD = hasTh ? thLow : 0;
  int base = row == 0 ? y + (hasTh ? thCap + 2 : topPad + rfCap) : (row == 1 ? y + (capH + 1) / 2 : y - lowD);
  int xBox = col == 0 ? x : (col == 1 ? x - W / 2 : x - W);
  int xTxt = col == 0 ? x : (col == 1 ? x - w / 2 : x - w);

  // ขอบเขตหมึกจริงของข้อความนี้ (กันล้างทับเส้น/กรอบที่อยู่ติดกัน)
  int inkT = base - (hasTh ? thCap : rfCap), inkB = base;   // กล่องล้างพื้นหลังพอดีกับตัวอักษรจริง (ไม่ทับบรรทัด/ปุ่มข้างเคียง)
  { const char* q = s; uint32_t prev = 0;
    while (*q) {
      uint32_t cp = thNext(q);
      if (!glyphAny(tf, rf, cp, g, bm) || !g.w) { prev = cp; continue; }
      int gy = base + g.yo;
      if (cp >= 0x0E00 && thTone(cp) && thAboveVowel(prev)) gy -= raise;
      inkT = min(inkT, gy); inkB = max(inkB, gy + g.h);
      prev = cp;
    } }
  int top = inkT - 1, bot = inkB + 1, H = bot - top;
  if (W <= 0 || H <= 0) return;

  uint16_t* buf = (uint16_t*)malloc((size_t)W * H * sizeof(uint16_t));
  if (!buf) tft.fillRect(xBox, top, W, H, bg);
  else if (g_bgHook) g_bgHook(xBox, top, W, H, buf);
  else for (size_t i = 0, n = (size_t)W * H; i < n; i++) buf[i] = bg;

  int cx = xTxt; uint32_t prev = 0;
  while (*s) {
    uint32_t cp = thNext(s);
    if (!glyphAny(tf, rf, cp, g, bm)) continue;
    if (g.w) {
      int gy = base + g.yo;
      if (cp >= 0x0E00 && thTone(cp) && thAboveVowel(prev)) gy -= raise;   // วรรณยุกต์ซ้อนบนสระ
      if (buf) {
        const int nb = (g.w + 7) / 8;
        for (int j = 0; j < g.h; j++) {
          int py = gy + j - top; if (py < 0 || py >= H) continue;
          for (int i = 0; i < g.w; i++) {
            if (!(pgm_read_byte(bm + g.off + j * nb + (i >> 3)) & (0x80 >> (i & 7)))) continue;
            int px = cx + g.xo + i - xBox; if (px < 0 || px >= W) continue;
            buf[(size_t)py * W + px] = fg;
          }
        }
      } else tft.drawBitmap(cx + g.xo, gy, bm + g.off, g.w, g.h, fg);
    }
    cx += g.adv; prev = cp;
  }
  if (buf) {
    tft.setSwapBytes(true);
    tft.pushImage(xBox, top, W, H, buf);
    tft.setSwapBytes(false);
    free(buf);
  }
}
static const char* pageTitle(int i) { return g_lang ? PAGE_TITLES_TH[i] : PAGE_NAMES[i]; }

// ---------------- helper วาดข้อความ ----------------
static void txt(int x, int y, const char* s, uint8_t font, uint16_t fg, uint16_t bg,
                uint8_t datum, int pad = 0, uint8_t size = 1) {
  if (size == 1) {                                   // ข้อความปกติ: ฟอนต์สปอร์ต (อังกฤษ/ตัวเลข) + ฟอนต์ไทยเดิม
    if (g_lang) {
      char tb[96];
      if (thTranslate(s, tb, sizeof tb)) { thDraw(x, y, tb, font, fg, bg, datum, pad); return; }
    }
    thDraw(x, y, s, font, fg, bg, datum, pad);
    return;
  }
  tft.setTextSize(size);
  tft.setTextDatum(datum);
  tft.setTextPadding(pad);
  tft.setTextColor(fg, bg);
  tft.drawString(s, x, y, font);
  tft.setTextPadding(0);
  tft.setTextSize(1);
}

// ช่องข้อความที่วาดใหม่เฉพาะตอนค่าเปลี่ยน (ลดการกระพริบ + ลดโหลด SPI)
struct Field {
  int x = 0, y = 0, pad = 0;
  uint8_t font = 2, datum = TL_DATUM, size = 1;
  uint16_t bg = C_BG, lastFg = 0;
  char last[48] = {0};
  bool valid = false;
  void set(int x_, int y_, int pad_, uint8_t font_, uint8_t datum_, uint16_t bg_ = C_BG, uint8_t size_ = 1) {
    x = x_; y = y_; pad = pad_; font = font_; datum = datum_; bg = bg_; size = size_; valid = false;
  }
  void reset() { valid = false; }
  void draw(const char* s, uint16_t fg) {
    if (valid && fg == lastFg && strcmp(s, last) == 0) return;
    strncpy(last, s, sizeof(last) - 1); last[sizeof(last) - 1] = 0;
    lastFg = fg; valid = true;
    txt(x, y, s, font, fg, bg, datum, pad, size);
  }
};

static void button(int x, int y, int w, int h, const char* label, uint16_t fg, uint16_t fill, uint16_t edge) {
  tft.fillRoundRect(x, y, w, h, 5, fill);
  tft.drawRoundRect(x, y, w, h, 5, edge);
  txt(x + w / 2, y + h / 2 + 1, label, 2, fg, fill, MC_DATUM);
}
static bool hit(int px, int py, int x, int y, int w, int h) {
  return px >= x && px < x + w && py >= y && py < y + h;
}
// ปุ่มสลับภาษา EN | TH  (ครึ่งซ้าย = EN, ครึ่งขวา = TH ; ภาษาที่ใช้อยู่ไฮไลต์สีฟ้า)
static void langButton(int x, int y, int w, int h) {
  int hw = w / 2;
  for (int i = 0; i < 2; i++) {
    bool sel = (i == g_lang); int xx = x + i * hw;
    uint16_t fill = sel ? C_CYAN : C_PANEL;
    tft.fillRect(xx, y, hw, h, fill);
    tft.drawRect(xx, y, hw, h, C_EDGE);
    txt(xx + hw / 2, y + h / 2 + 1, i ? "TH" : "EN", 2, sel ? C_BG : C_TXT, fill, MC_DATUM);
  }
}
static bool langTap(int px, int py, int x, int y, int w, int h) {
  if (!hit(px, py, x, y, w, h)) return false;
  uint8_t nl = (px < x + w / 2) ? 0 : 1;
  if (nl != g_lang) { g_lang = nl; langApply(); }
  return true;
}

// ---------------- Segmented arc (อัปเดตเฉพาะส่วนที่เปลี่ยน) ----------------
typedef uint16_t (*ColorFn)(float frac);

struct SegArc {
  int cx = 0, cy = 0, r0 = 0, r1 = 0, n = 0;
  float a0 = 0, sweep = 0;
  ColorFn fn = nullptr;
  float gap = -100.0f;              // -100 = ใช้ค่าเริ่มต้น
  uint8_t dimN = 3;                 // ความมืดของเซกเมนต์ที่ยังไม่ติด (ยิ่งน้อยยิ่งสว่าง)
  bool tip = false;                 // true = เซกเมนต์ปลายสุดที่ติดเป็นสีขาว (เข็ม)
  uint8_t lit[64];
  void init(int cx_, int cy_, int r0_, int r1_, float a0_, float sweep_, int n_, ColorFn f) {
    cx = cx_; cy = cy_; r0 = r0_; r1 = r1_; a0 = a0_; sweep = sweep_; n = n_ > 64 ? 64 : n_; fn = f;
    invalidate();
  }
  void invalidate() { memset(lit, 255, sizeof lit); }
  static void pt(float cx, float cy, float r, float deg, int& x, int& y) {
    float a = deg * (float)DEG_TO_RAD;
    x = (int)lroundf(cx + r * sinf(a));
    y = (int)lroundf(cy - r * cosf(a));
  }
  void drawSeg(int i, uint8_t st) {
    float step = sweep / n;
    float ga = gap > -90.0f ? gap : (step > 3.0f ? 0.7f : 0.35f);   // ช่องว่างระหว่างเซกเมนต์ (gap ติดลบ = ซ้อนกันเล็กน้อย ไม่มีเส้นคั่น)
    float s = a0 + i * step + ga, e = a0 + (i + 1) * step - ga;
    int x0, y0, x1, y1, x2, y2, x3, y3;
    pt(cx, cy, r0, s, x0, y0); pt(cx, cy, r1, s, x1, y1);
    pt(cx, cy, r0, e, x2, y2); pt(cx, cy, r1, e, x3, y3);
    uint16_t zc = fn ? fn((i + 0.5f) / n) : C_CYAN;
    uint16_t c = st == 2 ? 0xFFFF : (st == 1 ? zc : dimc(zc, dimN));
    tft.fillTriangle(x0, y0, x1, y1, x3, y3, c);
    tft.fillTriangle(x0, y0, x3, y3, x2, y2, c);
  }
  void set(float f) {
    if (f < 0) f = 0; if (f > 1) f = 1;
    int k = (int)floorf(f * n + 0.5f);
    for (int i = 0; i < n; i++) {
      uint8_t want = i < k ? 1 : 0;
      if (tip && k > 0 && i == k - 1) want = 2;
      if (lit[i] != want) { drawSeg(i, want); lit[i] = want; }
    }
  }
};

// ---------------- สถานะรวม ----------------
static EcuData D;
static EcuState ST = ECU_OFF;
static float sRpm = 0, sTps = 0, sEot = 0, sBatt = 0, sAfr = 0;
static uint8_t g_bri = 200;
static int g_page = 0;
static uint8_t curDtcCount = 0;
static bool g_mapRec = true;            // กำลังบันทึกตาราง MAP อยู่หรือไม่ (ทำงานทุกหน้า)

// ---- แจ้งเตือน (ตั้งค่าได้จากหน้า SYS > ALERT SETTINGS) ----
constexpr int TEMP_ALERT_MIN = 60, TEMP_ALERT_MAX = 150;          // องศา C
constexpr int SHIFT_ALERT_MIN = 3000, SHIFT_ALERT_MAX = 12000;     // รอบ/นาที
static bool     g_tempOn  = true;
static uint8_t  g_tempC   = 110;       // เตือนเมื่ออุณหภูมิเครื่องยนต์ >= ค่านี้
static bool     g_shiftOn = true;
static uint16_t g_shiftRpm = 9000;     // เตือนเปลี่ยนเกียร์เมื่อรอบ >= ค่านี้
static uint8_t  g_spdSrc = 0;                            // แหล่งความเร็ว: 0 = AUTO (GPS มือถือถ้ามี) 1 = ECU 2 = GPS มือถือเท่านั้น
static bool     g_spdPhone = false;                      // ความเร็วที่แสดงอยู่มาจาก GPS มือถือ
static bool     g_tempAct = false, g_shiftAct = false;   // สถานะเตือนขณะนี้ (มี hysteresis กันกระพริบ)
static bool     g_bounceOn  = true;                      // เปิด/ปิดการแจ้งเตือนโหมดเด้ง (ตั้งที่หน้า SETTINGS)
static bool     g_bounceAct = false;                     // โหมดเด้ง = ECU ยังไม่ล็อกโหมด (ค่าชดเชยวิ่ง/เลขโหมดเปลี่ยน) -> เตือนให้ล็อกโหมดด่วน

// ---------------- ประวัติสำหรับกราฟ ----------------
constexpr int HN = 300;
constexpr int HCH = 5;
static uint8_t hist[HCH][HN];
static int histHead = 0;
static uint32_t histT = 0;
static uint16_t CH_COL[HCH] = {C_CYAN, C_YEL, C_GREEN, C_ORG, C_MAG};          // อัปเดตตามธีมใน applyTheme
static const char* CH_NAME[HCH] = {"RPM", "TPS", "AFR", "SPARK", "INJ%"};
static bool chOn[HCH] = {true, true, true, false, false};

static uint8_t u8n(float f) { if (f < 0) f = 0; if (f > 1) f = 1; return (uint8_t)(f * 255.0f); }
static void histPush() {
  hist[0][histHead] = u8n(D.rpm / RPM_MAX);
  hist[1][histHead] = u8n(D.tps100 / 100.0f);
  hist[2][histHead] = u8n((D.afr - 10.0f) / 10.0f);
  hist[3][histHead] = u8n((D.spark + 10.0f) / 50.0f);
  hist[4][histHead] = u8n(D.injDuty / 60.0f);
  histHead = (histHead + 1) % HN;
}

// ---------------- Backlight ----------------
static void setBrightness(uint8_t v) { g_bri = v; ledcWrite(0, v); }

// ============================================================
//  TOP BAR / NAV BAR
// ============================================================
static Field fTopState, fTopBatt, fTopDtc, fTopRec;
static uint16_t lastDot = 0;

static void topStatic() {
  tft.fillRect(0, 0, SCREEN_W, TOP_H, C_BG);
  for (int x = 0; x < SCREEN_W; x++) tft.drawPixel(x, TOP_H - 1, dimc(lerpc(C_CYAN, C_PURP, x / (float)SCREEN_W), 1));
  for (int x = 0; x < SCREEN_W; x++) tft.drawPixel(x, TOP_H - 2, dimc(lerpc(C_CYAN, C_PURP, x / (float)SCREEN_W), 3));
  txt(150, 11, pageTitle(g_page), 2, C_TXT, C_BG, MC_DATUM);
  fTopState.set(20, 11, 70, 2, ML_DATUM);
  fTopDtc.set(238, 11, 64, 2, MC_DATUM);
  fTopBatt.set(316, 11, 56, 2, MR_DATUM);
  fTopRec.set(104, 11, 44, 2, MC_DATUM); fTopRec.reset();
  fTopState.reset(); fTopDtc.reset(); fTopBatt.reset(); lastDot = 0;
}

static void topUpdate(uint32_t now) {
  const char* s = "OFF"; uint16_t c = C_DIM;
  switch (ST) {
    case ECU_ONLINE:     s = "ONLINE";  c = (curDtcCount > 0 || D.eotC >= EOT_CRIT || g_tempAct) ? C_RED : C_GREEN; break;
    case ECU_CONNECTING: s = "CONNECT"; c = ((now / 400) & 1) ? C_YEL : dimc(C_YEL, 2); break;
    default: break;
  }
  if (c != lastDot) { tft.fillCircle(10, 11, 5, c); lastDot = c; }
  fTopState.draw(s, c);
  if (g_mapRec) fTopRec.draw(((now / 500) & 1) ? "REC" : "rec", C_RED); else fTopRec.draw("", C_BG);
  char b[16];
  if (g_tempAct || g_shiftAct || g_bounceAct) {          // แจ้งเตือนทุกหน้าที่มีแถบบน (กระพริบ)
    bool on = (now / 250) & 1;
    if (!on) fTopDtc.draw("", C_BG);
    else if (g_tempAct) fTopDtc.draw("HOT!", C_RED);
    else if (g_shiftAct) fTopDtc.draw("SHIFT!", C_YEL);
    else fTopDtc.draw("BOUNCE", C_MAG);
  }
  else if (curDtcCount > 0) { snprintf(b, sizeof b, "DTC %u", curDtcCount); fTopDtc.draw(b, C_RED); }
  else fTopDtc.draw("", C_BG);
  if (ST == ECU_ONLINE) { snprintf(b, sizeof b, "%.1fV", sBatt); fTopBatt.draw(b, colBatt(sBatt)); }
  else fTopBatt.draw("--.-V", C_DIM);
}

static void navDraw() {                        // แถบล่าง = ตัวบอกตำแหน่งหน้า (ไม่มีปุ่มกด ใช้ปัดซ้าย-ขวาอย่างเดียว)
  tft.fillRect(0, NAV_Y, SCREEN_W, SCREEN_H - NAV_Y, C_PANEL);
  tft.drawFastHLine(0, NAV_Y, SCREEN_W, C_EDGE);
  const int idx = seqIndex(g_page);
  tft.fillRect(0, NAV_Y + 1, SCREEN_W * (idx + 1) / NPAGES, 3, C_CYAN);
  char b[16]; snprintf(b, sizeof b, "%d / %d", idx + 1, NPAGES);
  txt(160, NAV_Y + 17, b, 2, C_TXT, C_PANEL, MC_DATUM);
  txt(16, NAV_Y + 17, "<", 2, C_CYAN, C_PANEL, MC_DATUM);
  txt(304, NAV_Y + 17, ">", 2, C_CYAN, C_PANEL, MC_DATUM);
}


// ============================================================
//  NAT SMART GAUGE style  (สีดึงจากภาพต้นแบบโดยตรง)
//  พื้นดำ / กรอบตัดมุมซ้ายบน-ขวาล่าง / ตัวเลขเซกเมนต์เอียง
// ============================================================
static uint16_t N_BG    = 0x0000;
static uint16_t N_PANEL = 0x0000;
static uint16_t N_BLUE = rgb565(0, 163, 252), N_YEL = rgb565(253, 238, 3), N_GRN = rgb565(42, 249, 51), N_LBLUE = rgb565(9, 184, 248);   // ซิงก์กับ K_* ใน applyTheme
// ชุดสีไฮไลต์ (สลับโทนเข้มอัตโนมัติในโหมดกลางวัน เพื่อให้อ่านชัดบนพื้นขาว)
static uint16_t K_BLUE  = rgb565(0, 163, 252);
static uint16_t K_YEL   = rgb565(253, 238, 3);
static uint16_t K_AMBER = rgb565(253, 206, 1);
static uint16_t K_CYAN  = rgb565(2, 240, 253);
static uint16_t K_SKY   = rgb565(4, 196, 251);
static uint16_t K_RPM   = rgb565(9, 184, 248);
static uint16_t K_BAT   = rgb565(0, 186, 254);
static uint16_t K_PURP  = rgb565(199, 26, 249);
static uint16_t K_GREEN = rgb565(42, 249, 51);
static uint16_t K_LIME  = rgb565(156, 251, 3);
static uint16_t K_MAPG  = rgb565(91, 249, 62);
static uint16_t K_MAPB  = rgb565(49, 248, 18);
static uint16_t K_MAG   = rgb565(250, 14, 252);
static uint16_t K_MAGB  = rgb565(178, 26, 242);
static uint16_t K_RED   = rgb565(250, 3, 14);
static uint16_t K_ORG   = rgb565(254, 144, 2);
static uint16_t K_ECU   = rgb565(54, 251, 28);
static uint16_t K_HDR   = rgb565(1, 20, 35);
static uint16_t K_GREY  = rgb565(199, 200, 201);

// หน้าที่ใช้พื้นหลังเป็นภาพมืด (HOME, G1-G5, S1-S8) ต้องใช้ธีมกลางคืนเสมอ ไม่งั้นตัวหนังสือดำจมหายบนภาพ ; หน้าอื่น (รวม H1-H5) ตามโหมดกลางวัน
static bool pageUsesDayTheme(int p) {
  return !(p == P_HOME || (p >= P_G1 && p <= P_S8));
}
static void applyTheme() {
  g_themeDay = g_dayMode && pageUsesDayTheme(g_page);
  if (g_themeDay) {
    // --- โหมดกลางวัน (พื้นขาวนวล + ตัวหนังสือและสีไฮไลต์โทนเข้ม) ---
    C_BG    = rgb565(242, 245, 250); // พื้นหลังขาวนวล
    C_PANEL = rgb565(220, 228, 238); // พื้นหลังการ์ดเทาอ่อน
    C_EDGE  = rgb565(120, 135, 155); // ขอบการ์ดเทาเข้ม
    C_GRID  = rgb565(195, 205, 218); // เส้นตาราง
    C_TXT   = rgb565(15, 20, 30);    // ตัวอักษรดำเข้ม
    C_DIM   = rgb565(80, 90, 105);   // ข้อความรองเทาเข้ม
    N_BG    = rgb565(242, 245, 250);
    N_PANEL = rgb565(226, 233, 242);

    // ปรับสีนีออนให้เข้มขึ้นเพื่อตัดกับพื้นขาว
    K_BLUE  = rgb565(0, 105, 200);   // น้ำเงินเข้ม
    K_YEL   = rgb565(195, 115, 0);   // เหลืองอำพันเข้ม (แทนเหลืองสว่าง)
    K_AMBER = rgb565(210, 95, 0);    // ส้มทองเข้ม
    K_CYAN  = rgb565(0, 125, 165);   // ฟ้าอมเขียวเข้ม
    K_SKY   = rgb565(0, 115, 195);   // ฟ้าเข้ม
    K_RPM   = rgb565(0, 100, 190);   // น้ำเงินเข้ม
    K_BAT   = rgb565(0, 110, 185);
    K_PURP  = rgb565(135, 15, 185);  // ม่วงเข้ม
    K_GREEN = rgb565(0, 145, 35);    // เขียวใบไม้เข้ม (ค่า AFR)
    K_LIME  = rgb565(45, 145, 0);    // เขียวมะนาวเข้ม
    K_MAPG  = rgb565(0, 140, 35);
    K_MAPB  = rgb565(0, 130, 30);
    K_MAG   = rgb565(180, 0, 165);   // ชมพูบานเย็นเข้ม
    K_MAGB  = rgb565(145, 0, 135);
    K_RED   = rgb565(215, 0, 15);    // แดงสดเข้ม
    K_ORG   = rgb565(215, 85, 0);    // ส้มเข้ม
    K_ECU   = rgb565(0, 145, 30);
    K_HDR   = rgb565(205, 215, 230);
    K_GREY  = rgb565(110, 115, 125);

    C_CYAN  = rgb565(0, 125, 165);
    C_GREEN = rgb565(0, 145, 35);
    C_YEL   = rgb565(195, 115, 0);
    C_ORG   = rgb565(215, 85, 0);
    C_RED   = rgb565(215, 0, 15);
    C_BLUE  = rgb565(0, 105, 200);
    C_PURP  = rgb565(135, 15, 185);
    C_MAG   = rgb565(180, 0, 165);
  } else {
    // --- โหมดกลางคืน (ต้นฉบับ) ---
    C_BG    = 0x0000;
    C_PANEL = rgb565(20, 25, 36);
    C_EDGE  = rgb565(70, 82, 104);
    C_GRID  = rgb565(34, 40, 52);
    C_TXT   = rgb565(245, 248, 255);
    C_DIM   = rgb565(165, 176, 196);
    N_BG    = 0x0000;
    N_PANEL = 0x0000;

    K_BLUE  = rgb565(0, 163, 252);
    K_YEL   = rgb565(253, 238, 3);
    K_AMBER = rgb565(253, 206, 1);
    K_CYAN  = rgb565(2, 240, 253);
    K_SKY   = rgb565(4, 196, 251);
    K_RPM   = rgb565(9, 184, 248);
    K_BAT   = rgb565(0, 186, 254);
    K_PURP  = rgb565(199, 26, 249);
    K_GREEN = rgb565(42, 249, 51);
    K_LIME  = rgb565(156, 251, 3);
    K_MAPG  = rgb565(91, 249, 62);
    K_MAPB  = rgb565(49, 248, 18);
    K_MAG   = rgb565(250, 14, 252);
    K_MAGB  = rgb565(178, 26, 242);
    K_RED   = rgb565(250, 3, 14);
    K_ORG   = rgb565(254, 144, 2);
    K_ECU   = rgb565(54, 251, 28);
    K_HDR   = rgb565(1, 20, 35);
    K_GREY  = rgb565(199, 200, 201);

    C_CYAN  = rgb565(2, 240, 253);
    C_GREEN = rgb565(42, 249, 51);
    C_YEL   = rgb565(253, 238, 3);
    C_ORG   = rgb565(254, 144, 2);
    C_RED   = rgb565(252, 10, 32);
    C_BLUE  = rgb565(0, 163, 252);
    C_PURP  = rgb565(199, 26, 249);
    C_MAG   = rgb565(250, 14, 252);
  }
  // สีที่คัดลอกมาจาก K_* / C_* ต้องอัปเดตทุกครั้งที่สลับธีม (เดิมคัดลอกครั้งเดียวตอนบูต -> กลางวันได้สีสว่างบนพื้นขาว)
  N_BLUE = K_BLUE; N_YEL = K_YEL; N_GRN = K_GREEN; N_LBLUE = K_RPM;
  CH_COL[0] = C_CYAN; CH_COL[1] = C_YEL; CH_COL[2] = C_GREEN; CH_COL[3] = C_ORG; CH_COL[4] = C_MAG;
}

static uint16_t gradCol(float v, const float* a, const uint16_t* c, int n) {
  if (v <= a[0]) return c[0];
  for (int i = 1; i < n; i++) if (v <= a[i]) return lerpc(c[i - 1], c[i], (v - a[i - 1]) / (a[i] - a[i - 1]));
  return c[n - 1];
}

// กรอบตัดมุมซ้ายบน + ขวาล่าง (ตามภาพ) มีขอบในจาง ๆ
static void chamfer2(int x, int y, int w, int h, int c, uint16_t edge, uint16_t fill = N_PANEL) {
  tft.fillRect(x, y, w, h, fill);
  tft.drawRect(x, y, w, h, edge);
  tft.drawRect(x + 1, y + 1, w - 2, h - 2, dimc(edge, 2));
  tft.fillTriangle(x, y, x + c, y, x, y + c, N_BG);
  tft.fillTriangle(x + w - 1, y + h - 1, x + w - 1 - c, y + h - 1, x + w - 1, y + h - 1 - c, N_BG);
  tft.drawLine(x + c, y, x, y + c, edge);
  tft.drawLine(x + w - 1 - c, y + h - 1, x + w - 1, y + h - 1 - c, edge);
}

// ---------------- ตัวเลข 7 เซกเมนต์แบบเอียง ----------------
static uint8_t segMask(char c) {
  static const uint8_t M[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};  // a=1 b=2 c=4 d=8 e=16 f=32 g=64
  if (c >= '0' && c <= '9') return M[c - '0'];
  if (c == '-') return 0x40;
  return 0;
}
static void segHex(const int* px, const int* py, int cx, int cy, int s, int h, uint16_t col) {
  int X[6], Y[6];
  for (int i = 0; i < 6; i++) { X[i] = cx + px[i] + s * (h - py[i]) / h; Y[i] = cy + py[i]; }
  for (int i = 1; i < 5; i++) tft.fillTriangle(X[0], Y[0], X[i], Y[i], X[i + 1], Y[i + 1], col);
}
static void segH(int cx, int cy, int w, int h, int t, int s, int y0, uint16_t col) {
  int hf = t / 2;
  int px[6] = {0, hf, w - hf, w, w - hf, hf};
  int py[6] = {y0 + hf, y0, y0, y0 + hf, y0 + t, y0 + t};
  segHex(px, py, cx, cy, s, h, col);
}
static void segV(int cx, int cy, int h, int t, int s, int x0, int ya, int yb, uint16_t col) {
  int hf = t / 2;
  int px[6] = {x0 + hf, x0 + t, x0 + t, x0 + hf, x0, x0};
  int py[6] = {ya, ya + hf, yb - hf, yb, yb - hf, ya + hf};
  segHex(px, py, cx, cy, s, h, col);
}
static void segDigit(int cx, int cy, int w, int h, int t, int s, char c, uint16_t col) {
  uint8_t m = segMask(c);
  int mid = h / 2;
  if (m & 1)  segH(cx, cy, w, h, t, s, 0, col);
  if (m & 64) segH(cx, cy, w, h, t, s, mid - t / 2, col);
  if (m & 8)  segH(cx, cy, w, h, t, s, h - t, col);
  if (m & 32) segV(cx, cy, h, t, s, 0, 0, mid, col);
  if (m & 2)  segV(cx, cy, h, t, s, w - t, 0, mid, col);
  if (m & 16) segV(cx, cy, h, t, s, 0, mid, h, col);
  if (m & 4)  segV(cx, cy, h, t, s, w - t, mid, h, col);
}

struct SegLay { int n = 0, t = 3, s = 0, h = 0, dw = 3; int16_t x[12]; char c[12]; };
// จัดวางตัวอักษรให้พอดีกรอบ bw (ความสูงคงที่ bh, ความกว้างตัวเลขปรับตามจำนวนหลัก)
static void segLayout(const char* str, int bx, int bw, int bh, uint8_t align, SegLay& L) {
  L.n = 0;
  int nd = 0, ndot = 0;
  for (const char* p = str; *p && L.n < 11; p++) { L.c[L.n++] = *p; if (*p == '.') ndot++; else nd++; }
  L.h = bh; L.t = max(3, bh * 14 / 100); L.s = bh * 14 / 100;
  int g = max(2, L.t / 2 + 1);
  int usable = bw - L.s;
  int avail = usable - ndot * L.t - (L.n > 1 ? (L.n - 1) * g : 0);
  L.dw = nd > 0 ? avail / nd : 3;
  int maxDw = bh * 60 / 100;
  if (L.dw > maxDw) L.dw = maxDw;
  if (L.dw < 4) L.dw = 4;
  int total = nd * L.dw + ndot * L.t + (L.n > 1 ? (L.n - 1) * g : 0);
  int x0 = align == 0 ? bx : (align == 1 ? bx + (usable - total) / 2 : bx + usable - total);
  for (int i = 0; i < L.n; i++) {
    L.x[i] = x0;
    x0 += (L.c[i] == '.' ? L.t : L.dw) + g;
  }
}

// ช่องแสดงตัวเลขเซกเมนต์ (วาดใหม่เฉพาะหลักที่เปลี่ยน)
struct SegField {
  int x = 0, y = 0, w = 0, h = 0; uint8_t align = 1; uint16_t bg = N_BG, lastCol = 0;
  char last[12] = {0}; bool valid = false;
  void init(int x_, int y_, int w_, int h_, uint8_t a, uint16_t bg_) { x = x_; y = y_; w = w_; h = h_; align = a; bg = bg_; valid = false; }
  void reset() { valid = false; }
  void eraseCh(const SegLay& L, int i) {
    if (L.c[i] == '.') { tft.fillRect(L.x[i], y + h - L.t, L.t, L.t, bg); return; }
    int x0 = L.x[i] - 1, x1 = L.x[i] + L.dw + 1;     // เผื่อ 1 px กันเศษขอบเฉียงค้าง
    tft.fillTriangle(x0, y + h, x1, y + h, x1 + L.s, y, bg);
    tft.fillTriangle(x0, y + h, x1 + L.s, y, x0 + L.s, y, bg);
  }
  void drawCh(const SegLay& L, int i, uint16_t col) {
    if (L.c[i] == '.') { tft.fillRect(L.x[i], y + h - L.t, L.t, L.t, col); return; }
    if (L.c[i] != ' ') segDigit(L.x[i], y, L.dw, L.h, L.t, L.s, L.c[i], col);
  }
  void draw(const char* s, uint16_t col) {
    if (valid && col == lastCol && strcmp(s, last) == 0) return;
    SegLay L; segLayout(s, x, w, h, align, L);
    bool same = valid && col == lastCol && strlen(s) == strlen(last);
    for (int i = 0; same && i < L.n; i++) if ((last[i] == '.') != (s[i] == '.')) same = false;
    if (!same) {
      tft.fillRect(x, y, w, h, bg);
      for (int i = 0; i < L.n; i++) drawCh(L, i, col);
    } else {
      for (int i = 0; i < L.n; i++) if (s[i] != last[i]) { eraseCh(L, i); drawCh(L, i, col); }
    }
    strncpy(last, s, sizeof(last) - 1); last[sizeof(last) - 1] = 0;
    lastCol = col; valid = true;
  }
};

// แถบเซกเมนต์เอียง (RPM bar / BAT / INJ) : st 0=ดับ 1=ติด 2=ปลาย(ขาว)
struct SlantBar {
  int x = 0, y = 0, w = 0, h = 0, n = 0, sl = 0; ColorFn fn = nullptr; uint8_t lit[48];
  void init(int x_, int y_, int w_, int h_, int n_, int sl_, ColorFn f) {
    x = x_; y = y_; w = w_; h = h_; n = n_ > 48 ? 48 : n_; sl = sl_; fn = f; memset(lit, 255, sizeof lit);
  }
  void invalidate() { memset(lit, 255, sizeof lit); }
  void drawSeg(int i, uint8_t st) {
    float pitch = (float)(w - sl) / n;
    int x0 = x + (int)(i * pitch), x1 = x + (int)((i + 1) * pitch) - 2;
    uint16_t zc = fn((i + 0.5f) / n);
    uint16_t c = st == 2 ? 0xFFFF : (st == 1 ? zc : dimc(zc, 3));
    tft.fillTriangle(x0, y + h - 1, x1, y + h - 1, x1 + sl, y, c);
    tft.fillTriangle(x0, y + h - 1, x1 + sl, y, x0 + sl, y, c);
  }
  void set(float f, bool tip) {
    if (f < 0) f = 0; if (f > 1) f = 1;
    int k = (int)floorf(f * n + 0.5f);
    for (int i = 0; i < n; i++) {
      uint8_t st = i < k ? 1 : 0;
      if (tip && k > 0 && i == k - 1) st = 2;
      if (lit[i] != st) { drawSeg(i, st); lit[i] = st; }
    }
  }
};

static uint16_t colAfrN(float a) {            // ค่า AFR สีเขียวตามภาพ; ผอมเกิน = เหลือง/ส้ม
  if (a < 1.0f) return C_DIM;
  if (a < 11.0f) return K_CYAN;
  if (a <= 16.0f) return K_GREEN;
  if (a <= 17.5f) return K_YEL;
  return K_ORG;
}
static float tpsShown() { return TPS_TILE_USE_PCT ? D.tpsPct : D.tps100; }
static void fmtInt(char* b, size_t n, float v) { snprintf(b, n, "%d", (int)(v + (v >= 0 ? 0.5f : -0.5f))); }
static void fmtSpeed(char* b, size_t n) { if (D.hasSpeed) fmtInt(b, n, D.speed); else snprintf(b, n, "--"); }
static uint16_t colSpeed() { return D.hasSpeed ? C_TXT : C_DIM; }

static uint16_t fnLime(float) { return rgb565(83, 251, 3); }
static uint16_t fnMagenta(float) { return K_MAG; }
static uint16_t arcZone(float f) {            // น้ำเงิน -> ฟ้า -> เขียว -> เหลือง -> ส้ม -> แดง (ตามเกจในภาพ)
  static const float a[] = {0.00f, 0.12f, 0.25f, 0.38f, 0.50f, 0.66f, 0.78f, 1.00f};
  static const uint16_t c[] = {rgb565(10, 60, 230), rgb565(0, 150, 255), rgb565(2, 240, 253), rgb565(42, 249, 51),
                               rgb565(253, 238, 3), rgb565(254, 144, 2), rgb565(252, 10, 32), rgb565(230, 15, 30)};
  return gradCol(f, a, c, 8);
}

// ---------------- ไอคอนเล็ก ----------------
static void iconBat(int x, int y, uint16_t c) { tft.drawRect(x, y, 14, 8, c); tft.fillRect(x + 14, y + 2, 2, 4, c); tft.drawFastHLine(x + 3, y + 4, 3, c); tft.drawFastHLine(x + 8, y + 4, 3, c); }
static void iconClock(int cx, int cy, uint16_t c) { tft.drawCircle(cx, cy, 6, c); tft.drawLine(cx, cy, cx, cy - 4, c); tft.drawLine(cx, cy, cx + 3, cy, c); }
static void iconTherm(int x, int y, uint16_t c) { tft.drawRect(x + 2, y, 4, 12, c); tft.fillCircle(x + 4, y + 15, 4, c); }

static void markRec() {}                       // (เก็บไว้ให้เรียกได้) ตัวบอก REC อยู่ที่หัวหน้า HOME / แถบบน

// ---------------- แบนเนอร์แจ้งเตือนหน้า HOME (ใช้ร่วมกันทั้ง 2 แบบ) ----------------
// ชนิด: 0 = ไม่มี, 1 = เครื่องร้อน (แดง), 2 = เปลี่ยนเกียร์ (เหลือง), 3 = โหมดเด้ง (ม่วงชมพู) ; ถ้าเตือนพร้อมกันหลายอย่างจะสลับกันทุก 1.2 วินาที
static uint8_t alertKind(uint32_t now) {
  uint8_t act[3]; uint8_t n = 0;
  if (g_tempAct)   act[n++] = 1;
  if (g_shiftAct)  act[n++] = 2;
  if (g_bounceAct) act[n++] = 3;
  return n == 0 ? 0 : act[n == 1 ? 0 : (now / 1200) % n];
}
static uint32_t alertPeriod(uint8_t k) { return k == 2 ? 120 : (k == 3 ? 300 : 250); }   // เปลี่ยนเกียร์กระพริบถี่สุด
static uint16_t alertColor(uint8_t k)  { return k == 1 ? K_RED : (k == 2 ? K_YEL : K_MAG); }
static const char* alertMsg(uint8_t k, uint32_t now) {
  if (k == 1) return "HIGH TEMP";
  if (k == 2) return "SHIFT UP!";
  return ((now / 1500) & 1) ? "QUICK LOCK" : "BOUNCE MODE";   // โหมดเด้ง ล็อกโหมดด่วน : สลับข้อความทุก 1.5 วินาที
}
static int txtWidth(const char* s, uint8_t font) {            // ความกว้างข้อความตามภาษาที่เลือก (EN/TH) ไว้เลือกขนาดฟอนต์ให้พอดีแบนเนอร์
  char tb[96]; const char* p = s;
  if (g_lang && thTranslate(s, tb, sizeof tb)) p = tb;
  const ThFont& tf = font <= 1 ? TH_S : (font >= 4 ? TH_L : TH_M);
  const ThFont& rf = font <= 1 ? RF_S : (font >= 4 ? RF_L : RF_M);
  return thWidth(tf, rf, p);
}

// ============================================================
//  PAGE 0 : HOME  (แดชบอร์ดหลักตามภาพ)
// ============================================================
#if !HOME_USE_BG
static SegArc hArc;
static SegField hSpeed, hEct, hAfr, hBat, hInj, hRpm, hIat, hTps, hMap;
static SlantBar hAfrBar, hInjBar;
static Field fHdrSt, fHdrClk;
static uint32_t hdrT = 0;
static bool hdrRecDot = false;
static uint8_t hAlK = 0, hAlP = 255;        // แบนเนอร์แจ้งเตือนหน้าแรก: ชนิดที่แสดงอยู่ / เฟสกระพริบ

static void homeEnter() {
  tft.fillScreen(N_BG);
  // ---- หัว: โลโก้ NAT + สถานะ ECU + นาฬิกา(เวลาที่เปิดเครื่อง) ----
  for (int i = 0; i < 3; i++) {
    int x = 2 + i * 5;
    tft.fillTriangle(x + 6, 3, x + 10, 3, x, 22, K_RED);
    tft.fillTriangle(x + 10, 3, x + 4, 22, x, 22, K_RED);
  }
  txt(22, 0, "NAT", 4, C_TXT, N_BG, TL_DATUM);
  txt(68, 15, "GAUGE", 1, C_TXT, N_BG, TL_DATUM);
  chamfer2(138, 3, 104, 20, 6, K_BLUE);
  fHdrSt.set(192, 13, 88, 1, MC_DATUM, N_BG); fHdrSt.reset();
  iconClock(259, 12, C_TXT);
  fHdrClk.set(317, 12, 44, 2, MR_DATUM, N_BG); fHdrClk.reset();
  hdrT = 0; hdrRecDot = false; hAlK = 0; hAlP = 255;

  // ---- SPEED ----
  chamfer2(3, 27, 86, 58, 7, K_BLUE);
  txt(10, 31, "MODE", 2, K_YEL, N_PANEL, TL_DATUM);
  hSpeed.init(8, 50, 74, 26, 0, N_PANEL);
  // ---- ECT ----
  chamfer2(3, 89, 86, 58, 7, K_PURP);
  txt(10, 93, "ECT", 2, K_YEL, N_PANEL, TL_DATUM);
  iconTherm(10, 112, K_PURP);
  hEct.init(26, 111, 56, 24, 2, N_PANEL);
  tft.drawCircle(72, 139, 1, K_AMBER);
  txt(83, 137, "C", 1, K_AMBER, N_PANEL, TR_DATUM);

  // ---- เกจ RPM ตรงกลาง ----
  hArc.init(160, 98, 56, 68, -125, 250, 54, arcZone); hArc.tip = true;
  for (int k = 0; k <= (int)(RPM_MAX / 1000); k++) {
    float ang = -125.0f + 250.0f * k / (RPM_MAX / 1000.0f); int x, y;
    SegArc::pt(160, 98, 46, ang, x, y);
    char b[4]; snprintf(b, sizeof b, "%d", k);
    txt(x, y, b, 1, k * 1000 >= RPM_REDLINE ? K_RED : C_TXT, N_BG, MC_DATUM);
  }
  txt(160, 68, "RPM", 2, K_RPM, N_BG, MC_DATUM);
  hRpm.init(116, 83, 88, 24, 1, N_BG);
  txt(160, 114, "x1000 RPM", 1, K_RPM, N_BG, MC_DATUM);

  // ---- AFR / BAT / INJ ----
  chamfer2(231, 27, 86, 58, 7, K_BLUE);
  txt(238, 31, "AFR", 2, K_SKY, N_PANEL, TL_DATUM);
  hAfr.init(236, 50, 76, 24, 1, N_PANEL);
  hAfrBar.init(238, 77, 70, 5, 10, 0, fnLime);
  chamfer2(231, 89, 86, 26, 6, K_BAT);
  iconBat(237, 98, K_BAT);
  hBat.init(256, 94, 44, 16, 2, N_PANEL);
  txt(312, 102, "V", 1, K_CYAN, N_PANEL, MR_DATUM);
  chamfer2(231, 119, 86, 28, 6, K_MAGB);
  txt(237, 123, "INJ", 1, K_MAG, N_PANEL, TL_DATUM);
  hInj.init(256, 122, 42, 14, 2, N_PANEL);
  txt(312, 130, "ms", 1, K_MAG, N_PANEL, MR_DATUM);
  hInjBar.init(238, 139, 70, 3, 8, 0, fnMagenta);

  // ---- IAT / TPS / MAP ----
  chamfer2(3, 151, 102, 86, 8, K_BAT);
  txt(11, 156, "LTFT", 2, K_CYAN, N_PANEL, TL_DATUM);
  hIat.init(11, 179, 86, 40, 1, N_PANEL);
  chamfer2(109, 151, 102, 86, 8, K_BLUE);
  txt(117, 156, "TPS", 2, K_SKY, N_PANEL, TL_DATUM);
  hTps.init(117, 179, 86, 40, 1, N_PANEL);
  txt(203, 220, "%", 1, K_SKY, N_PANEL, TR_DATUM);
  chamfer2(215, 151, 102, 86, 8, K_MAPB);
  txt(223, 156, "STFT", 2, K_MAPG, N_PANEL, TL_DATUM);
  hMap.init(223, 179, 86, 40, 1, N_PANEL);

  hSpeed.reset(); hEct.reset(); hAfr.reset(); hBat.reset(); hInj.reset(); hRpm.reset(); hIat.reset(); hTps.reset(); hMap.reset();
  hAfrBar.invalidate(); hInjBar.invalidate();
}

// แบนเนอร์แจ้งเตือนใต้เกจ RPM : อุณหภูมิสูง (แดง) / ถึงรอบเปลี่ยนเกียร์ (เหลือง) กระพริบ
static void homeAlert(uint32_t now) {
  const uint8_t kind = alertKind(now);
  const uint8_t ph = (now / alertPeriod(kind)) & 1;                     // เปลี่ยนเกียร์กระพริบถี่กว่า
  if (kind == hAlK && (kind == 0 || ph == hAlP)) return;
  hAlK = kind; hAlP = ph;
  const int bx = 116, by = 130, bw = 88, bh = 19;
  if (!kind) { tft.fillRect(bx, by, bw, bh, N_BG); return; }
  const uint16_t c = alertColor(kind);
  const uint16_t fill = ph ? c : N_BG, fg = ph ? ((kind == 2) ? C_BG : C_TXT) : c;
  const char* msg = alertMsg(kind, now);
  const uint8_t fnt = txtWidth(msg, 2) <= bw - 4 ? 2 : 1;               // ข้อความยาว (เช่น ล็อกโหมดด่วน) ลดเป็นฟอนต์เล็กให้พอดีแบนเนอร์
  tft.fillRect(bx, by, bw, bh, fill);
  tft.drawRect(bx, by, bw, bh, c);
  txt(bx + bw / 2, by + bh / 2 + 1, msg, fnt, fg, fill, MC_DATUM);
}

static void homeUpdate(uint32_t now) {
  char b[16];
  homeAlert(now);
  // หัว (อัปเดตทุก 400 ms)
  if (now - hdrT > 400) {
    hdrT = now;
    const char* s = "ECU OFFLINE"; uint16_t c = C_DIM;
    switch (ST) {
      case ECU_ONLINE:     s = "ECU CONNECTED"; c = (curDtcCount > 0) ? K_RED : K_ECU; break;
      case ECU_CONNECTING: s = "CONNECTING..."; c = K_YEL; break;
        default: break;
    }
    if (g_tempAct) { s = "HIGH TEMP"; c = ((now / 400) & 1) ? K_RED : dimc(K_RED, 1); }
    fHdrSt.draw(s, c);
    uint32_t m = now / 60000;
    snprintf(b, sizeof b, "%02lu:%02lu", (unsigned long)(m / 60 % 100), (unsigned long)(m % 60));
    fHdrClk.draw(b, C_TXT);
    bool rd = g_mapRec && ((now / 500) & 1);
    if (rd != hdrRecDot) { hdrRecDot = rd; tft.fillCircle(146, 13, 3, rd ? K_RED : N_BG); }
  }
  // เกจ + RPM
  hArc.set(sRpm / RPM_MAX);
  int r = ((int)(sRpm + 0.5f) + 5) / 10 * 10;
  snprintf(b, sizeof b, "%d", r); hRpm.draw(b, colRpm((float)r));
  snprintf(b, sizeof b, "%u", D.mode); hSpeed.draw(b, g_bounceAct ? K_RED : K_YEL);          // ช่องความเร็วเดิม = โหมด (เด้งเปลี่ยนไปเรื่อย ๆ / ล็อก = 0 หรือ 1)
  fmtInt(b, sizeof b, sEot);      hEct.draw(b, (sEot >= EOT_CRIT || g_tempAct) ? K_RED : K_AMBER);
  snprintf(b, sizeof b, "%.1f", sAfr);  hAfr.draw(b, colAfrN(sAfr));
  hAfrBar.set((sAfr - 10.0f) / 10.0f, false);
  snprintf(b, sizeof b, "%.1f", sBatt); hBat.draw(b, C_TXT);
  snprintf(b, sizeof b, "%.2f", D.injMs); hInj.draw(b, C_TXT);
  hInjBar.set(D.injMs / 6.0f, false);
  snprintf(b, sizeof b, "%.3f", D.ltft); hIat.draw(b, g_bounceAct ? K_RED : C_TXT);          // ช่อง IAT เดิม = LTFT (ค่าจริงจาก ECU)
  fmtInt(b, sizeof b, tpsShown()); hTps.draw(b, C_TXT);
  snprintf(b, sizeof b, "%.3f", D.stft); hMap.draw(b, g_bounceAct ? K_RED : K_MAPG);         // ช่อง MAP เดิม = STFT (ค่าจริงจาก ECU)
}
static bool homeTap(int x, int y) {
  (void)x; (void)y;
  return false;
}
static void homeLeave() {}
#else   // HOME_USE_BG
// ============================================================
//  PAGE 0 : HOME  —  พื้นหลังสำเร็จรูป (include/home_bg.h) + วาดเฉพาะค่าที่เปลี่ยนทับ
//  สร้างพื้นหลังใหม่: python3 tools/make_home_bg.py assets/home_target.png include/home_bg.h --max=12 --warn=8.5
//  ตัวเลขใช้ฟอนต์ anti-alias (include/num_font.h) ผสมกับพื้นหลังจริงทีละพิกเซล -> ไม่มีกล่องสีทึบทับ
// ============================================================
static_assert(RPM_MAX == HB_DIAL_MAXK * 1000.0f, "RPM_MAX (config.h) ต้องตรงกับ --max ที่ใช้สร้าง home_bg.h");

static bool hHot = false;                    // กรอบ ECT โทนแดง (เครื่องร้อน)
static int  hRingK = 0;                      // จำนวนขั้นของแถบรอบที่ติดอยู่ตอนนี้ (0..HB_DIAL_NSTEP)

// ป้าย/หน่วยที่ฝังอยู่ในภาพพื้นหลัง (km/h, IAT, °C, MAP, kPa) : ตอนโหมดเด้งจะ "ลบ" ด้วยการเติมสีพื้นข้างป้ายทีละแถว (sx = คอลัมน์ที่ใช้สุ่มสี)
struct HCov { int16_t x, y, w, h, sx; bool on; };
static HCov hCov[5] = {
  {33, 82, 38, 13, 74, false},     // 0: km/h
  {12, 161, 34, 16, 50, false},    // 1: IAT
  {84, 216, 18, 15, 80, false},    // 2: °C ของ IAT
  {224, 161, 46, 16, 272, false},  // 3: MAP
  {281, 216, 30, 15, 277, false},  // 4: kPa
};
static inline uint16_t hbPx(int x, int y) {
  if (hHot && x >= HB_HOT_X && x < HB_HOT_X + HB_HOT_W && y >= HB_HOT_Y && y < HB_HOT_Y + HB_HOT_H)
    return pgm_read_word(&HOME_HOT[(y - HB_HOT_Y) * HB_HOT_W + (x - HB_HOT_X)]);
  for (const HCov& c : hCov)
    if (c.on && x >= c.x && x < c.x + c.w && y >= c.y && y < c.y + c.h)
      return pgm_read_word(&HOME_BG[y * HB_W + c.sx + (x & 1)]);
  return pgm_read_word(&HOME_BG[y * HB_W + x]);
}
static void hbCopy(int x, int y, int w, int h, uint16_t* buf) {          // คัดลอกพื้นหลังสี่เหลี่ยมลงบัฟเฟอร์
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++) {
      int px = x + i, py = y + j;
      buf[j * w + i] = (px < 0 || px >= HB_W || py < 0 || py >= HB_H) ? 0 : hbPx(px, py);
    }
}
static void hbRestore(int x, int y, int w, int h) {                      // วาดพื้นหลังเดิมกลับลงจอ (ลบของที่วาดทับ)
  static uint16_t line[HB_W];
  if (x < 0) { w += x; x = 0; }
  if (y < 0) { h += y; y = 0; }
  if (x + w > HB_W) w = HB_W - x;
  if (y + h > HB_H) h = HB_H - y;
  if (w <= 0 || h <= 0) return;
  tft.setSwapBytes(true);
  for (int j = 0; j < h; j++) { hbCopy(x, y + j, w, 1, line); tft.pushImage(x, y + j, w, 1, line); }
  tft.setSwapBytes(false);
}
static inline uint16_t hbBlend(uint16_t bg, uint16_t fg, uint8_t a5) {   // a5 = 0..32
  uint32_t b = (bg | ((uint32_t)bg << 16)) & 0x07E0F81FUL;
  uint32_t f = (fg | ((uint32_t)fg << 16)) & 0x07E0F81FUL;
  uint32_t r = ((((f - b) * a5) >> 5) + b) & 0x07E0F81FUL;
  return (uint16_t)(r | (r >> 16));
}

// ---- ตัวเลข anti-alias : เลือกฟอนต์ใหญ่สุด (ไม่เกิน pref) ที่ยัดพอดีกล่อง w x h ----
static const NumFont* const HB_NF[5] = {&NF_S, &NF_M, &NF_L, &NF_LL, &NF_XL};
static int nfWidth(const NumFont& f, const char* s) {
  int w = 0; NfGlyph g;
  for (; *s; s++) { int i = nfIndex(*s); if (i < 0) continue; memcpy_P(&g, &f.g[i], sizeof g); w += g.adv; }
  return w;
}
static void nfDraw(int x, int y, int w, int h, uint8_t align, const char* s, uint16_t col, int pref) {
  int fi = pref;
  while (fi > 0 && (nfWidth(*HB_NF[fi], s) > w || HB_NF[fi]->asc > h)) fi--;
  const NumFont& f = *HB_NF[fi];
  uint16_t* buf = (uint16_t*)malloc((size_t)w * h * sizeof(uint16_t));
  if (!buf) return;
  hbCopy(x, y, w, h, buf);
  const int tw = nfWidth(f, s);
  int cx = align == 0 ? 0 : (align == 1 ? (w - tw) / 2 : w - tw);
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
        d = a >= 15 ? col : hbBlend(d, col, (uint8_t)((a * 32 + 7) / 15));
      }
    }
    cx += g.adv;
  }
  tft.setSwapBytes(true);
  tft.pushImage(x, y, w, h, buf);
  tft.setSwapBytes(false);
  free(buf);
}

struct HNum {                                  // ช่องตัวเลข (วาดใหม่เฉพาะตอนค่า/สีเปลี่ยน)
  int x = 0, y = 0, w = 0, h = 0, pref = 3; uint8_t align = 2; uint16_t lastCol = 0; char last[12] = {0}; bool valid = false;
  void init(int x_, int y_, int w_, int h_, uint8_t a, int p) { x = x_; y = y_; w = w_; h = h_; align = a; pref = p; valid = false; }
  void reset() { valid = false; }
  void draw(const char* s, uint16_t col) {
    if (valid && col == lastCol && strcmp(s, last) == 0) return;
    nfDraw(x, y, w, h, align, s, col, pref);
    strncpy(last, s, sizeof(last) - 1); last[sizeof(last) - 1] = 0;
    lastCol = col; valid = true;
  }
};
struct HLabel {                                // ป้ายข้อความ (ใช้ฟอนต์สปอร์ต/ไทยเดิม) : ล้างด้วยพื้นหลังจริงก่อนวาด
  int x = 0, y = 0, w = 0, h = 0, tx = 0, ty = 0; uint8_t font = 1, datum = MC_DATUM; uint16_t lastCol = 0; char last[40] = {0}; bool valid = false;
  void init(int x_, int y_, int w_, int h_, int tx_, int ty_, uint8_t font_, uint8_t datum_) { x = x_; y = y_; w = w_; h = h_; tx = tx_; ty = ty_; font = font_; datum = datum_; valid = false; }
  void reset() { valid = false; }
  void draw(const char* s, uint16_t col) {
    if (valid && col == lastCol && strcmp(s, last) == 0) return;
    hbRestore(x, y, w, h);
    if (*s) txt(tx, ty, s, font, col, C_BG, datum);
    strncpy(last, s, sizeof(last) - 1); last[sizeof(last) - 1] = 0;
    lastCol = col; valid = true;
  }
};

// ---- แถบรอบ RPM : คัดลอกพิกเซล "ติด" จาก HOME_RING_LIT / "ดับ" จากพื้นหลัง เฉพาะขั้นที่เปลี่ยน ----
static void ringSet(int kn) {
  if (kn < 0) kn = 0;
  if (kn > HB_DIAL_NSTEP) kn = HB_DIAL_NSTEP;
  if (kn == hRingK) return;
  int lo = min(hRingK, kn) - 1, hi = max(hRingK, kn);                  // ขั้นที่ต้องวาดใหม่ (รวมปลายเข็มเดิม/ใหม่)
  if (lo < 0) lo = 0;
  if (hi > HB_DIAL_NSTEP - 1) hi = HB_DIAL_NSTEP - 1;
  static uint16_t run[HB_RING_W];
  tft.setSwapBytes(true);
  for (int j = 0; j < HB_RING_H; j++) {
    const int rmin = pgm_read_byte(&HOME_RING_RMIN[j]), rmax = pgm_read_byte(&HOME_RING_RMAX[j]);
    if (rmin > hi || rmax < lo) continue;
    int rs = -1, n = 0;
    for (int i = 0; i <= HB_RING_W; i++) {
      const int idx = i < HB_RING_W ? pgm_read_byte(&HOME_RING_IDX[j * HB_RING_W + i]) : 255;
      if (idx != 255 && idx >= lo && idx <= hi) {
        if (rs < 0) { rs = i; n = 0; }
        const int o = j * HB_RING_W + i;
        uint16_t c;
        if (idx < kn - 1) c = pgm_read_word(&HOME_RING_LIT[o]);
        else if (idx == kn - 1) c = hbBlend(pgm_read_word(&HOME_RING_LIT[o]), 0xFFFF, 18);   // ปลายเข็มสว่างขาวขึ้น
        else c = hbPx(HB_RING_X + i, HB_RING_Y + j);
        run[n++] = c;
      } else if (rs >= 0) {
        tft.pushImage(HB_RING_X + rs, HB_RING_Y + j, n, 1, run);
        rs = -1;
      }
    }
  }
  tft.setSwapBytes(false);
  hRingK = kn;
}

// ---- แถบ AFR / INJ แบบช่องเอียง (วาดทั้งแถบลงบัฟเฟอร์เดียว) ----
static void hbBar(int x, int y, int w, int h, int n, int k, uint16_t cOn, uint16_t cWarn, int warnFrom, uint16_t cOff) {
  uint16_t* buf = (uint16_t*)malloc((size_t)w * h * sizeof(uint16_t));
  if (!buf) return;
  hbCopy(x, y, w, h, buf);
  const float pitch = (float)w / n;
  for (int s = 0; s < n; s++) {
    const int x0 = (int)(s * pitch), x1 = (int)((s + 1) * pitch) - 3;
    const uint16_t c = s < k ? (s >= warnFrom ? cWarn : cOn) : cOff;
    for (int j = 0; j < h; j++) {
      const int off = (h - 1 - j) * 2 / h;                                // เอียงไปทางขวาด้านบน
      for (int i = x0 + off; i <= x1 + off; i++) if (i >= 0 && i < w) buf[j * w + i] = c;
    }
  }
  tft.setSwapBytes(true);
  tft.pushImage(x, y, w, h, buf);
  tft.setSwapBytes(false);
  free(buf);
}

static HNum hSpeed, hEct, hAfr, hBat, hInj, hRpm, hIat, hTps, hMap, hClk;
static HLabel hSpLbl, hStatus;
static HLabel hLblIat, hLblMap;            // ป้ายใหม่แทน IAT / MAP : LTFT / STFT
static int hAfrK = -1, hInjK = -1;
static uint32_t hdrT = 0;
static uint8_t hAlK = 0, hAlP = 255;        // แบนเนอร์แจ้งเตือน: ชนิดที่แสดงอยู่ / เฟสกระพริบ

static void homeDialLabels() {              // ตัวเลข 0..12 รอบวงเกจ
  const int kmax = (int)(HB_DIAL_MAXK + 0.5f);
  for (int k = 0; k <= kmax; k++) {
    const float ang = HB_DIAL_A0 + HB_DIAL_SWEEP * k / HB_DIAL_MAXK;
    int x, y; SegArc::pt(HB_DIAL_CX, HB_DIAL_CY, HB_DIAL_LABEL_R, ang, x, y);
    char b[4]; snprintf(b, sizeof b, "%d", k);
    nfDraw(x - 9, y - 6, 18, 12, 1, b, (k * 1000.0f >= RPM_WARN) ? K_RED : C_TXT, 0);
  }
}

static void homeEnter() {
  g_bgHook = hbCopy;
  hHot = false; hRingK = 0; hAfrK = hInjK = -1; hdrT = 0; hAlK = 0; hAlP = 255;
  tft.setSwapBytes(true);
  for (int y = 0; y < HB_H; y += 8) tft.pushImage(0, y, HB_W, 8, HOME_BG + (uint32_t)y * HB_W);
  tft.setSwapBytes(false);

  hSpLbl.init(HB_SPLBL_X, HB_SPLBL_Y, HB_SPLBL_W, HB_SPLBL_H, HB_SPLBL_X + 1, HB_SPLBL_Y + 1, 2, TL_DATUM);
  for (HCov& c : hCov) { c.on = true; hbRestore(c.x, c.y, c.w, c.h); }   // ลบป้ายเดิมในภาพ (km/h, IAT, °C, MAP, kPa) ถาวร -> ใช้ MODE / LTFT / STFT แทน
  hLblIat.init(hCov[1].x, hCov[1].y, hCov[1].w, hCov[1].h, hCov[1].x + 1, hCov[1].y + 1, 2, TL_DATUM);
  hLblMap.init(hCov[3].x, hCov[3].y, hCov[3].w, hCov[3].h, hCov[3].x + 1, hCov[3].y + 1, 2, TL_DATUM);
  hStatus.init(HB_STATUS_X + 10, HB_STATUS_Y, HB_STATUS_W - 12, HB_STATUS_H, HB_STATUS_X + 10 + (HB_STATUS_W - 12) / 2 + 1, HB_STATUS_Y + HB_STATUS_H / 2, 1, MC_DATUM);
  hSpeed.init(HB_SPEED_X, HB_SPEED_Y, HB_SPEED_W, HB_SPEED_H, 1, 3);
  hEct.init(HB_ECT_X, HB_ECT_Y, HB_ECT_W, HB_ECT_H, 2, 3);
  hRpm.init(HB_RPM_X, HB_RPM_Y, HB_RPM_W, HB_RPM_H, 1, 3);
  hAfr.init(HB_AFR_X, HB_AFR_Y, HB_AFR_W, HB_AFR_H, 2, 3);
  hBat.init(HB_BAT_X, HB_BAT_Y, HB_BAT_W, HB_BAT_H, 2, 2);
  hInj.init(HB_INJ_X, HB_INJ_Y, HB_INJ_W, HB_INJ_H, 2, 2);
  hIat.init(HB_IAT_X, HB_IAT_Y, HB_IAT_W, HB_IAT_H, 2, 4);
  hTps.init(HB_TPS_X, HB_TPS_Y, HB_TPS_W, HB_TPS_H, 2, 4);
  hMap.init(HB_MAP_X, HB_MAP_Y, HB_MAP_W, HB_MAP_H, 2, 4);
  hClk.init(HB_CLOCK_X, HB_CLOCK_Y, HB_CLOCK_W, HB_CLOCK_H, 2, 2);
  homeDialLabels();
}

// แบนเนอร์แจ้งเตือนใต้เกจ RPM : อุณหภูมิสูง (แดง) / ถึงรอบเปลี่ยนเกียร์ (เหลือง) กระพริบ
static void homeAlert(uint32_t now) {
  const uint8_t kind = alertKind(now);
  const uint8_t ph = (now / alertPeriod(kind)) & 1;                     // เปลี่ยนเกียร์กระพริบถี่กว่า
  if (kind == hAlK && (kind == 0 || ph == hAlP)) return;
  hAlK = kind; hAlP = ph;
  const int bx = 122, by = 136, bw = 84, bh = 19;
  if (!kind) { hbRestore(bx, by, bw, bh); return; }
  const uint16_t c = alertColor(kind);
  const uint16_t fill = ph ? c : N_BG, fg = ph ? ((kind == 2) ? C_BG : C_TXT) : c;
  const char* msg = alertMsg(kind, now);
  const uint8_t fnt = txtWidth(msg, 2) <= bw - 4 ? 2 : 1;               // ข้อความยาว (เช่น ล็อกโหมดด่วน) ลดเป็นฟอนต์เล็กให้พอดีแบนเนอร์
  tft.fillRect(bx, by, bw, bh, fill);
  tft.drawRect(bx, by, bw, bh, c);
  void (*hk)(int, int, int, int, uint16_t*) = g_bgHook; g_bgHook = nullptr;   // ข้อความบนแถบสีทึบ ไม่ใช้พื้นหลังภาพ
  txt(bx + bw / 2, by + bh / 2 + 1, msg, fnt, fg, fill, MC_DATUM);
  g_bgHook = hk;
}

static void homeUpdate(uint32_t now) {
  char b[16];
  homeAlert(now);
  // กรอบ ECT สลับเป็นโทนแดงตามภาพต้นฉบับเมื่อเครื่องร้อน
  const bool hot = (sEot >= EOT_CRIT || g_tempAct);
  if (hot != hHot) { hHot = hot; hbRestore(HB_HOT_X, HB_HOT_Y, HB_HOT_W, HB_HOT_H); hEct.reset(); }

  // หัว (อัปเดตทุก 400 ms)
  if (now - hdrT > 400) {
    hdrT = now;
    const char* s = "ECU OFFLINE"; uint16_t c = C_DIM;
    switch (ST) {
      case ECU_ONLINE:     s = "ECU CONNECTED"; c = (curDtcCount > 0) ? K_RED : K_ECU; break;
      case ECU_CONNECTING: s = "CONNECTING..."; c = K_YEL; break;
        default: break;
    }
    if (g_tempAct) { s = "HIGH TEMP"; c = ((now / 400) & 1) ? K_RED : dimc(K_RED, 1); }
    hStatus.draw(s, c);
    const int dx = HB_STATUS_X + 5, dy = HB_STATUS_Y + HB_STATUS_H / 2;        // จุดสถานะ (REC กระพริบแดง)
    hbRestore(dx - 4, dy - 4, 9, 9);
    tft.fillCircle(dx, dy, 3, (g_mapRec && ((now / 500) & 1)) ? K_RED : c);
    uint32_t m = now / 60000;
    snprintf(b, sizeof b, "%02lu:%02lu", (unsigned long)(m / 60 % 100), (unsigned long)(m % 60));
    hClk.draw(b, C_TXT);
  }
  // ป้ายความเร็ว (แปลภาษาตาม EN/TH)
  hSpLbl.draw("MODE", K_YEL);
  hLblIat.draw("LTFT", K_CYAN); hLblMap.draw("STFT", K_MAPG);

  // เกจ + RPM
  ringSet((int)(sRpm / RPM_MAX * HB_DIAL_NSTEP + 0.5f));
  int r = ((int)(sRpm + 0.5f) + 5) / 10 * 10;
  snprintf(b, sizeof b, "%d", r); hRpm.draw(b, colRpm((float)r));
  snprintf(b, sizeof b, "%u", D.mode); hSpeed.draw(b, g_bounceAct ? K_RED : K_YEL);          // ช่องความเร็วเดิม = โหมด (เด้งเปลี่ยนไปเรื่อย ๆ / ล็อก = 0 หรือ 1)
  fmtInt(b, sizeof b, sEot);      hEct.draw(b, hot ? K_RED : K_AMBER);
  snprintf(b, sizeof b, "%.1f", sAfr);  hAfr.draw(b, colAfrN(sAfr));
  int ak = (int)((sAfr - 10.0f) / 10.0f * 10 + 0.5f); ak = ak < 0 ? 0 : (ak > 10 ? 10 : ak);
  if (ak != hAfrK) { hAfrK = ak; hbBar(HB_AFRBAR_X, HB_AFRBAR_Y, HB_AFRBAR_W, HB_AFRBAR_H, 10, ak, rgb565(83, 251, 3), K_YEL, 7, rgb565(38, 46, 60)); }
  snprintf(b, sizeof b, "%.1f", sBatt); hBat.draw(b, C_TXT);
  snprintf(b, sizeof b, "%.2f", D.injMs); hInj.draw(b, C_TXT);
  int ik = (int)(D.injMs / 6.0f * 8 + 0.5f); ik = ik < 0 ? 0 : (ik > 8 ? 8 : ik);
  if (ik != hInjK) { hInjK = ik; hbBar(HB_INJBAR_X, HB_INJBAR_Y, HB_INJBAR_W, HB_INJBAR_H, 8, ik, K_MAG, K_MAG, 8, rgb565(52, 20, 74)); }
  snprintf(b, sizeof b, "%.3f", D.ltft); hIat.draw(b, g_bounceAct ? K_RED : C_TXT);          // ช่อง IAT เดิม = LTFT (ค่าจริงจาก ECU)
  fmtInt(b, sizeof b, tpsShown()); hTps.draw(b, C_TXT);
  snprintf(b, sizeof b, "%.3f", D.stft); hMap.draw(b, g_bounceAct ? K_RED : K_MAPG);         // ช่อง MAP เดิม = STFT (ค่าจริงจาก ECU)
}
static bool homeTap(int x, int y) {
  (void)x; (void)y;
  return false;
}
static void homeLeave() { g_bgHook = nullptr; }
#endif  // HOME_USE_BG


// ============================================================
//  PAGE 2 : GRID v5  (ตารางเล็กลง 10x11 ช่อง / ปุ่ม BACK / CLEAR / REC  ป้าย RPM-TPS ตัวเล็ก)
//  - แสดง 10 คอลัมน์ TPS x 11 แถว RPM (ทีละ 500 rpm) หัวตารางตรึงอยู่กับที่
//  - ปุ่มเล็ก 3 ปุ่มมุมขวาล่าง: BACK / CLEAR (กด 2 ครั้ง) / REC   (ไม่มี SAVE)
//    * ปิด REC = บันทึกลงไฟล์ให้อัตโนมัติ
//  - เลื่อนดู: ปัดนิ้วบนตาราง หรือแตะแถบเลื่อน ; ตามช่องสดอัตโนมัติ (หยุด 6 วิ หลังเลื่อนเอง)
// ============================================================
constexpr int MP_SPAN  = 500;                                        // 1 แถว = 500 rpm
constexpr int MP_NROWS = MAP_RPM_MAX / MP_SPAN - MAP_RPM_MIN / MP_SPAN + 1;
constexpr int MP_VC = 10, MP_VR = 10;                                // ช่องที่มองเห็น
constexpr int MP_TABS_Y = 20, MP_TABS_H = 16;
constexpr int MP_HDR_Y = 37, MP_HDR_H = 12;                          // แถวหัว TPS (ฟอนต์ 1 ตัวเล็ก)
constexpr int MP_X0 = 32, MP_CW = 28;                                // คอลัมน์ RPM กว้าง 32, ช่อง 28 px x 10 = 280 (x 32..311)
constexpr int MP_Y0 = 49, MP_RH = 14;                                // ช่องสูง 14 px x 11 = 154 (y 49..202)
constexpr int MP_SBH_Y = 191, MP_SBV_X = 313;                        // แถบเลื่อนแนวนอน / แนวตั้ง
constexpr int MP_BTN_Y = 197, MP_BTN_H = 41;
static const int MP_BX[3] = {2, 56, 110};                            // แท็บ INJ / AF / IGT (ย้ายลงแถวปุ่มล่างสุด)
constexpr int MP_BW = 52;                                            // ขนาดปุ่มแท็บเท่าปุ่ม CLEAR / REC
static const int MP_KX[3] = {0, 164, 242};                         // ปุ่ม: (ว่าง) / CLEAR / REC  (ไม่มี BACK แล้ว ใช้ปัดเปลี่ยนหน้า)
static const int MP_KW[3] = {0, 76, 76};

static uint8_t mapTab = 1;            // 0 = INJ, 1 = AF, 2 = IGT
static int mapColOff = 0, mapRowOff = 0;           // มุมซ้ายบนของหน้าต่างที่มองเห็น
static uint32_t mapPanHold = 0;                    // ก่อนเวลานี้ = ผู้ใช้เลื่อนเอง ไม่ตามช่องสด
static int mapCurGi = -1, mapCurGc = -1;           // ช่องที่ตรงกับค่าสดตอนนี้
static int mapSelGi = -1, mapSelGc = -1;           // ช่องที่แตะดูค่า
static uint32_t mapSelUntil = 0; static char mapInfo[48] = "", mapInfo2[48] = "";
static bool mapRecOk = false;
static uint8_t mapArmClr = 0; static uint32_t mapArmUntil = 0;
static char mapMsg[32] = ""; static uint16_t mapMsgCol = C_DIM; static uint32_t mapMsgUntil = 0;
static uint32_t mapSeenSeq = 0;
static bool mapDirtyAll = true;
static Field fMpState, fMpLive, fMpPts, fMpMsg, fMpHdr, fMpBat, fMpRec;

static void mapRowRange(int gi, int& r0, int& r1) {
  int lo = MP_SPAN * (MAP_RPM_MIN / MP_SPAN + gi);
  r0 = lo <= MAP_RPM_MIN ? 0 : (lo - MAP_RPM_MIN) / MAP_RPM_STEP;
  r1 = (lo + MP_SPAN - MAP_RPM_STEP - MAP_RPM_MIN) / MAP_RPM_STEP;
  if (r1 > MAP_ROWS - 1) r1 = MAP_ROWS - 1;
  if (r0 > r1) r0 = r1;
}
static int mapRowRpm(int gi) { return MP_SPAN * (MAP_RPM_MIN / MP_SPAN + gi); }

static void mapClampOff() {
  int mc = MAP_COLS - MP_VC, mr = MP_NROWS - MP_VR;
  if (mc < 0) mc = 0; if (mr < 0) mr = 0;
  if (mapColOff > mc) mapColOff = mc; if (mapColOff < 0) mapColOff = 0;
  if (mapRowOff > mr) mapRowOff = mr; if (mapRowOff < 0) mapRowOff = 0;
}

// ---- สีของตาราง ----
static uint16_t mapColor(int tab, float v) {
  if (tab == 1) {            // AF : น้ำเงิน(รวย) -> ฟ้า -> เขียว -> เหลือง -> ส้ม -> แดง(ผอม)
    static const float a[] = {10.0f, 11.5f, 12.4f, 12.9f, 13.1f, 14.7f, 16.0f, 18.0f};
    static const uint16_t c[] = {rgb565(110, 50, 255), rgb565(30, 110, 255), rgb565(0, 184, 254), rgb565(0, 251, 254),
                                 rgb565(64, 251, 32), rgb565(253, 238, 3), rgb565(254, 144, 2), rgb565(252, 10, 32)};
    return gradCol(v, a, c, 8);
  }
  if (tab == 0) {            // INJ ms
    static const float a[] = {0.0f, 3.0f, 6.0f, 12.0f};
    static const uint16_t c[] = {rgb565(254, 190, 2), rgb565(254, 144, 2), rgb565(253, 86, 9), rgb565(252, 10, 32)};
    return gradCol(v, a, c, 4);
  }
  static const float a[] = {0.0f, 15.0f, 30.0f, 45.0f};   // IGT deg
  static const uint16_t c[] = {rgb565(0, 184, 254), rgb565(64, 251, 32), rgb565(253, 238, 3), rgb565(252, 10, 32)};
  return gradCol(v, a, c, 4);
}
static const uint8_t MP_VIDX[3] = {1, 0, 2};   // แท็บ -> ดัชนีใน MapAgg.v
static void mapFmtCell(char* b, size_t n, float v) { snprintf(b, n, "%.1f", v); }                       // ในช่อง: ทศนิยม 1 ตำแหน่งให้พอดีช่อง
static void mapFmtReal(char* b, size_t n, float v) { snprintf(b, n, mapTab == 0 ? "%.2f" : "%.1f", v); } // ในแถบสถานะ: ค่าเต็ม
static uint16_t mapTxtOn(uint16_t c) {         // เลือกตัวอักษรเข้ม/ขาวให้อ่านออกบนสีพื้น
  int r = ((c >> 11) & 31) << 3, g = ((c >> 5) & 63) << 2, b = (c & 31) << 3;
  return ((r * 30 + g * 59 + b * 11) / 100 > 105) ? (uint16_t)0x0000 : (uint16_t)0xFFFF;   // พื้นสว่าง = ตัวดำ (ห้ามใช้ C_BG เพราะกลางวันเป็นสีขาว)
}

// ---- วาดช่องเดียว (ถ้าอยู่ในหน้าต่างที่มองเห็น) ----
static void mapCell(int gi, int gc) {
  int vr = gi - mapRowOff, vc = gc - mapColOff;
  if (gi < 0 || gi >= MP_NROWS || gc < 0 || gc >= MAP_COLS || vr < 0 || vr >= MP_VR || vc < 0 || vc >= MP_VC) return;
  int x = MP_X0 + vc * MP_CW, y = MP_Y0 + vr * MP_RH;
  int r0, r1; mapRowRange(gi, r0, r1);
  MapAgg a; mapAggregate(r0, r1, gc, gc, a);
  uint16_t col = a.cnt ? mapColor(mapTab, a.v[MP_VIDX[mapTab]]) : (g_themeDay ? rgb565(206, 216, 232) : rgb565(14, 26, 50));   // ช่องว่าง
  tft.fillRect(x, y, MP_CW, MP_RH, N_BG);
  tft.fillRect(x, y, MP_CW - 1, MP_RH - 1, col);
  char b[10]; uint16_t fg;
  if (a.cnt) { mapFmtCell(b, sizeof b, a.v[MP_VIDX[mapTab]]); fg = mapTxtOn(col); }
  else { snprintf(b, sizeof b, "-"); fg = C_DIM; }
  txt(x + (MP_CW - 1) / 2, y + (MP_RH - 1) / 2, b, 1, fg, col, MC_DATUM);   // ตัวเลขในช่องฟอนต์ 1
  uint16_t oc = 0; bool ol = false;
  if (gi == mapSelGi && gc == mapSelGc) { oc = N_YEL; ol = true; }
  if (gi == mapCurGi && gc == mapCurGc) { oc = 0xFFFF; ol = true; }
  if (ol) {                                                    // กรอบ 2 px
    tft.drawRect(x, y, MP_CW - 1, MP_RH - 1, oc);
    tft.drawRect(x + 1, y + 1, MP_CW - 3, MP_RH - 3, oc);
  }
}

// ---- หัวตาราง TPS (บน) และ RPM (ซ้าย) ----
static void mapDrawHeaders() {
  for (int vc = 0; vc < MP_VC; vc++) {
    int gc = mapColOff + vc; if (gc >= MAP_COLS) break;
    int x = MP_X0 + vc * MP_CW; bool cur = (gc == mapCurGc);
    char b[8]; float t = MAP_TPS_AXIS[gc];
    if (fabsf(t - roundf(t)) < 0.05f) snprintf(b, sizeof b, "%.0f", t); else snprintf(b, sizeof b, "%.1f", t);
    tft.fillRect(x, MP_HDR_Y, MP_CW, MP_HDR_H, N_BG);
    tft.fillRect(x, MP_HDR_Y, MP_CW - 1, MP_HDR_H - 1, N_PANEL);
    txt(x + (MP_CW - 1) / 2, MP_HDR_Y + (MP_HDR_H - 1) / 2 - 1, b, 1, cur ? N_GRN : C_TXT, N_PANEL, MC_DATUM);
    if (cur) tft.fillRect(x, MP_HDR_Y + MP_HDR_H - 3, MP_CW - 1, 2, N_GRN);
  }
  for (int vr = 0; vr < MP_VR; vr++) {
    int gi = mapRowOff + vr; if (gi >= MP_NROWS) break;
    int y = MP_Y0 + vr * MP_RH; bool cur = (gi == mapCurGi);
    char b[8]; snprintf(b, sizeof b, "%d", mapRowRpm(gi));
    tft.fillRect(0, y, MP_X0, MP_RH, N_BG);
    tft.fillRect(0, y, MP_X0 - 1, MP_RH - 1, N_PANEL);
    txt((MP_X0 - 1) / 2 + 1, y + (MP_RH - 1) / 2, b, 1, cur ? N_YEL : C_TXT, N_PANEL, MC_DATUM);
    if (cur) tft.fillRect(0, y, 3, MP_RH - 1, N_YEL);
  }
}
static void mapDrawCorner() {
  tft.fillRect(0, MP_HDR_Y, MP_X0 - 1, MP_HDR_H - 1, N_PANEL);
  txt((MP_X0 - 1) / 2, MP_HDR_Y + (MP_HDR_H - 1) / 2 - 1, "RPM", 1, C_DIM, N_PANEL, MC_DATUM);
}

// ---- แถบเลื่อน ----
static void mapDrawScroll() {
  const uint16_t trk = g_themeDay ? rgb565(200, 210, 226) : rgb565(24, 40, 74), thb = g_themeDay ? rgb565(0, 105, 200) : rgb565(110, 160, 230);
  int tw = MP_CW * MP_VC;                                    // ราง 272 px
  tft.fillRect(MP_X0, MP_SBH_Y, tw, 3, trk);
  int mc = MAP_COLS - MP_VC; if (mc < 1) mc = 1;
  int thw = tw * MP_VC / MAP_COLS; if (thw < 14) thw = 14;
  tft.fillRect(MP_X0 + (tw - thw) * mapColOff / mc, MP_SBH_Y, thw, 3, thb);
  int th = MP_RH * MP_VR;                                    // ราง 153 px
  tft.fillRect(MP_SBV_X, MP_Y0, 3, th, trk);
  int mr = MP_NROWS - MP_VR; if (mr < 1) mr = 1;
  int thh = th * MP_VR / MP_NROWS; if (thh < 14) thh = 14;
  tft.fillRect(MP_SBV_X, MP_Y0 + (th - thh) * mapRowOff / mr, 3, thh, thb);
}

static void mapDrawTable() {
  mapClampOff();
  tft.fillRect(0, MP_TABS_Y + MP_TABS_H, SCREEN_W, MP_BTN_Y - (MP_TABS_Y + MP_TABS_H), N_BG);
  mapDrawCorner();
  mapDrawHeaders();
  for (int vr = 0; vr < MP_VR; vr++) for (int vc = 0; vc < MP_VC; vc++) mapCell(mapRowOff + vr, mapColOff + vc);
  mapDrawScroll();
}

// ---- ส่วนหัว / แท็บ / ปุ่ม ----
static void nButton(int x, int y, int w, int h, const char* label, uint16_t fg, uint16_t fill, uint16_t acc) {
  chamfer2(x, y, w, h, 5, acc, fill);
  txt(x + w / 2, y + h / 2, label, 2, fg, fill, MC_DATUM);
}
static void nButtonBig(int x, int y, int w, int h, const char* label, uint16_t fg, uint16_t fill, uint16_t acc) {   // ปุ่มล่างสุด: ตัวหนังสือใหญ่ (ถ้าไม่พอดีกรอบใช้ขนาดกลาง)
  chamfer2(x, y, w, h, 5, acc, fill);
  txt(x + w / 2, y + h / 2, label, txtWidth(label, 4) <= w - 8 ? 4 : 2, fg, fill, MC_DATUM);
}
static void mapHeaderStatic() {
  tft.fillRect(0, 0, SCREEN_W, 20, N_BG);
  tft.fillTriangle(3, 19, 11, 2, 61, 2, N_YEL);
  tft.fillTriangle(3, 19, 61, 2, 53, 19, N_YEL);
  txt(32, 11, "GRID", 2, C_BG, N_YEL, MC_DATUM);
  int ty = MP_TABS_Y + MP_TABS_H / 2;
  txt(160, ty, "RPM", 1, C_DIM, N_BG, ML_DATUM);
  txt(222, ty, "TPS", 1, C_DIM, N_BG, ML_DATUM);
  fMpRec.set(150, 10, 56, 2, ML_DATUM, N_BG);   fMpRec.reset();
  fMpHdr.set(222, 10, 44, 1, ML_DATUM, N_BG);   fMpHdr.reset();
  fMpBat.set(316, 10, 48, 2, MR_DATUM, N_BG);   fMpBat.reset();
  fMpLive.set(182, ty, 36, 1, ML_DATUM, N_BG);  fMpLive.reset();
  fMpPts.set(246, ty, 36, 1, ML_DATUM, N_BG);   fMpPts.reset();
}
static void mapTabs() {
  static const char* N[3] = {"INJ", "AF", "IGT"};
  static const char* T[3] = {"INJ TABLE", "AF TABLE", "IGT TABLE"};
  const uint16_t ac[3] = {K_ORG, N_GRN, C_CYAN};
  for (int i = 0; i < 3; i++) {                                       // แท็บอยู่แถวปุ่มล่างสุด ขนาด/ฟอนต์เดียวกับ CLEAR / REC
    bool sel = i == mapTab;
    nButtonBig(MP_BX[i], MP_BTN_Y, MP_BW, MP_BTN_H, N[i], sel ? C_BG : C_TXT, sel ? ac[i] : N_PANEL, ac[i]);
  }
  tft.fillRect(68, 0, 80, 20, N_BG);
  txt(70, 10, T[mapTab], 2, C_TXT, N_BG, ML_DATUM);
}
static void mapButtons() {
  if (mapArmClr) nButtonBig(MP_KX[1], MP_BTN_Y, MP_KW[1], MP_BTN_H, "SURE?", C_BG, K_ORG, K_ORG);
  else           nButtonBig(MP_KX[1], MP_BTN_Y, MP_KW[1], MP_BTN_H, "CLEAR", C_TXT, N_PANEL, K_BLUE);
  nButtonBig(MP_KX[2], MP_BTN_Y, MP_KW[2], MP_BTN_H, g_mapRec ? "REC ON" : "REC", C_TXT, g_mapRec ? rgb565(150, 10, 25) : N_PANEL, K_RED);
}
static void mapSetMsg(const char* m, uint16_t c) {
  snprintf(mapMsg, sizeof mapMsg, "%s", m); mapMsgCol = c; mapMsgUntil = millis() + 3500; fMpMsg.reset();
}

static void recToggle() {
  g_mapRec = !g_mapRec; mapRecOk = false; savePrefs();
  if (g_mapRec) mapSetMsg("RECORDING ALL MAPS", C_RED);
  else { bool ok = mapSave(); mapSetMsg(ok ? "REC OFF - SAVED" : "REC OFF - SAVE FAILED", ok ? N_GRN : C_RED); }
}

static void mapEnter() {
  tft.fillScreen(N_BG);
  mapHeaderStatic(); mapTabs(); mapButtons();
  mapColOff = 0; mapRowOff = 0; mapPanHold = 0;
  mapArmClr = 0; mapSelGi = mapSelGc = -1; mapDirtyAll = true; mapCurGi = mapCurGc = -1; mapSeenSeq = mapRecSeq();
}
static void mapLeave() { mapArmClr = 0; }

// ---- ตำแหน่งสดบนกริด ----
static bool mapLiveGroup(int& gi, int& gc) {
  int r = mapRowOfRpm((float)D.rpm);
  bool live = (ST == ECU_ONLINE);
  if (r < 0 || !live) return false;
  gi = (MAP_RPM_MIN + r * MAP_RPM_STEP) / MP_SPAN - MAP_RPM_MIN / MP_SPAN;
  gc = mapColOfTps(D.tpsPct);
  return gi >= 0 && gi < MP_NROWS;
}
// เลื่อนหน้าต่างให้เห็นช่องสด (คืน true ถ้ามีการเลื่อน)
static bool mapFollow(int gi, int gc) {
  int nc = mapColOff, nr = mapRowOff;
  if (gc < nc || gc >= nc + MP_VC) nc = gc - MP_VC / 2;
  if (gi < nr || gi >= nr + MP_VR) nr = gi - MP_VR / 2;
  int oc = mapColOff, orr = mapRowOff;
  mapColOff = nc; mapRowOff = nr; mapClampOff();
  return (oc != mapColOff || orr != mapRowOff);
}

static void mapUpdate(uint32_t now) {
  int gi = -1, gc = -1;
  if (!mapLiveGroup(gi, gc)) { gi = -1; gc = -1; }
  if (mapArmClr && now > mapArmUntil) { mapArmClr = 0; mapButtons(); }
  if (mapSelGi >= 0 && now > mapSelUntil) { int og = mapSelGi, oc = mapSelGc; mapSelGi = mapSelGc = -1; mapCell(og, oc); }
  if (gi >= 0 && now >= mapPanHold && !mapDirtyAll && (gi != mapCurGi || gc != mapCurGc)) {
    if (mapFollow(gi, gc)) mapDirtyAll = true;
  }

  if (mapDirtyAll) {
    mapDirtyAll = false; mapCurGi = gi; mapCurGc = gc; mapSeenSeq = mapRecSeq();
    mapDrawTable();
  } else {
    bool moved = (gi != mapCurGi || gc != mapCurGc);
    int og = mapCurGi, oc = mapCurGc;
    if (moved) {
      mapCurGi = gi; mapCurGc = gc;
      if (og >= 0) mapCell(og, oc);
      if (gi >= 0) mapCell(gi, gc);
      mapDrawHeaders();
    }
    uint32_t sq = mapRecSeq();
    if (sq != mapSeenSeq) {                      // มีการบันทึกใหม่ -> วาดช่องนั้นใหม่
      mapSeenSeq = sq;
      int lr = mapLastRow(), lc = mapLastCol();
      if (lr >= 0) {
        mapCell((MAP_RPM_MIN + lr * MAP_RPM_STEP) / MP_SPAN - MAP_RPM_MIN / MP_SPAN, lc);
        if (mapCurGi >= 0) mapCell(mapCurGi, mapCurGc);
      } else mapDirtyAll = true;                          // หลัง CLEAR / LOAD
    }
  }

  // ---- ส่วนหัว ----
  bool live = (ST == ECU_ONLINE);
  const char* hs = ST == ECU_ONLINE ? "ONLINE" : (ST == ECU_CONNECTING ? "CONNECT" : "OFF");
  uint16_t hc = ST == ECU_ONLINE ? N_GRN : (ST == ECU_CONNECTING ? C_YEL : C_DIM);
  static uint16_t lastDot = 0;
  if (hc != lastDot) { tft.fillCircle(214, 10, 4, hc); lastDot = hc; }
  fMpHdr.draw(hs, hc);
  char b[80];
  if (live) { snprintf(b, sizeof b, "%.1fV", sBatt); fMpBat.draw(b, colBatt(sBatt)); } else fMpBat.draw("--.-V", C_DIM);
  if (g_mapRec) { snprintf(b, sizeof b, "%s REC", ((now / 500) & 1) ? "*" : " "); fMpRec.draw(b, C_RED); } else fMpRec.draw("", N_BG);

  // ---- RPM / TPS สด (แถวแท็บ ขวา) ----
  snprintf(b, sizeof b, "%u", D.rpm);       fMpLive.draw(b, live ? N_YEL : C_DIM);
  snprintf(b, sizeof b, "%.1f", D.tpsPct);  fMpPts.draw(b, live ? N_YEL : C_DIM);
}

// ---- ทัช ----
// ปัดนิ้วบนตาราง = เลื่อนดู (ครั้งละ 4 คอลัมน์/แถว) ; ปัดนอกตาราง หรือปัดตอนตารางสุดขอบแล้ว = เปลี่ยนหน้า
static bool mapSwipe(int dx, int dy, int x0, int y0) {
  if (y0 < MP_HDR_Y || y0 >= MP_Y0 + MP_RH * MP_VR) return false;
  int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
  if (ax < 20 && ay < 20) return false;
  if (ax >= ay) {
    const int mc = MAP_COLS > MP_VC ? MAP_COLS - MP_VC : 0;
    if (dx < 0 && mapColOff >= mc) return false;              // เลื่อนสุดขอบแล้ว -> ปัดต่อ = เปลี่ยนไปหน้าถัดไป/ก่อนหน้า
    if (dx > 0 && mapColOff <= 0)  return false;
    mapColOff += (dx < 0) ? 4 : -4;
  } else        mapRowOff += (dy < 0) ? 4 : -4;
  mapClampOff();
  mapPanHold = millis() + 6000;
  mapDirtyAll = true;
  return true;
}

static void mapSelectCell(int gi, int gc) {
  static const char* NM[3] = {"INJ", "AF", "IGT"};
  int r0, r1; mapRowRange(gi, r0, r1);
  MapAgg a; mapAggregate(r0, r1, gc, gc, a);
  int lo = mapRowRpm(gi), hi = lo + MP_SPAN - MAP_RPM_STEP; if (hi > MAP_RPM_MAX) hi = MAP_RPM_MAX; if (lo < MAP_RPM_MIN) lo = MAP_RPM_MIN;
  snprintf(mapInfo, sizeof mapInfo, "%d-%d  TPS %.1f", lo, hi, MAP_TPS_AXIS[gc]);
  if (a.cnt) {
    char v[10]; mapFmtReal(v, sizeof v, a.v[MP_VIDX[mapTab]]);
    snprintf(mapInfo2, sizeof mapInfo2, "%s %s   N=%u", NM[mapTab], v, (unsigned)a.cnt);
  } else snprintf(mapInfo2, sizeof mapInfo2, "NO DATA");
  int og = mapSelGi, oc = mapSelGc;
  mapSelGi = gi; mapSelGc = gc; mapSelUntil = millis() + 8000;
  if (og >= 0) mapCell(og, oc);
  mapCell(gi, gc);
}
static bool mapTap(int x, int y) {
  // แท็บ INJ / AF / IGT (แถวปุ่มล่างสุด)
  for (int i = 0; i < 3; i++) if (hit(x, y, MP_BX[i], MP_BTN_Y, MP_BW, MP_BTN_H)) {
    if (mapTab != i) { mapTab = i; mapSelGi = mapSelGc = -1; mapTabs(); mapDirtyAll = true; }
    return true;
  }
  // ป้าย GRID (มุมซ้ายบน) -> ส่ง CSV ออก Serial
  if (y < 20 && x < 64) { mapSetMsg("CSV -> SERIAL 115200", C_CYAN); mapDumpCsv(Serial); mapSetMsg("CSV SENT", N_GRN); return true; }
  // ปุ่ม CLEAR (กด 2 ครั้ง) / REC
  if (hit(x, y, MP_KX[1], MP_BTN_Y, MP_KW[1], MP_BTN_H)) {
    if (mapArmClr) { mapArmClr = 0; mapClear(true); mapDirtyAll = true; mapButtons(); mapSetMsg("MAP CLEARED", C_ORG); }
    else { mapArmClr = 1; mapArmUntil = millis() + 3000; mapButtons(); }
    return true;
  }
  if (hit(x, y, MP_KX[2], MP_BTN_Y, MP_KW[2], MP_BTN_H)) { recToggle(); mapButtons(); return true; }
  // แตะแถบเลื่อนแนวนอน (ใต้ตาราง) : ซ้าย/ขวาของตัวเลื่อน = เลื่อนทีละหน้า
  if (y >= MP_SBH_Y - 1 && y < MP_BTN_Y - 2 && x >= MP_X0) {
    int tw = MP_CW * MP_VC, mc = MAP_COLS - MP_VC; if (mc < 1) mc = 1;
    int thw = tw * MP_VC / MAP_COLS; if (thw < 14) thw = 14;
    int tx = MP_X0 + (tw - thw) * mapColOff / mc;
    if (x < tx) mapColOff -= MP_VC; else if (x > tx + thw) mapColOff += MP_VC; else return true;
    mapClampOff(); mapPanHold = millis() + 6000; mapDirtyAll = true; return true;
  }
  // แตะแถบเลื่อนแนวตั้ง (ขอบขวาตาราง)
  if (x >= MP_SBV_X - 1 && y >= MP_Y0 && y < MP_Y0 + MP_RH * MP_VR) {
    int th = MP_RH * MP_VR, mr = MP_NROWS - MP_VR; if (mr < 1) mr = 1;
    int thh = th * MP_VR / MP_NROWS; if (thh < 14) thh = 14;
    int ty = MP_Y0 + (th - thh) * mapRowOff / mr;
    if (y < ty) mapRowOff -= MP_VR; else if (y > ty + thh) mapRowOff += MP_VR; else return true;
    mapClampOff(); mapPanHold = millis() + 6000; mapDirtyAll = true; return true;
  }
  // แตะที่ช่องตาราง = ดูค่าของช่องนั้น
  if (x >= MP_X0 && x < MP_X0 + MP_CW * MP_VC && y >= MP_Y0 && y < MP_Y0 + MP_RH * MP_VR) {
    int gi = mapRowOff + (y - MP_Y0) / MP_RH, gc = mapColOff + (x - MP_X0) / MP_CW;
    if (gi < MP_NROWS && gc < MAP_COLS) mapSelectCell(gi, gc);
    return true;
  }
  return y >= MP_HDR_Y;                                           // หัวตาราง/แถบสถานะ: ไม่ทำอะไร
}

// ============================================================
//  PAGE 3 : PLOT  (กราฟ real-time 5 ช่อง, แตะเพื่อเปิด/ปิดเส้น)
// ============================================================
constexpr int PLOT_X = 10, PLOT_Y = 64, PLOT_W = 300, PLOT_H = 130;
static TFT_eSprite* plotSpr = nullptr;
static Field fPlot[HCH];
static uint32_t plotT = 0;

static void plotButtons() {
  for (int i = 0; i < HCH; i++) {
    int x = 4 + i * 63;
    uint16_t c = chOn[i] ? CH_COL[i] : dimc(CH_COL[i], 3);
    tft.fillRoundRect(x, 24, 60, 34, 4, C_PANEL);
    tft.drawRoundRect(x, 24, 60, 34, 4, chOn[i] ? CH_COL[i] : C_EDGE);
    txt(x + 5, 29, CH_NAME[i], 1, c, C_PANEL, TL_DATUM);
    fPlot[i].set(x + 55, 47, 50, 2, MR_DATUM, C_PANEL);
    fPlot[i].reset();
  }
}
static void plotEnter() {
  tft.fillRect(0, CT, SCREEN_W, CH, C_BG);
  plotButtons();
  if (!plotSpr) {
    plotSpr = new TFT_eSprite(&tft);
    plotSpr->setColorDepth(16);
    if (!plotSpr->createSprite(PLOT_W, PLOT_H)) {
      plotSpr->setColorDepth(8);
      if (!plotSpr->createSprite(PLOT_W, PLOT_H)) { delete plotSpr; plotSpr = nullptr; }
    }
  }
  if (!plotSpr) txt(160, 120, "NO MEMORY FOR GRAPH", 2, C_RED, C_BG, MC_DATUM);
  txt(PLOT_X, PLOT_Y + PLOT_H + 6, "-15 s", 1, C_DIM, C_BG, TL_DATUM);
  txt(PLOT_X + PLOT_W, PLOT_Y + PLOT_H + 6, "now", 1, C_DIM, C_BG, TR_DATUM);
  plotT = 0;
}
static void plotUpdate(uint32_t now) {
  char b[16];
  float vals[HCH] = {sRpm, sTps, sAfr, D.spark, D.injDuty};
  static uint32_t legT = 0;
  if (now - legT > 150) {
    legT = now;
    for (int i = 0; i < HCH; i++) {
      if (i == 0) snprintf(b, sizeof b, "%d", (int)(vals[i] + 0.5f));
      else if (i == 1) snprintf(b, sizeof b, "%d", (int)(vals[i] + 0.5f));
      else snprintf(b, sizeof b, "%.1f", vals[i]);
      fPlot[i].draw(b, chOn[i] ? CH_COL[i] : dimc(CH_COL[i], 2));
    }
  }
  if (!plotSpr) return;
  plotSpr->fillSprite(C_BG);
  for (int k = 1; k < 4; k++) plotSpr->drawFastHLine(0, PLOT_H * k / 4, PLOT_W, C_GRID);
  for (int x = 0; x < PLOT_W; x += 60) plotSpr->drawFastVLine(x, 0, PLOT_H, C_GRID);
  plotSpr->drawRect(0, 0, PLOT_W, PLOT_H, C_EDGE);
  for (int c = 0; c < HCH; c++) {
    if (!chOn[c]) continue;
    int py = 0, y = 0;
    for (int i = 0; i < HN; i++) {
      int idx = (histHead + i) % HN;
      y = PLOT_H - 3 - (int)hist[c][idx] * (PLOT_H - 6) / 255;
      if (i > 0) {
        plotSpr->drawLine(i - 1, py, i, y, CH_COL[c]);
        plotSpr->drawLine(i - 1, py + 1, i, y + 1, CH_COL[c]);
      }
      py = y;
    }
  }
  plotSpr->pushSprite(PLOT_X, PLOT_Y);
}
static bool plotTap(int x, int y) {
  if (y >= 24 && y < 58) {
    int i = (x - 4) / 63;
    if (i >= 0 && i < HCH) { chOn[i] = !chOn[i]; plotButtons(); return true; }
  }
  return false;
}
static void plotLeave() {
  if (plotSpr) { plotSpr->deleteSprite(); delete plotSpr; plotSpr = nullptr; }
}

// ============================================================
//  PAGE 4 : DATA  (ค่าทั้งหมดที่แปลงแล้ว 20 รายการ)
// ============================================================
constexpr int DROWS = 10;
constexpr int DROW_H = 19;
static const char* DLABEL[20] = {
  "RPM", "TPS V", "TPS %", "TPS 100%", "TPS RAW", "EOT V", "EOT C", "BATT V", "INJ ms", "INJ %",
  "SPARK", "LTFT", "STFT", "O2 V", "AFR", "MODE", "GEAR", "SCS", "PUMP", "ECU"};
static Field fData[20];
static uint32_t dataT = 0;

static void dataEnter() {
  tft.fillRect(0, CT, SCREEN_W, CH, C_BG);
  tft.drawFastVLine(160, CT, CH, C_EDGE);
  for (int i = 0; i < 20; i++) {
    int col = i / DROWS, row = i % DROWS;
    int x = col * 161, y = CT + row * DROW_H;
    txt(x + 5, y + DROW_H / 2, DLABEL[i], 2, C_DIM, C_BG, ML_DATUM);
    tft.drawFastHLine(x + 2, y + DROW_H - 1, 156, C_GRID);
    if (i == 19) fData[i].set(x + 156, y + DROW_H / 2, 100, 1, MR_DATUM);
    else fData[i].set(x + 156, y + DROW_H / 2, 78, 2, MR_DATUM);
  }
  dataT = 0;
}
static void dataUpdate(uint32_t now) {
  if (now - dataT < 90) return;
  dataT = now;
  char b[24];
  uint16_t w = C_TXT;
  snprintf(b, sizeof b, "%u", D.rpm);            fData[0].draw(b, colRpm(D.rpm));
  snprintf(b, sizeof b, "%.2f", D.tpsV);         fData[1].draw(b, w);
  snprintf(b, sizeof b, "%.1f", D.tpsPct);       fData[2].draw(b, w);
  snprintf(b, sizeof b, "%.1f", D.tps100);       fData[3].draw(b, C_CYAN);
  snprintf(b, sizeof b, "%u", D.tpsRaw);         fData[4].draw(b, w);
  snprintf(b, sizeof b, "%.2f", D.eotV);         fData[5].draw(b, w);
  snprintf(b, sizeof b, "%.0f", D.eotC);         fData[6].draw(b, colEot(D.eotC));
  snprintf(b, sizeof b, "%.1f", D.batt);         fData[7].draw(b, colBatt(D.batt));
  snprintf(b, sizeof b, "%.2f", D.injMs);        fData[8].draw(b, w);
  snprintf(b, sizeof b, "%.1f", D.injDuty);      fData[9].draw(b, w);
  snprintf(b, sizeof b, "%.1f", D.spark);        fData[10].draw(b, w);
  snprintf(b, sizeof b, "%.3f", D.ltft);         fData[11].draw(b, w);
  snprintf(b, sizeof b, "%.3f", D.stft);         fData[12].draw(b, w);
  snprintf(b, sizeof b, "%.2f", D.o2V);          fData[13].draw(b, w);
  snprintf(b, sizeof b, "%.1f", D.afr);          fData[14].draw(b, colAfr(D.afr));
  snprintf(b, sizeof b, "%u", D.mode);           fData[15].draw(b, w);
  fData[16].draw(D.neutral ? "NEUTRAL" : "IN GEAR", D.neutral ? C_GREEN : C_TXT);
  fData[17].draw(D.scsOn ? "ON" : "OFF", D.scsOn ? C_GREEN : C_DIM);
  fData[18].draw(D.pump ? "ON" : "OFF", D.pump ? C_GREEN : C_DIM);
  if (D.hasId) ecuIdShort(D, b, sizeof b); else snprintf(b, sizeof b, "%s", (ST == ECU_ONLINE && !D.idGaveUp) ? "READING" : "--");
  fData[19].draw(b, C_YEL);
}
static bool dataTap(int, int) { return false; }
static void dataLeave() {}

// ============================================================
//  PAGE 5 : DTC
// ============================================================
static bool dtcHist = false;
static int dtcScroll = 0;
static DtcInfo dtcInfo;
static uint32_t dtcPollT = 0;
static uint32_t dtcSig = 0xFFFFFFFF;
static uint8_t armed = 0;               // 1 = CLEAR, 2 = RESET
static uint32_t armedUntil = 0;
static char dtcMsg[40] = "";
static uint16_t dtcMsgCol = C_DIM;
static CmdResult pDtc = CMD_NONE, pClr = CMD_NONE, pRst = CMD_NONE;
static Field fDtcMsg;

static void dtcTabs() {
  button(4, 24, 152, 22, "CURRENT", dtcHist ? C_DIM : C_TXT, dtcHist ? C_PANEL : dimc(C_RED, 2), dtcHist ? C_EDGE : C_RED);
  button(164, 24, 152, 22, "HISTORY", dtcHist ? C_TXT : C_DIM, dtcHist ? dimc(C_YEL, 2) : C_PANEL, dtcHist ? C_YEL : C_EDGE);
}
static void dtcButtons() {
  button(4, 184, 100, 26, "READ", C_TXT, dimc(C_CYAN, 2), C_CYAN);
  if (armed == 1) button(110, 184, 100, 26, "CONFIRM?", C_BG, C_ORG, C_ORG);
  else button(110, 184, 100, 26, "CLEAR", C_TXT, dimc(C_ORG, 2), C_ORG);
  if (armed == 2) button(216, 184, 100, 26, "CONFIRM?", C_BG, C_ORG, C_ORG);
  else button(216, 184, 100, 26, "RESET ECU", C_TXT, dimc(C_RED, 2), C_RED);
}
static const DtcList& dtcCur() { return dtcHist ? dtcInfo.hist : dtcInfo.cur; }

static void dtcDrawList() {
  tft.fillRect(0, 50, SCREEN_W, 114, C_BG);
  const DtcList& L = dtcCur();
  if (!dtcInfo.valid) {
    txt(160, 107, "PRESS READ", 4, C_DIM, C_BG, MC_DATUM);
    return;
  }
  if (L.count == 0) {
    txt(160, 107, "NO CODES", 4, C_GREEN, C_BG, MC_DATUM);
    return;
  }
  for (int r = 0; r < 6; r++) {
    int i = dtcScroll + r;
    if (i >= L.count) break;
    char code[8]; const char* desc;
    dtcFormat(L.code[i], code, &desc);
    int y = 50 + r * 19;
    txt(12, y + 9, code, 2, dtcHist ? C_YEL : C_RED, C_BG, ML_DATUM);
    txt(78, y + 9, desc, 2, C_TXT, C_BG, ML_DATUM);
    tft.drawFastHLine(8, y + 18, 270, C_GRID);
  }
  if (L.count > 6) {
    tft.fillTriangle(298, 56, 286, 76, 310, 76, dtcScroll > 0 ? C_CYAN : C_EDGE);
    tft.fillTriangle(298, 156, 286, 136, 310, 136, (dtcScroll + 6 < L.count) ? C_CYAN : C_EDGE);
  }
}
static void dtcSetMsg(const char* m, uint16_t c) {
  snprintf(dtcMsg, sizeof dtcMsg, "%s", m); dtcMsgCol = c;
  tft.fillRect(2, 164, 316, 19, C_BG);      // ล้างข้อความเดิม (ตัวอักษรมีหาง g/y/p)
  fDtcMsg.reset();
}
static void dtcEnter() {
  tft.fillRect(0, CT, SCREEN_W, CH, C_BG);
  dtcTabs(); dtcButtons();
  fDtcMsg.set(160, 174, 316, 2, MC_DATUM);
  dtcSig = 0xFFFFFFFF; dtcPollT = 0; armed = 0;
  pDtc = ecuDtcStatus(); pClr = ecuClearStatus(); pRst = ecuResetStatus();
  ecuGetDtc(dtcInfo);
}
static void dtcUpdate(uint32_t now) {
  if (now - dtcPollT > 250) { dtcPollT = now; ecuGetDtc(dtcInfo); }
  if (armed && now > armedUntil) { armed = 0; dtcButtons(); }

  CmdResult d = ecuDtcStatus(), c = ecuClearStatus(), r = ecuResetStatus();
  char b[40];
  if (d != pDtc) {
    pDtc = d;
    if (d == CMD_PENDING) dtcSetMsg("Reading codes...", C_CYAN);
    else if (d == CMD_OK) { snprintf(b, sizeof b, "Read OK: %u now / %u history", dtcInfo.cur.count, dtcInfo.hist.count); dtcSetMsg(b, C_GREEN); }
    else if (d == CMD_FAIL) dtcSetMsg("Read failed (no ECU reply)", C_RED);
  }
  if (c != pClr) {
    pClr = c;
    if (c == CMD_PENDING) dtcSetMsg("Clearing codes...", C_CYAN);
    else if (c == CMD_OK) dtcSetMsg("Codes cleared OK", C_GREEN);
    else if (c == CMD_FAIL) dtcSetMsg("Clear failed", C_RED);
  }
  if (r != pRst) {
    pRst = r;
    if (r == CMD_PENDING) dtcSetMsg("Resetting ECU...", C_CYAN);
    else if (r == CMD_OK) dtcSetMsg("ECU reset OK", C_GREEN);
    else if (r == CMD_FAIL) dtcSetMsg("Reset failed", C_RED);
  }
  fDtcMsg.draw(dtcMsg, dtcMsgCol);

  const DtcList& L = dtcCur();
  uint32_t sig = (dtcInfo.valid ? 1 : 0) | (L.count << 1) | (dtcScroll << 8) | ((dtcHist ? 1 : 0) << 12);
  for (int i = 0; i < L.count; i++) sig = sig * 31 + L.code[i];
  if (sig != dtcSig) { dtcSig = sig; dtcDrawList(); }
}
static bool dtcTap(int x, int y) {
  bool live = (ST == ECU_ONLINE);
  if (hit(x, y, 4, 24, 152, 22))   { dtcHist = false; dtcScroll = 0; dtcTabs(); dtcSig = 0xFFFFFFFF; return true; }
  if (hit(x, y, 164, 24, 152, 22)) { dtcHist = true;  dtcScroll = 0; dtcTabs(); dtcSig = 0xFFFFFFFF; return true; }
  if (hit(x, y, 280, 50, 40, 55)) { if (dtcScroll > 0) { dtcScroll--; dtcSig = 0xFFFFFFFF; } return true; }
  if (hit(x, y, 280, 110, 40, 55)) { if (dtcScroll + 6 < dtcCur().count) { dtcScroll++; dtcSig = 0xFFFFFFFF; } return true; }
  if (hit(x, y, 4, 184, 100, 26)) {
    armed = 0; dtcButtons();
    if (!live) dtcSetMsg("ECU not connected", C_RED); else ecuReadDtc();
    return true;
  }
  if (hit(x, y, 110, 184, 100, 26)) {
    if (!live) { dtcSetMsg("ECU not connected", C_RED); return true; }
    if (armed == 1) { armed = 0; dtcButtons(); ecuClearDtc(); }
    else { armed = 1; armedUntil = millis() + 3000; dtcButtons(); }
    return true;
  }
  if (hit(x, y, 216, 184, 100, 26)) {
    if (!live) { dtcSetMsg("ECU not connected", C_RED); return true; }
    if (armed == 2) { armed = 0; dtcButtons(); ecuResetEcu(); }
    else { armed = 2; armedUntil = millis() + 3000; dtcButtons(); }
    return true;
  }
  return false;
}
static void dtcLeave() { armed = 0; }

// ============================================================
//  PAGE 6 : SYS  (ข้อมูลระบบอย่างเดียว ; การตั้งค่าทั้งหมดอยู่ในหน้าปัดชุดตั้งค่าถัดไป)
// ============================================================
static Field fSys[7];
static uint32_t sysT = 0;
static const char* SYSL[7] = {"STATUS", "ECU ID", "FLASH COUNT", "UPDATE RATE", "ERRORS", "FREE HEAP", "UPTIME"};

static void sysEnter() {
  tft.fillRect(0, CT, SCREEN_W, CH, C_BG);
  for (int i = 0; i < 7; i++) {
    int y = 26 + i * 22;
    txt(8, y + 8, SYSL[i], 2, C_DIM, C_BG, ML_DATUM);
    fSys[i].set(312, y + 8, 190, 2, MR_DATUM);
  }
  button(4, 184, 312, 26, "RECONNECT", C_TXT, dimc(C_CYAN, 2), C_CYAN);
  sysT = 0;
}
static void sysUpdate(uint32_t now) {
  if (now - sysT < 400) return;
  sysT = now;
  char b[32];
  const char* s = ST == ECU_ONLINE ? "ONLINE" : ST == ECU_CONNECTING ? "CONNECTING" : "DISABLED";
  uint16_t c = ST == ECU_ONLINE ? C_GREEN : ST == ECU_CONNECTING ? C_YEL : C_DIM;
  if (ST == ECU_ONLINE) { snprintf(b, sizeof b, "%s  PEAK %u", s, (unsigned)D.peakRpm); fSys[0].draw(b, c); }   // แสดงรอบสูงสุดต่อท้ายสถานะ
  else fSys[0].draw(s, c);
  {                                                           // รหัส ECU : "เบอร์สั้น + รหัส hex" สลับกับ "ชื่อรุ่นรถ" ทุก 3 วิ (ถ้าพบในตาราง)
    char hx[16], sh[24]; const char* mdl; const char* prt; bool ap;
    ecuIdHex(D, hx, sizeof hx);
    if (!D.hasId) fSys[1].draw((ST == ECU_ONLINE && !D.idGaveUp) ? "READING..." : "--", C_DIM);
    else if (ecuIdLookup(D, &mdl, &prt, &ap)) {
      if ((now / 3000) & 1) { snprintf(b, sizeof b, "%s%.22s", ap ? "~" : "", mdl); fSys[1].draw(b, C_YEL); }
      else { ecuIdShort(D, sh, sizeof sh); snprintf(b, sizeof b, "%s %s", sh, hx); fSys[1].draw(b, C_TXT); }
    } else fSys[1].draw(hx, C_TXT);                           // ไม่อยู่ในตาราง -> โชว์รหัส hex
  }
  if (D.hasFlash) snprintf(b, sizeof b, "%u", D.flashCount); else snprintf(b, sizeof b, "%s", (ST == ECU_ONLINE && !D.idGaveUp) ? "READING..." : "--");
  if (D.recovery) { size_t k = strlen(b); snprintf(b + k, sizeof b - k, "  RECOVERY %s", D.recovery == 1 ? "OK" : "ERR"); }
  fSys[2].draw(b, D.recovery == 2 ? C_ORG : C_TXT);
  snprintf(b, sizeof b, "%.1f Hz", ecuRateHz()); fSys[3].draw(b, C_TXT);
  snprintf(b, sizeof b, "%lu", (unsigned long)ecuErrors()); fSys[4].draw(b, ecuErrors() ? C_ORG : C_TXT);
  snprintf(b, sizeof b, "%u KB", (unsigned)(ESP.getFreeHeap() / 1024)); fSys[5].draw(b, C_TXT);
  uint32_t sec = now / 1000;
  snprintf(b, sizeof b, "%02lu:%02lu:%02lu", (unsigned long)(sec / 3600), (unsigned long)(sec / 60 % 60), (unsigned long)(sec % 60));
  fSys[6].draw(b, C_TXT);
}
static void savePrefs() {
  prefs.putUChar("bri", g_bri);
  prefs.putUChar("pg2", (uint8_t)g_page);
  prefs.putBool("ecu", ecuEnabled());
  prefs.putUChar("lang", g_lang);
  prefs.putBool("rec", g_mapRec);
  prefs.putBool("tOn", g_tempOn);
  prefs.putUChar("tC", g_tempC);
  prefs.putBool("sOn", g_shiftOn);
  prefs.putUShort("sR", g_shiftRpm);
  prefs.putUChar("veh", ecuProfile());
  prefs.putUChar("spd", g_spdSrc);
  prefs.putBool("bnOn", g_bounceOn);
 prefs.putBool("day", g_dayMode);
 
}
static bool sysTap(int x, int y) {
  if (hit(x, y, 4, 184, 312, 26)) { ecuReconnect(); return true; }
  return false;
}
static void sysLeave() {}

// ============================================================
//  หน้าตั้งค่า 5 หน้า (ปัดซ้าย-ขวาเจอเองเหมือนหน้าเกจ ไม่มีเมนู ไม่ต้องกดเข้า-ออก)
//   1/5 ALERT   : เตือนเครื่องร้อน / เตือนเปลี่ยนเกียร์
//   2/5 VEHICLE : เตือนโหมดเด้ง / รุ่นรถ / แหล่งความเร็ว / บันทึกแมพ
//   3/5 DISPLAY : ความสว่าง / ภาษา / โหมดกลางวัน
//   4/5 PHONE   : Wi-Fi มือถือ (เปิด-ปิด / ชื่อ / รหัส / จำนวนเครื่องที่ต่อ / ความเร็ว GPS)
//   5/5 QR      : QR เข้า Wi-Fi + QR เปิดหน้าแอป
//  แตะที่ปุ่ม/ตัวเลขเพื่อเปลี่ยนค่าได้ทันที ค่าทุกอย่างจำไว้ใน flash
//  แจ้งเตือนแสดงที่หน้า HOME (แบนเนอร์กระพริบ) และแถบบนของหน้าอื่น
// ============================================================
constexpr int ST_N = 5;
static const char* const ST_TITLE[ST_N] = {"ALERT SETTINGS", "VEHICLE", "DISPLAY", "PHONE LINK", "SCAN QR"};

static void stHeader(int idx) {                                    // หัวหน้า + ตัวบอกตำแหน่งท้ายหน้า (จุด 5 จุด)
  tft.fillScreen(N_BG);
  for (int x = 0; x < SCREEN_W; x++) tft.drawPixel(x, 20, dimc(lerpc(C_CYAN, C_PURP, x / (float)SCREEN_W), 1));
  for (int x = 0; x < SCREEN_W; x++) tft.drawPixel(x, 21, dimc(lerpc(C_CYAN, C_PURP, x / (float)SCREEN_W), 3));
  txt(160, 10, ST_TITLE[idx], 2, C_TXT, N_BG, MC_DATUM);
  char b[8]; snprintf(b, sizeof b, "%d/%d", idx + 1, ST_N);
  txt(314, 10, b, 2, C_DIM, N_BG, MR_DATUM);
  for (int i = 0; i < ST_N; i++) tft.fillCircle(160 + (i - ST_N / 2) * 14, 229, i == idx ? 4 : 2, i == idx ? C_CYAN : C_EDGE);
  txt(14, 229, "<", 2, C_CYAN, N_BG, MC_DATUM);
  txt(306, 229, ">", 2, C_CYAN, N_BG, MC_DATUM);
}
static void stNoUpdate(uint32_t) {}
static bool stNoTap(int, int) { return true; }
static void stLeave() {}

// ---------- แถวมาตรฐาน (VEHICLE / DISPLAY) ----------
constexpr int SR_Y0 = 30, SR_H = 44;
static inline int srY(int r) { return SR_Y0 + r * SR_H; }
static void srClear(int r, const char* label) {
  int y = srY(r);
  tft.fillRect(0, y, SCREEN_W, SR_H - 1, N_BG);
  tft.drawFastHLine(6, y + SR_H - 2, 308, dimc(C_EDGE, 1));
  txt(8, y + SR_H / 2 - 1, label, 2, C_DIM, N_BG, ML_DATUM);
}
static void srToggle(int r, bool on) {
  button(190, srY(r) + 6, 120, 30, on ? "ON" : "OFF", C_TXT, on ? dimc(C_GREEN, 2) : C_PANEL, on ? C_GREEN : C_EDGE);
}

// ============================================================
//  1/5 ALERT  (เตือนเครื่องร้อน + เตือนเปลี่ยนเกียร์)
// ============================================================
static const int AL_Y[2] = {26, 104};          // 0 = อุณหภูมิ, 1 = เปลี่ยนเกียร์
constexpr int AL_H = 74;
static const int AL_BX[4] = {8, 58, 216, 266};
static Field fAlVal[2], fAlNow;
static uint32_t alNowT = 0;

static void alertToggle(int sec) {
  bool on = sec ? g_shiftOn : g_tempOn; int y = AL_Y[sec];
  button(232, y + 6, 76, 22, on ? "ON" : "OFF", C_TXT, on ? dimc(C_GREEN, 2) : C_PANEL, on ? C_GREEN : C_EDGE);
}
static void alertValue(int sec) {
  char b[12]; bool on = sec ? g_shiftOn : g_tempOn;
  if (sec) snprintf(b, sizeof b, "%u", (unsigned)g_shiftRpm); else snprintf(b, sizeof b, "%u", (unsigned)g_tempC);
  fAlVal[sec].draw(b, on ? (sec ? K_YEL : K_RED) : C_DIM);
}
static void alertSection(int sec) {
  static const char* LB[2][4] = {{"-5", "-1", "+1", "+5"}, {"-500", "-100", "+100", "+500"}};
  int y = AL_Y[sec]; uint16_t acc = sec ? K_YEL : K_RED;
  chamfer2(4, y, 312, AL_H, 8, acc);
  txt(14, y + 17, sec ? "SHIFT ALERT (RPM)" : "HIGH TEMP ALERT (C)", 2, C_TXT, N_BG, ML_DATUM);
  for (int i = 0; i < 4; i++) button(AL_BX[i], y + 34, 46, 34, LB[sec][i], C_TXT, C_PANEL, acc);
  fAlVal[sec].set(160, y + 51, 100, 4, MC_DATUM, N_BG);
  alertToggle(sec); fAlVal[sec].reset(); alertValue(sec);
}
static void alertEnter() {
  stHeader(0);
  alertSection(0); alertSection(1);
  fAlNow.set(160, 196, 300, 1, MC_DATUM, N_BG); fAlNow.reset();
  alNowT = 0;
}
static void alertUpdate(uint32_t now) {            // แสดงค่าสดไว้ช่วยตัดสินใจตั้งค่า
  if (now - alNowT < 250) return;
  alNowT = now;
  char b[40];
  if (ST == ECU_ONLINE) snprintf(b, sizeof b, "NOW  ECT %.0f C   RPM %u", D.eotC, D.rpm);
  else snprintf(b, sizeof b, "NOW  --");
  fAlNow.draw(b, C_DIM);
}
static bool alertTap(int x, int y) {
  for (int sec = 0; sec < 2; sec++) {
    int y0 = AL_Y[sec];
    if (hit(x, y, 232, y0 + 4, 80, 26)) {
      if (sec) g_shiftOn = !g_shiftOn; else g_tempOn = !g_tempOn;
      alertToggle(sec); alertValue(sec); savePrefs(); return true;
    }
    if (y >= y0 + 34 && y < y0 + 68) {
      static const int STEP[2][4] = {{-5, -1, 1, 5}, {-500, -100, 100, 500}};
      for (int i = 0; i < 4; i++) {
        if (x < AL_BX[i] || x >= AL_BX[i] + 46) continue;
        if (sec) g_shiftRpm = (uint16_t)constrain((int)g_shiftRpm + STEP[1][i], SHIFT_ALERT_MIN, SHIFT_ALERT_MAX);
        else     g_tempC    = (uint8_t)constrain((int)g_tempC + STEP[0][i], TEMP_ALERT_MIN, TEMP_ALERT_MAX);
        alertValue(sec); savePrefs(); return true;
      }
    }
  }
  return true;
}

// ============================================================
//  2/5 VEHICLE  (เตือนโหมดเด้ง / รุ่นรถ / แหล่งความเร็ว / บันทึกแมพ)
// ============================================================
static void carRow(int r) {
  static const char* L[4] = {"BOUNCE ALRT", "MODEL", "SPEED", "MAP REC"};
  srClear(r, L[r]);
  const int y = srY(r) + 6;
  if (r == 0) srToggle(0, g_bounceOn);
  if (r == 1) {
    const uint8_t p = ecuProfile();
    nButton(130, y, 180, 30, p == VEH_MANUAL ? "MANUAL" : (p == VEH_AUTO_CTS ? "AUTO-CTS" : "AUTO"), C_TXT, N_PANEL, p == VEH_MANUAL ? K_CYAN : K_ECU);
  }
  if (r == 2) {
    static const char* S[3] = {"AUTO", "ECU", "PHONE"};
    for (int i = 0; i < 3; i++) {
      bool on = g_spdSrc == i;
      button(130 + i * 62, y, 58, 30, S[i], C_TXT, on ? dimc(C_GREEN, 2) : C_PANEL, on ? C_GREEN : C_EDGE);
    }
  }
  if (r == 3) srToggle(3, g_mapRec);
}
static void carEnter() {
  stHeader(1);
  for (int r = 0; r < 4; r++) carRow(r);
}
static bool carTap(int x, int y) {
  if (y < SR_Y0 || y >= SR_Y0 + 4 * SR_H) return true;
  const int r = (y - SR_Y0) / SR_H;
  if (r == 0)      { if (!hit(x, y, 186, srY(0), 128, SR_H)) return true; g_bounceOn = !g_bounceOn; }
  else if (r == 1) { if (x < 126 || x >= 314) return true; ecuSetProfile((ecuProfile() + 1) % VEH_COUNT); }
  else if (r == 2) { if (x < 126 || x >= 126 + 3 * 62) return true; g_spdSrc = (uint8_t)((x - 130) / 62 < 0 ? 0 : (x - 130) / 62); if (g_spdSrc > 2) g_spdSrc = 2; }
  else             { if (!hit(x, y, 186, srY(3), 128, SR_H)) return true; recToggle(); }
  carRow(r); savePrefs();
  return true;
}

// ============================================================
//  3/5 DISPLAY  (ความสว่าง / ภาษา / โหมดกลางวัน)
// ============================================================
static void dispBar(int r) {
  int y = srY(r) + 8;
  tft.fillRoundRect(170, y, 104, 26, 3, C_PANEL);
  tft.drawRoundRect(170, y, 104, 26, 3, C_EDGE);
  int w = (g_bri - 10) * 98 / 245;
  tft.fillRoundRect(173, y + 3, w < 1 ? 1 : w, 20, 2, C_YEL);
}
static void dispRow(int r) {
  static const char* L[3] = {"LIGHT", "LANGUAGE", "DAY MODE"};
  srClear(r, L[r]);
  const int y = srY(r) + 6;
  if (r == 0) { button(130, y, 36, 30, "-", C_TXT, C_PANEL, C_EDGE); dispBar(0); button(278, y, 36, 30, "+", C_TXT, C_PANEL, C_EDGE); }
  if (r == 1) langButton(190, y, 120, 30);
  if (r == 2) srToggle(2, g_dayMode);
}
static void dispEnter() {
  stHeader(2);
  for (int r = 0; r < 3; r++) dispRow(r);
}
static bool dispTap(int x, int y) {
  if (y < SR_Y0 || y >= SR_Y0 + 3 * SR_H) return true;
  const int r = (y - SR_Y0) / SR_H;
  if (r == 0) {
    if (x >= 126 && x < 168)      setBrightness(g_bri > 35 ? g_bri - 25 : 10);
    else if (x >= 274)            setBrightness(g_bri < 230 ? g_bri + 25 : 255);
    else if (x >= 168)            setBrightness((uint8_t)constrain(10 + (x - 173) * 245 / 98, 10, 255));
    else return true;
  } else if (r == 1) {
    langTap(x, y, 190, srY(1) + 6, 120, 30);                        // เปลี่ยนภาษา -> langApply วาดหน้านี้ใหม่เอง
    return true;
  } else {
    if (!hit(x, y, 186, srY(2), 128, SR_H)) return true;
    g_dayMode = !g_dayMode;
    applyTheme(); savePrefs();
    dispEnter();                                                     // วาดทั้งหน้าใหม่ให้สีเปลี่ยนทันที
    return true;
  }
  dispRow(r); savePrefs();
  return true;
}

// ============================================================
//  4/5 PHONE LINK  (เชื่อมแอปมือถือ iOS/Android ผ่าน Wi-Fi ของเกจ)
//  มือถือเห็นหน้าจอเหมือนเกจ + ใช้ตั้งค่าได้ + ส่งความเร็ว GPS มาที่ช่อง SPEED
// ============================================================
static Field fPh[2];
static uint32_t phT = 0;
static void phoneToggle() {
  bool on = mobileEnabled();
  button(232, 28, 76, 26, on ? "ON" : "OFF", C_TXT, on ? dimc(C_GREEN, 2) : C_PANEL, on ? C_GREEN : C_EDGE);
}
static void wifiEnter() {
  stHeader(3);
  txt(8, 42, "WI-FI", 2, C_DIM, N_BG, ML_DATUM);    phoneToggle();
  txt(8, 76, "NAME", 2, C_DIM, N_BG, ML_DATUM);     txt(312, 76, MOBILE_SSID, 2, C_TXT, N_BG, MR_DATUM);
  txt(8, 102, "PASS", 2, C_DIM, N_BG, ML_DATUM);    txt(312, 102, MOBILE_PASS, 2, C_TXT, N_BG, MR_DATUM);
  txt(8, 128, "OPEN", 2, C_DIM, N_BG, ML_DATUM);    txt(312, 128, "192.168.4.1", 2, C_TXT, N_BG, MR_DATUM);
  txt(8, 154, "PHONES", 2, C_DIM, N_BG, ML_DATUM);  fPh[0].set(312, 154, 110, 2, MR_DATUM, N_BG);
  txt(8, 180, "GPS SPEED", 2, C_DIM, N_BG, ML_DATUM); fPh[1].set(312, 180, 120, 2, MR_DATUM, N_BG);
  txt(160, 208, "SWIPE FOR QR", 2, C_GREEN, N_BG, MC_DATUM);
  fPh[0].reset(); fPh[1].reset(); phT = 0;
}
static void wifiUpdate(uint32_t now) {
  if (now - phT < 300) return;
  phT = now;
  char b[24];
  if (!mobileEnabled()) fPh[0].draw("OFF", C_DIM);
  else { snprintf(b, sizeof b, "%d", mobileClients()); fPh[0].draw(b, mobileClients() ? C_GREEN : C_DIM); }
  float kmh;
  if (mobileSpeed(kmh)) { snprintf(b, sizeof b, "%.0f km/h", kmh); fPh[1].draw(b, C_GREEN); }
  else fPh[1].draw("--", C_DIM);
}
static bool wifiTap(int x, int y) {
  if (hit(x, y, 224, 24, 92, 34)) { mobileSetEnabled(!mobileEnabled()); phoneToggle(); }
  return true;
}

// ============================================================
//  5/5 QR  (1 = QR เข้า Wi-Fi ของเกจ (สแกนด้วยกล้องมือถือ) , 2 = QR เปิดหน้าแอป)
// ============================================================
static void qrEscape(char* o, size_t n, const char* s) {  // Wi-Fi QR: \ ; , : " ต้องใส่ \ นำหน้า
  size_t k = 0;
  for (; *s && k + 2 < n; s++) {
    if (*s == '\\' || *s == ';' || *s == ',' || *s == ':' || *s == '"') o[k++] = '\\';
    o[k++] = *s;
  }
  o[k] = 0;
}
// วาด QR (พื้นขาว โมดูลดำ) ลงกรอบ box x box ที่ (x0,y0) ; เลือกเวอร์ชันเล็กสุดที่ข้อความใส่ได้
static void qrDraw(int x0, int y0, int box, const char* text) {
  QRCode q; uint8_t buf[260];
  bool ok = false;
  static const uint8_t CAP_M[8] = {0, 14, 26, 42, 62, 84, 106, 122};   // ความจุ byte-mode ECC M ของเวอร์ชัน 1..7 (ไลบรารีไม่เช็คความจุเอง ต้องเช็คก่อน)
  size_t len = strlen(text);
  for (uint8_t v = 2; v <= 7 && !ok; v++) if (len <= CAP_M[v]) ok = qrcode_initText(&q, buf, v, ECC_MEDIUM, text) == 0;
  tft.fillRect(x0, y0, box, box, 0xFFFF);
  if (!ok) { txt(x0 + box / 2, y0 + box / 2, "QR ERROR", 2, 0x0000, 0xFFFF, MC_DATUM); return; }
  int sc = box / (q.size + 6);                            // เว้นขอบขาว 3 โมดูลรอบ QR
  if (sc < 1) sc = 1;
  int ox = x0 + (box - q.size * sc) / 2, oy = y0 + (box - q.size * sc) / 2;
  for (int y = 0; y < q.size; y++)
    for (int x = 0; x < q.size; x++)
      if (qrcode_getModule(&q, x, y)) tft.fillRect(ox + x * sc, oy + y * sc, sc, sc, 0x0000);
}
static void qrEnter() {
  stHeader(4);
  char t[128], ss[48], pp[48];
  qrEscape(ss, sizeof ss, MOBILE_SSID); qrEscape(pp, sizeof pp, MOBILE_PASS);
  snprintf(t, sizeof t, "WIFI:T:WPA;S:%s;P:%s;;", ss, pp);
  qrDraw(6, 26, 150, t);                                   // QR 1 : Wi-Fi
  qrDraw(164, 26, 150, "http://192.168.4.1");              // QR 2 : แอป
  txt(81, 188, "1 JOIN WI-FI", 2, C_GREEN, N_BG, MC_DATUM);
  txt(239, 188, "2 OPEN APP", 2, C_GREEN, N_BG, MC_DATUM);
  txt(81, 204, MOBILE_SSID, 1, C_DIM, N_BG, MC_DATUM);
  txt(239, 204, "192.168.4.1", 1, C_DIM, N_BG, MC_DATUM);
  if (!mobileEnabled()) txt(160, 216, "WI-FI IS OFF", 1, C_ORG, N_BG, MC_DATUM);
}


#include "gauge_pages.inc"
#include "gauge_pages2.inc"
#include "gauge_pages3.inc"

// ============================================================
//  Page table / manager
// ============================================================
struct PageDef {
  void (*enter)();
  void (*update)(uint32_t);
  bool (*tap)(int, int);
  void (*leave)();
  bool (*swipe)(int, int, int, int);   // dx, dy, x0, y0 -> true = หน้าจัดการเอง (เช่น เลื่อนตาราง)
  bool fs;                             // เต็มจอ (ไม่มีแถบบน/แถบเมนูล่าง)
};
static const PageDef PAGES[NPAGES] = {
  {homeEnter,  homeUpdate,  homeTap,  homeLeave,  nullptr, true},
  {mapEnter,   mapUpdate,   mapTap,   mapLeave,   mapSwipe, true},
  {plotEnter,  plotUpdate,  plotTap,  plotLeave,  nullptr, false},
  {dataEnter,  dataUpdate,  dataTap,  dataLeave,  nullptr, false},
  {dtcEnter,   dtcUpdate,   dtcTap,   dtcLeave,   nullptr, false},
  {sysEnter,   sysUpdate,   sysTap,   sysLeave,   nullptr, false},
  {alertEnter, alertUpdate, alertTap, stLeave,    nullptr, true},
  {carEnter,   stNoUpdate,  carTap,   stLeave,    nullptr, true},
  {dispEnter,  stNoUpdate,  dispTap,  stLeave,    nullptr, true},
  {wifiEnter,  wifiUpdate,  wifiTap,  stLeave,    nullptr, true},
  {qrEnter,    stNoUpdate,  stNoTap,  stLeave,    nullptr, true},
  {g1Enter,    g1Update,    gpTap,    gpLeave,    nullptr, true},
  {g2Enter,    g2Update,    gpTap,    gpLeave,    nullptr, true},
  {g3Enter,    g3Update,    gpTap,    gpLeave,    nullptr, true},
  {g4Enter,    g4Update,    gpTap,    gpLeave,    nullptr, true},
  {g5Enter,    g5Update,    gpTap,    gpLeave,    nullptr, true},
  {s1Enter,    s1Update,    gpTap,    sLeave,     nullptr, true},
  {s2Enter,    s2Update,    gpTap,    sLeave,     nullptr, true},
  {s3Enter,    s3Update,    gpTap,    sLeave,     nullptr, true},
  {s4Enter,    s4Update,    gpTap,    sLeave,     nullptr, true},
  {s5Enter,    s5Update,    gpTap,    sLeave,     nullptr, true},
  {s6Enter,    s6Update,    gpTap,    sLeave,     nullptr, true},
  {s7Enter,    s7Update,    gpTap,    sLeave,     nullptr, true},
  {s8Enter,    s8Update,    gpTap,    sLeave,     nullptr, true},
  {h1Enter,    h1Update,    hpTap,    hpLeave,    nullptr, true},
  {h2Enter,    h2Update,    hpTap,    hpLeave,    nullptr, true},
  {h3Enter,    h3Update,    hpTap,    hpLeave,    nullptr, true},
  {h4Enter,    h4Update,    hpTap,    hpLeave,    nullptr, true},
  {h5Enter,    h5Update,    hpTap,    hpLeave,    nullptr, true},
};

static void gotoPage(int p) {
  p = (p % NPAGES + NPAGES) % NPAGES;
  PAGES[g_page].leave();
  g_page = p;
  applyTheme();                                                                   // ธีมขึ้นกับหน้า (HOME/G/S = กลางคืนเสมอ)
  if (!PAGES[g_page].fs) { topStatic(); navDraw(); }
  PAGES[g_page].enter();
  savePrefs();
}

void uiForceRedraw() {             // วาดหน้าปัจจุบันซ้ำทั้งหน้า (มือถือเพิ่งต่อ -> ต้องได้ภาพเต็มโดยไม่ต้องเปลี่ยนหน้า)
  if (!PAGES[g_page].fs) { topStatic(); navDraw(); }
  PAGES[g_page].enter();
}

static void langApply() {          // เปลี่ยนภาษาแล้ววาดหน้าปัจจุบันใหม่ทั้งหน้า
  savePrefs();
  if (!PAGES[g_page].fs) { topStatic(); navDraw(); }
  PAGES[g_page].enter();
}

void uiSwipe(int dx, int dy, int x0, int y0) {
  if (PAGES[g_page].swipe && PAGES[g_page].swipe(dx, dy, x0, y0)) return;
  if (abs(dx) <= abs(dy)) {                         // ปัดขึ้น/ลง = ข้ามกลุ่ม : เกจ(HOME..H5) -> ข้อมูล(GRID..SYS) -> ตั้งค่า(5 หน้า)
    static const uint8_t GS[3] = {0, 19, 24};       // ตำแหน่งแรกของแต่ละกลุ่มใน PAGE_SEQ
    const int i = seqIndex(g_page);
    int g = i >= GS[2] ? 2 : (i >= GS[1] ? 1 : 0);
    g = (g + (dy < 0 ? 1 : 2)) % 3;
    gotoPage(PAGE_SEQ[GS[g]]);
    return;
  }
  // ปัดซ้าย = หน้าถัดไป , ปัดขวา = หน้าก่อนหน้า (วนครบทุกหน้า รวมหน้าตั้งค่า)
  const int i = seqIndex(g_page);
  gotoPage(PAGE_SEQ[(i + (dx < 0 ? 1 : NPAGES - 1)) % NPAGES]);
}

void uiTap(int x, int y) {
  if (!PAGES[g_page].fs && y >= NAV_Y) return;      // แถบล่าง = ตัวบอกตำแหน่ง ไม่ใช่ปุ่ม
  if (!PAGES[g_page].fs && y < CT) return;          // แถบบน = แสดงสถานะอย่างเดียว (ไม่มีเมนูให้กดเข้า)
  PAGES[g_page].tap(x, y);
}

// ============================================================
//  Splash  (หน้าบูต / รีบูต)  :  NAT ssk Remap
// ============================================================
static void splash() {
  tft.fillScreen(0x0000);                    // splash เป็นภาพมืดเสมอ (ไม่ใช้ C_BG เพราะโหมดกลางวันเป็นสีขาว -> จอขาววาบก่อนโปสเตอร์)
#if SPLASH_USE_POSTER
  // โปสเตอร์ "ช่างแชน By เจ้าเตยผักสด" (แปลงจากภาพ -> RGB565 เต็มจอ เก็บใน flash)
  tft.setSwapBytes(true);
  // ภาพกว้าง SPLASH_IMG_W (อาจกว้างกว่าจอ 320) -> วางกึ่งกลาง ตัดส่วนเกินซ้าย/ขวา วาดทีละแถว
  {
    const int ox = (SPLASH_IMG_W - SCREEN_W) / 2;          // พิกเซลที่ล้นข้างละเท่าไร (>=0)
    const int dw = SPLASH_IMG_W < SCREEN_W ? SPLASH_IMG_W : SCREEN_W;
    const int dx = SPLASH_IMG_W < SCREEN_W ? (SCREEN_W - SPLASH_IMG_W) / 2 : 0;
    const int sx = ox > 0 ? ox : 0;
    for (int y = 0; y < SPLASH_IMG_H && y < SCREEN_H; y++)
      tft.pushImage(dx, y, dw, 1, SPLASH_IMG + (uint32_t)y * SPLASH_IMG_W + sx);
  }
  tft.setSwapBytes(false);
#else
  // โลโก้ NAT Remap (แปลงจากภาพ -> RGB565 เก็บใน flash)
  const int lx = (SCREEN_W - SPLASH_LOGO_W) / 2;
  tft.setSwapBytes(true);
  tft.pushImage(lx, 0, SPLASH_LOGO_W, SPLASH_LOGO_H, SPLASH_LOGO);
  tft.setSwapBytes(false);


#endif
   // ค่อย ๆ สว่างขึ้น (Fade-in)
  const uint32_t t0 = millis();
  for (;;) {
    uint32_t e = millis() - t0;
    if (e >= 400) break;
    ledcWrite(0, (uint32_t)g_bri * e / 400);
    delay(8);
  }
  ledcWrite(0, g_bri);

  // หน้าโลโก้: แสดงภาพนิ่งอย่างเดียว (ไม่มีเลข % และไม่มีแถบโหลด) ค้างไว้ SPLASH_HOLD_MS แล้วเข้าหน้าหลัก
  delay(SPLASH_HOLD_MS);
}


// ============================================================
//  Begin / Loop
// ============================================================
void uiBegin() {
  prefs.begin("gauge", false);
  g_bri = prefs.getUChar("bri", 200);
  int savedPage = prefs.getUChar("pg2", 0);
  bool en = prefs.getBool("ecu", true);
  g_tempOn   = prefs.getBool("tOn", true);
  g_tempC    = (uint8_t)constrain((int)prefs.getUChar("tC", 110), TEMP_ALERT_MIN, TEMP_ALERT_MAX);
  g_shiftOn  = prefs.getBool("sOn", true);
  g_shiftRpm = (uint16_t)constrain((int)prefs.getUShort("sR", 9000), SHIFT_ALERT_MIN, SHIFT_ALERT_MAX);
  ecuSetProfile(prefs.getUChar("veh", VEH_AUTO));   // รุ่นรถ: ค่าเริ่มต้น = ออโต้ (Giorno) อ่านค่าได้ทันทีเมื่อเปิดสวิตช์กุญแจ
  g_spdSrc = (uint8_t)constrain((int)prefs.getUChar("spd", 0), 0, 2);
  g_bounceOn = prefs.getBool("bnOn", true);
  g_mapRec = prefs.getBool("rec", true);       // บันทึกตาราง AFR อัตโนมัติเมื่อมีข้อมูลจาก ECU
  g_dayMode = prefs.getBool("day", false);


  ledcSetup(0, 5000, 8);
  ledcAttachPin(PIN_BL, 0);
  ledcWrite(0, 0);

  tft.init();
  tft.setRotation(SCREEN_ROTATION);
  tft.invertDisplay(SCREEN_INVERT ? true : false);   // กำหนดการกลับขั้วสีจอเอง (ทับค่าเริ่มต้นของไดรเวอร์)
  tft.fillScreen(0x0000);
  ledcWrite(0, 0);             // ให้ไฟจอดับไว้ก่อน แล้ว splash จะค่อย ๆ เปิดขึ้น
  mapBegin();                  // จองหน่วยความจำ + โหลดตาราง AFR ที่เคยบันทึกไว้
  splash();
  g_lang = prefs.getUChar("lang", 0);          // โหลดภาษาหลัง splash (splash เป็นโลโก้อยู่แล้ว)

  ecuSetEnabled(en);

  g_page = (savedPage >= 0 && (savedPage <= P_SYS || (savedPage >= P_G1 && savedPage <= P_H5))) ? savedPage : 0;   // เปิดเครื่องไม่เด้งเข้าหน้าตั้งค่า
  applyTheme();                // ต้องเรียกหลังรู้หน้าที่จะเปิด (ธีมขึ้นกับหน้า)
  if (!PAGES[g_page].fs) { topStatic(); navDraw(); }
  PAGES[g_page].enter();
}

void uiLoop(uint32_t now) {
  static uint32_t last = 0;
  static uint32_t lastSeq = 0;
  if (now - last < FRAME_MS) return;
  float dt = (now - last) / 1000.0f;
  if (dt > 0.2f) dt = 0.2f;
  last = now;

  ecuGet(D);
  ST = ecuState();
  {                                                            // ความเร็ว: GPS จากมือถือ (ถ้าต่ออยู่และสด) ไม่งั้นใช้ค่าจาก ECU
    float kmh = 0; bool ph = mobileSpeed(kmh);
    if (g_spdSrc == 2 || (g_spdSrc == 0 && ph)) { D.hasSpeed = ph; D.speed = ph ? kmh : 0; g_spdPhone = ph; }
    else g_spdPhone = false;
  }

  // เลื่อนค่าให้ลื่น (exponential smoothing)
  float aR = 1.0f - expf(-dt / 0.065f);
  float aS = 1.0f - expf(-dt / 0.12f);
  float aT = 1.0f - expf(-dt / 0.35f);
  sRpm  += ((float)D.rpm - sRpm) * aR;
  sTps  += (D.tps100 - sTps) * aS;
  sAfr  += (D.afr - sAfr) * aS;
  sEot  += (D.eotC - sEot) * aT;
  sBatt += (D.batt - sBatt) * aT;
  if (sRpm < 1.0f && D.rpm == 0) sRpm = 0;

  // แจ้งเตือนอุณหภูมิสูง / เปลี่ยนเกียร์ (มี hysteresis กันกระพริบเปิด-ปิดรัว)
  {
    bool live = (ST == ECU_ONLINE);
    g_tempAct  = g_tempOn  && live && (g_tempAct  ? D.eotC >= (float)g_tempC - 2.0f : D.eotC >= (float)g_tempC);
    g_shiftAct = g_shiftOn && live && (g_shiftAct ? sRpm >= (float)g_shiftRpm - 300.0f : sRpm >= (float)g_shiftRpm);
    // โหมดเด้ง = ECU ยังไม่ล็อกโหมด (ค่าชดเชย LTFT/STFT วิ่งขึ้นลง เลขโหมดเปลี่ยนไปเรื่อย ๆ) -> แจ้งเตือนให้ล็อกโหมดด่วน
    // ล็อกแล้ว = LTFT และ STFT (ค่าจริงจาก ECU) นิ่งที่ ~0.998 และ MODE เป็น 0 หรือ 1 -> ไม่เตือน ; ต้องเข้าเงื่อนไขนิ่ง 300 ms (กันกระพริบ) และเครื่องติดอยู่
    static uint32_t bnT = 0;
    const bool locked = D.mode <= 1 && fabsf(D.ltft - BOUNCE_LOCK_VAL) <= BOUNCE_LOCK_TOL && fabsf(D.stft - BOUNCE_LOCK_VAL) <= BOUNCE_LOCK_TOL;
    if (g_bounceOn && live && D.rpm >= 500 && !locked) { if (!bnT) bnT = now ? now : 1; g_bounceAct = (now - bnT) >= 300; }
    else { bnT = 0; g_bounceAct = false; }
  }

  if (now - histT >= HIST_MS) { histT = now; histPush(); }

  // บันทึกตาราง MAP ตามอัตราข้อมูลจริงของ ECU (ทำงานทุกหน้า ไม่ใช่เฉพาะหน้า MAP)
  if (D.seq != lastSeq) {
    lastSeq = D.seq;
    if (g_mapRec && (ST == ECU_ONLINE)) mapRecOk = mapRecord(D);
  }

  // บันทึกตาราง AFR ลง flash อัตโนมัติทุก 2 นาที ขณะกำลัง REC (กันข้อมูลหายตอนดับเครื่อง)
  static uint32_t saveT = 0, savePts = 0;
  if (g_mapRec && now - saveT > 120000) {
    saveT = now;
    if (mapPoints() != savePts) { savePts = mapPoints(); mapSave(); }
  }

  static uint32_t dtcT = 0;
  if (now - dtcT > 400) {
    dtcT = now;
    DtcInfo di; ecuGetDtc(di);
    curDtcCount = di.valid ? di.cur.count : 0;
  }

  if (!PAGES[g_page].fs) topUpdate(now);
  PAGES[g_page].update(now);
}


// ============================================================
//  ตัวช่วยสำหรับแอปมือถือ : อ่าน/ตั้งค่าเกจจากระยะไกล (ไม่ส่งภาพ ส่งเฉพาะค่า)
// ============================================================
void uiGetInfo(UiInfo& o) {
  o.bri = g_bri; o.lang = g_lang; o.spdSrc = g_spdSrc; o.tempC = g_tempC; o.shiftRpm = g_shiftRpm;
  o.tempOn = g_tempOn; o.shiftOn = g_shiftOn; o.rec = g_mapRec;
  o.bounce = g_bounceAct; o.tempAct = g_tempAct; o.shiftAct = g_shiftAct;
}

void uiRemoteSet(const char* k, int v) {
  bool redraw = false;
  if      (!strcmp(k, "bri"))  setBrightness((uint8_t)constrain(v, 10, 255));
  else if (!strcmp(k, "lang")) { g_lang = v ? 1 : 0; langApply(); return; }       // langApply บันทึก + วาดหน้าใหม่เอง
  else if (!strcmp(k, "veh"))  { ecuSetProfile((uint8_t)constrain(v, 0, (int)VEH_COUNT - 1)); redraw = true; }
  else if (!strcmp(k, "ecu"))  { ecuSetEnabled(v != 0); }
  else if (!strcmp(k, "tOn"))  { g_tempOn = v != 0; redraw = true; }
  else if (!strcmp(k, "tC"))   { g_tempC = (uint8_t)constrain(v, TEMP_ALERT_MIN, TEMP_ALERT_MAX); redraw = true; }
  else if (!strcmp(k, "sOn"))  { g_shiftOn = v != 0; redraw = true; }
  else if (!strcmp(k, "sR"))   { g_shiftRpm = (uint16_t)constrain(v, SHIFT_ALERT_MIN, SHIFT_ALERT_MAX); redraw = true; }
  else if (!strcmp(k, "rec"))  { if ((v != 0) != g_mapRec) recToggle(); redraw = true; }
  else if (!strcmp(k, "spd"))  { g_spdSrc = (uint8_t)constrain(v, 0, 2); redraw = true; }
  else if (!strcmp(k, "mc"))   { mapClear(true); mapDirtyAll = true; redraw = true; }
  else if (!strcmp(k, "ms"))   { mapSave(); return; }
  else return;
  savePrefs();
  if (redraw && (g_page == P_SYS || g_page == P_GRID || (g_page >= P_ST_ALERT && g_page <= P_ST_QR))) uiForceRedraw();
}
