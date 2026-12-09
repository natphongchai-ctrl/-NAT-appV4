// ============================================================
//  PAGE 15-22 : GAUGE PAGES S1..S8  (ชุด "หน้าเกจ 8 แบบ ปัดเปลี่ยนได้" ตามภาพต้นฉบับ  -  320x240 เต็มจอ)
//   S1 = เข็มรอบ (วงล้อ) + 6 ช่อง      พื้นภาพ bg_s_image
//   S2 = รอบตัวใหญ่ + แถบรอบ + AFR/TEMP/TPS/BAT
//   S3 = เข็มรอบ + 7 ช่อง (AFR, TPS, TEMP, INJ, IGT, BAT, RPM)
//   S4 = รอบ + AFR ตัวใหญ่ (+ TPS/TEMP/MODE)
//   S5 = ข้อมูลรวม 13 ค่า
//   S6 = ความเร็ว GPS/ECU ตัวใหญ่ + RPM/AFR/TPS/EOT
//   S7 = 6 ช่องใหญ่ (TPS BAT AFR TEMP RPM INJ) มีแถวจุดบอกระดับ
//   S8 = รอบแบบสนาม   ** ช่อง SPEED ในต้นฉบับ เปลี่ยนเป็น AFR **
//  ปัดซ้าย/ขวา = สลับหน้า   แตะ = กลับเมนู   (เข้าจาก MENU > GAUGES A / ALL DATA 13)
//  ไฟล์นี้ถูก #include จาก ui.cpp ต่อจาก gauge_pages.inc (ใช้ตัวช่วย gp* / ข้อมูล D ร่วมกัน)
// ============================================================

constexpr uint16_t S_MAGB = rgb565(214, 22, 200);             // ม่วงชมพูของหน้า S8
// สีประจำค่า (ใช้เหมือนกันทุกหน้า S1-S8 : ขอบการ์ด + ป้าย + แถบเน้น)
static uint16_t A_RPM = K_RPM, A_TPS = K_SKY, A_TEMP = K_AMBER, A_AFR = K_LIME, A_BAT = K_CYAN, A_INJ = K_MAG, A_IGT = K_ORG, A_MODE = K_PURP;

static void sBg() {                                                                   // พื้นหลังภาพ bg_s_image.h (ใช้ร่วมทุกหน้า S1-S8)
  g_gpSolid = false; g_sImg = true; sArN = 0;
  g_bgHook = sHookCopy;                                                               // ข้อความโปร่ง ดึงพื้นหลังจากภาพ/การ์ด
  gpBg();
}
static void sArea(uint8_t kind, int x, int y, int w, int h, uint16_t c0 = 0, uint16_t c1 = 0) {
  if (sArN >= 40) return;
  SArea& a = sAr[sArN++];
  a.x = x; a.y = y; a.w = w; a.h = h; a.kind = kind; a.c0 = c0; a.c1 = c1;
}
static void sGlassCirc(int cx, int cy, int r) { sArea(1, cx, cy, r, 0); gpRestore(cx - r, cy - r, 2 * r + 1, 2 * r + 1); }   // วงกลมโปร่งมืดบนภาพ
static void sSolid(int x, int y, int w, int h, uint16_t c) { sArea(2, x, y, w, h, c); tft.fillRect(x, y, w, h, c); }       // สี่เหลี่ยมสีทึบ (ข้อความบนนี้ใช้สีนี้เป็นพื้น)
static void sGrad(int x, int y, int w, int h, uint16_t c0, uint16_t c1) { sArea(3, x, y, w, h, c0, c1); gpRestore(x, y, w, h); }
static void sCard(int x, int y, int w, int h, uint16_t edge, int c = 7) {   // การ์ดกระจกมืดโปร่งบนภาพ + ตัดมุม + แถบเน้นหนาที่ขอบบน/ล่าง
  sArea(0, x, y, w, h);
  gpRestore(x, y, w, h);
  tft.drawRect(x, y, w, h, edge);
  tft.drawRect(x + 1, y + 1, w - 2, h - 2, dimc(edge, 2));
  static uint16_t row[24];
  tft.setSwapBytes(true);
  for (int r = 0; r <= c && c < 23; r++) {                                   // มุมซ้ายบน/ขวาล่างถูกตัด -> คืนภาพเต็มความสว่าง
    const int n = c - r + 1;
    for (int i = 0; i < n; i++) row[i] = pgm_read_word(&bg_s_image[(y + r) * SCREEN_W + x + i]);
    tft.pushImage(x, y + r, n, 1, row);
    for (int i = 0; i < n; i++) row[i] = pgm_read_word(&bg_s_image[(y + h - 1 - r) * SCREEN_W + x + w - n + i]);
    tft.pushImage(x + w - n, y + h - 1 - r, n, 1, row);
  }
  tft.setSwapBytes(false);
  tft.drawLine(x + c, y, x, y + c, edge);
  tft.drawLine(x + w - 1 - c, y + h - 1, x + w - 1, y + h - 1 - c, edge);
  tft.fillRect(x + c + 3, y, 26, 3, edge);
  tft.fillRect(x + w - c - 29, y + h - 3, 26, 3, edge);
}
static void sLeave() { gpFlashSet(false); g_gpSolid = false; g_sImg = false; g_bgHook = nullptr; }

// ============================================================
//  S1 : เข็มรอบ + 6 ช่อง
// ============================================================
static void s1Enter() {
  sBg();
  sGlassCirc(G1_CX, G1_CY, 86);
  tft.drawCircle(G1_CX, G1_CY, 88, dimc(G_EDGE, 3));
  tft.drawCircle(G1_CX, G1_CY, 87, rgb565(0, 140, 215));
  tft.drawCircle(G1_CX, G1_CY, 86, dimc(G_EDGE, 2));
  tft.drawCircle(G1_CX, G1_CY, 56, dimc(G_EDGE, 3));
  g1Arc.init(G1_CX, G1_CY, 60, 72, G_A0, G_SWEEP, 64, gpArcZone); g1Arc.dimN = 2; g1Arc.gap = -0.35f;
  gpTicks(G1_CX, G1_CY, 75, 82, 1, 2, rgb565(220, 232, 245), rgb565(110, 128, 150));
  {
    const int kmax = (int)(RPM_MAX / 1000.0f + 0.5f);
    char nb[4];
    for (int k = 0; k <= kmax; k += 2) {                       // ตัวเลขสเกลในวง 0,2,4..12
      float a = (G_A0 + G_SWEEP * k / kmax) * (float)DEG_TO_RAD;
      snprintf(nb, sizeof nb, "%d", k);
      gpLbl(G1_CX + (int)lroundf(48 * sinf(a)), G1_CY - (int)lroundf(48 * cosf(a)), nb, (k * 1000.0f >= RPM_WARN) ? K_RED :0xFFFF, 2, MC_DATUM);
    }
  }
  gpLbl(G1_CX, G1_CY + 12, "RPM", G_LBL, 2, TC_DATUM);
  gpLbl(G1_CX, G1_CY + 36, "x1000", G_LBL, 1, TC_DATUM);
  gpvN = 0;
  gpvAdd(G1_CX - 36, G1_CY - 24, 72, 34, 1, 3, GV_RPM, 0xFFFF);
  sCard(190, 6, 126, 52, A_TPS);   gpLbl(198, 10, "TPS", A_TPS);   gpLbl(308, 12, "deg", G_LBL, 1, TR_DATUM);
  sCard(190, 63, 126, 52, A_TEMP); gpLbl(198, 67, "ECT", A_TEMP);  gpLbl(308, 69, "C", G_LBL, 1, TR_DATUM);
  sCard(190, 120, 126, 60, A_AFR); gpLbl(198, 124, "AFR", A_AFR); gpLbl(308, 126, "A/F", G_LBL, 1, TR_DATUM);
  gpvAdd(232, 24, 76, 32, 2, 3, GV_TPS, A_TPS);
  gpvAdd(232, 81, 76, 32, 2, 3, GV_TEMP, A_TEMP);
  gpvAdd(222, 138, 86, 40, 2, 4, GV_AFR, K_LIME);
  sCard(4, 188, 100, 48, A_INJ);   gpLbl(12, 192, "INJ", A_INJ);  gpLbl(98, 194, "ms", G_LBL, 1, TR_DATUM);
  sCard(110, 188, 100, 48, A_IGT); gpLbl(118, 192, "IGT", A_IGT); gpLbl(204, 194, "deg", G_LBL, 1, TR_DATUM);
  sCard(216, 188, 100, 48, A_BAT); gpLbl(224, 192, "BAT", A_BAT); gpLbl(310, 194, "V", G_LBL, 1, TR_DATUM);
  gpvAdd(10, 207, 88, 28, 2, 2, GV_INJ, C_TXT);
  gpvAdd(116, 207, 88, 28, 2, 2, GV_IGT, C_TXT);
  gpvAdd(222, 207, 88, 28, 2, 2, GV_BAT, C_TXT);
  gpvUpdate(true);
  g1Arc.set(gpRpmFrac());
}
static void s1Update(uint32_t now) { gpShiftFlash(now); g1Arc.set(gpRpmFrac()); gpvUpdate(); }

// ============================================================
//  S2 : รอบตัวใหญ่ + แถบรอบ + 4 ช่อง
// ============================================================
static GpBar s2Bar;
static void sRow(int x, int y, int w, int h, uint16_t edge, const char* lab, uint16_t lc, const char* unit, uint8_t id, uint16_t vc) {
  sCard(x, y, w, h, edge, 6);
  gpLbl(x + 8, y + h / 2, lab, lc, 2, ML_DATUM);
  gpLbl(x + w - 6, y + h - 6, unit, G_LBL, 1, BR_DATUM);
  gpvAdd(x + 50, y + 4, w - 50 - 32, h - 8, 2, 3, id, vc);
}
static void s2Enter() {
  sBg();
  gpvN = 0;
  sCard(4, 4, 312, 92, A_RPM, 8);
  tft.fillTriangle(6, 82, 6, 93, 17, 93, K_LIME);               // มุมเขียวซ้าย/ขวาล่างของการ์ด RPM
  tft.fillTriangle(313, 82, 313, 93, 302, 93, K_LIME);
  gpvAdd(40, 10, 240, 58, 1, 4, GV_RPM, C_TXT);
  gpLbl(160, 74, "RPM", G_LBL, 2, TC_DATUM);
  sCard(4, 100, 312, 48, A_RPM, 6);
  gpScale(14, 304, 103, 3, 2);
  s2Bar.init(12, 121, 296, 20); s2Bar.seg = 5; s2Bar.redZone = true;
  sRow(4, 152, 154, 40, A_AFR, "AFR", A_AFR, "A/F", GV_AFR, A_AFR);
  sRow(162, 152, 154, 40, A_TEMP, "ECT", A_TEMP, "C", GV_TEMP, C_TXT);
  sRow(4, 196, 154, 40, A_TPS, "TPS", A_TPS, "deg", GV_TPS, C_TXT);
  sRow(162, 196, 154, 40, A_BAT, "BAT", A_BAT, "V", GV_BAT, C_TXT);
  gpvUpdate(true);
  s2Bar.set(gpRpmFrac());
}
static void s2Update(uint32_t now) { gpShiftFlash(now); s2Bar.set(gpRpmFrac()); gpvUpdate(); }

// ============================================================
//  S3 : เข็มรอบ + 7 ช่อง   (ใช้วงเกจ/เข็มเดียวกับ G3)
// ============================================================
static void s3Enter() {
  sBg();
  sGlassCirc(G3_CX, G3_CY, 85);
  g3Static();
  g3Frac = -1;
  gpvN = 0;
  sCard(190, 6, 126, 62, K_LIME);
  gpLbl(198, 10, "AFR", K_LIME); gpLbl(308, 12, "A/F", G_LBL, 1, TR_DATUM);
  gpvAdd(214, 26, 94, 40, 2, 4, GV_AFR, K_LIME);
  static const char* L[5]    = {"TPS", "ECT", "INJ", "IGT", "BAT"};
  static const char* U[5]    = {"deg", "C", "ms", "deg", "V"};
  static const uint8_t ID[5] = {GV_TPS, GV_TEMP, GV_INJ, GV_IGT, GV_BAT};
  const uint16_t EC[5] = {A_TPS, A_TEMP, A_INJ, A_IGT, A_BAT};
  const uint16_t VC[5] = {A_TPS, A_TEMP, C_TXT, C_TXT, C_TXT};
  for (int i = 0; i < 5; i++) {
    int y = 74 + i * 26;
    sCard(190, y, 126, 24, EC[i], 5);
    gpLbl(196, y + 12, L[i], EC[i], 1, ML_DATUM);
    gpLbl(311, y + 12, U[i], G_LBL, 1, MR_DATUM);
    gpvAdd(226, y + 4, 56, 16, 2, 1, ID[i], VC[i]);
  }
  sCard(4, 190, 176, 46, A_RPM);
  gpLbl(14, 213, "RPM", A_RPM, 4, ML_DATUM);
  gpLbl(172, 196, "rpm", G_LBL, 1, TR_DATUM);
  gpvAdd(76, 202, 92, 30, 2, 3, GV_RPM, C_TXT);
  gpvUpdate(true);
  g3Pivot();
}
#define s3Update g3Update


// ============================================================
//  S4 : รอบ + AFR ตัวใหญ่
// ============================================================
static GpBar s4Bar;
static void s4Enter() {
  sBg();
  gpvN = 0;
  sCard(4, 4, 312, 46, A_RPM, 6);
  gpScale(14, 304, 6, 2, 2);
  s4Bar.init(12, 25, 296, 20); s4Bar.seg = 4; s4Bar.redZone = true;
  sCard(4, 54, 196, 82, A_RPM, 8);
  gpvAdd(10, 62, 184, 54, 2, 4, GV_RPM, C_TXT);
  gpLbl(192, 130, "RPM", G_LBL, 2, BR_DATUM);
  sCard(204, 54, 112, 38, A_TPS, 6);  gpLbl(212, 58, "TPS", A_TPS, 2);  gpLbl(308, 60, "deg", G_LBL, 1, TR_DATUM);
  sCard(204, 98, 112, 38, A_TEMP, 6); gpLbl(212, 102, "ECT", A_TEMP, 2); gpLbl(308, 104, "C", G_LBL, 1, TR_DATUM);
  gpvAdd(236, 68, 72, 22, 2, 2, GV_TPS, C_TXT);
  gpvAdd(236, 112, 72, 22, 2, 2, GV_TEMP, A_TEMP);
  sCard(4, 140, 194, 96, A_AFR, 8);
  gpLbl(12, 146, "AFR", A_AFR, 4);
  gpLbl(190, 148, "A/F", G_LBL, 2, TR_DATUM);
  gpvAdd(30, 172, 156, 58, 2, 4, GV_AFR, K_LIME);
  sCard(202, 140, 114, 96, A_MODE, 8);
  gpLbl(210, 146, "MODE", A_MODE, 2);
  gpvAdd(212, 172, 94, 56, 1, 4, GV_MODE, C_TXT);
  gpvUpdate(true);
  s4Bar.set(gpRpmFrac());
}
static void s4Update(uint32_t now) { gpShiftFlash(now); s4Bar.set(gpRpmFrac()); gpvUpdate(); }

// ============================================================
//  S5 : ข้อมูลรวม 13 ค่า
// ============================================================
static void s5Enter() {
  sBg();
  gpvN = 0;
  sCard(4, 2, 312, 30, A_RPM, 6);
  gpLbl(12, 4, "ข้อมูลรวม", C_TXT, 4);
  // (ลายหมากรุกหัวตารางถูกปิดไว้แล้ว: ลบลูป for ที่เหลือค้าง ซึ่งเดิมทำให้ไอคอน ECU ถูกวาดซ้ำ 30 รอบทุกครั้งที่เข้าหน้า)
  tft.fillRoundRect(238, 12, 20, 11, 3, K_YEL);                  // ไอคอน ECU
  tft.fillRect(243, 8, 10, 4, K_YEL); tft.fillRect(234, 15, 4, 5, K_YEL); tft.fillRect(258, 15, 4, 5, K_YEL);
  fG5St.set(310, 17, 0, 4, MR_DATUM, N_BG); fG5St.reset();
  static const char* L[12]    = {"RPM", "TPS", "ECT", "VBAT", "AFR", "O2", "INJ", "IGT", "STFT", "LTFT", "MODE", "IAT"};
  static const char* U[12]    = {"rpm", "deg", "C", "V", "A/F", "V", "ms", "deg", "x", "x", "", "C"};
  static const uint8_t ID[12] = {GV_RPM, GV_TPS, GV_TEMP, GV_BAT, GV_AFR, GV_O2, GV_INJ3, GV_IGT, GV_STFT, GV_LTFT, GV_MODE, GV_IAT};
  const uint16_t EC[12] = {A_RPM, A_TPS, A_TEMP, A_BAT, A_AFR, A_AFR, A_INJ, A_IGT, K_GREY, K_GREY, A_MODE, A_TEMP};
  for (int i = 0; i < 12; i++) {
    int col = i % 2, row = i / 2;
    int x = col ? 162 : 4, y = 36 + row * 28, w = 154, h = 25;
    const bool afr = ID[i] == GV_AFR;
    uint16_t tc = afr ? A_AFR : C_TXT;
    sCard(x, y, w, h, EC[i], 5);
    gpLbl(x + 8, y + h / 2, L[i], EC[i], 2, ML_DATUM);
    gpLbl(x + w - 7, y + h / 2 + 3, U[i], G_LBL, 1, MR_DATUM);
    gpvAdd(x + 54, y + 3, w - 54 - 36, h - 6, 2, 1, ID[i], tc);
  }
  sCard(4, 205, 312, 28, A_AFR, 5);
  gpLbl(12, 219, "MAP", A_AFR, 2, ML_DATUM);
  gpLbl(308, 222, "kPa", G_LBL, 1, MR_DATUM);
  gpvAdd(110, 208, 164, 22, 2, 1, GV_MAP, C_TXT);
  gpvUpdate(true);
  g5Status(true);
}
static void s5Update(uint32_t now) { gpShiftFlash(now); gpvUpdate(); g5Status(false); }

// ============================================================
//  S6 : ความเร็ว GPS/ECU ตัวใหญ่
// ============================================================
static GpBar s6Bar;
static void s6Card(int x, int y, int w, int h, uint16_t edge, uint16_t lc, const char* lab, const char* unit, uint8_t id, uint16_t vc) {
  sCard(x, y, w, h, edge, 6);
  gpLbl(x + 8, y + 5, lab, lc, 2);
  gpLbl(x + w - 8, y + 7, unit, G_LBL, 1, TR_DATUM);
  gpvAdd(x + 36, y + 18, w - 44, h - 22, 2, 3, id, vc);
}
static void s6Enter() {
  sBg();
  gpvN = 0;
  sCard(4, 4, 312, 128, K_LIME, 8);
  tft.drawRoundRect(12, 11, 66, 21, 4, K_LIME);                  // ป้าย GPS
  tft.fillCircle(24, 19, 4, K_LIME); tft.fillTriangle(20, 21, 28, 21, 24, 29, K_LIME); tft.fillCircle(24, 19, 1, N_BG);
  gpLbl(36, 22, "GPS", K_LIME, 2, ML_DATUM);
  gpLbl(264, 14, "MAX", G_LBL, 2, TR_DATUM);
  gpvAdd(268, 11, 40, 20, 2, 1, GV_MAXSPD, G_LBL);
  gpvAdd(24, 34, 200, 70, 1, 4, GV_SPEED, C_TXT);
  gpLbl(304, 100, "km/h", C_TXT, 4, BR_DATUM);
  s6Bar.init(12, 108, 296, 16); s6Bar.seg = 5; s6Bar.c0 = rgb565(0, 120, 40); s6Bar.c1 = K_LIME;
  s6Card(4, 138, 154, 48, A_RPM, A_RPM, "RPM", "rpm", GV_RPM, C_TXT);
  s6Card(162, 138, 154, 48, A_AFR, A_AFR, "AFR", "A/F", GV_AFR, A_AFR);
  s6Card(4, 190, 154, 46, A_TPS, A_TPS, "TPS", "deg", GV_TPS, C_TXT);
  s6Card(162, 190, 154, 46, A_TEMP, A_TEMP, "ECT", "C", GV_TEMP, A_TEMP);
  gpvUpdate(true);
  s6Bar.set(0);
}
static void s6Update(uint32_t now) {
  gpShiftFlash(now);
  if (D.hasSpeed && D.speed > g_spdMax) g_spdMax = D.speed;
  float f = D.hasSpeed ? D.speed / 180.0f : 0;
  s6Bar.set(f);
  gpvUpdate();
}

// ============================================================
//  S7 : 6 ช่องใหญ่ + แถวจุดบอกระดับ
// ============================================================
constexpr int S7_DOTS = 10;
static int8_t s7Lit[6];
static const uint16_t S7_COL[6] = {A_TPS, A_BAT, A_AFR, A_TEMP, A_RPM, A_INJ};
static float s7Frac(int i) {
  float f;
  switch (i) {
    case 0:  f = tpsShown() / (TPS_TILE_USE_PCT ? 72.5f : 100.0f); break;
    case 1:  f = (sBatt - 10.0f) / 5.0f; break;
    case 2:  f = (sAfr - 10.0f) / 10.0f; break;
    case 3:  f = sEot / 130.0f; break;
    case 4:  f = sRpm / RPM_MAX; break;
    default: f = D.injMs / 10.0f; break;
  }
  return f < 0 ? 0 : (f > 1 ? 1 : f);
}
static void s7Dots(int i, int x, int y) {
  int n = (int)(s7Frac(i) * S7_DOTS + 0.5f);
  if (n == s7Lit[i]) return;
  s7Lit[i] = n;
  for (int k = 0; k < S7_DOTS; k++) tft.fillRect(x + k * 11, y, 8, 4, k < n ? S7_COL[i] : dimc(S7_COL[i], 3));
}
static void s7Enter() {
  sBg();
  gpvN = 0;
  static const char* L[6]    = {"TPS", "BAT", "AFR", "ECT", "RPM", "INJ"};
  static const char* U[6]    = {"deg", "V", "A/F", "C", "rpm", "ms"};
  static const uint8_t ID[6] = {GV_TPS, GV_BAT, GV_AFR, GV_TEMP, GV_RPM, GV_INJ};
  for (int i = 0; i < 6; i++) {
    int x = (i % 2) ? 162 : 4, y = 4 + (i / 2) * 78, w = 154, h = 76;
    sCard(x, y, w, h, S7_COL[i], 7);
    sGrad(x + 3, y + 3, w - 56, 18, lerpc(N_BG, S7_COL[i], 0.62f), lerpc(N_BG, S7_COL[i], 0.10f));   // แถบหัวไล่สีน้ำเงิน
    gpLbl(x + 9, y + 4, L[i], C_TXT, 2);
    sSolid(x + w - 50, y + 3, 47, 18, rgb565(5, 12, 30));
    gpLbl(x + w - 8, y + 12, U[i], G_LBL, 1, MR_DATUM);
    gpvAdd(x + 6, y + 24, w - 14, 40, 2, 4, ID[i], ID[i] == GV_AFR ? A_AFR : C_TXT);
    s7Lit[i] = -1;
  }
  gpvUpdate(true);
  for (int i = 0; i < 6; i++) s7Dots(i, (i % 2 ? 162 : 4) + 9, 4 + (i / 2) * 78 + 67);
}
static void s7Update(uint32_t now) {
  gpShiftFlash(now);
  gpvUpdate();
  for (int i = 0; i < 6; i++) s7Dots(i, (i % 2 ? 162 : 4) + 9, 4 + (i / 2) * 78 + 67);
}

// ============================================================
//  S8 : รอบแบบสนาม (พื้นรอยเขียว)  — ช่องซ้ายล่างเป็น AFR (แทน SPEED ของต้นฉบับ)
// ============================================================
struct GpRamp {                                                   // แถบรอบลาดขึ้นทางขวา
  int x = 0, y0 = 0, y1 = 0, w = 0, h = 0, px = -1;
  void init(int x_, int y0_, int y1_, int w_, int h_) { x = x_; y0 = y0_; y1 = y1_; w = w_; h = h_; px = -1; }
  int top(int i) const { return y0 + (y1 - y0) * i / (w - 1); }
  void set(float f) {
    if (f < 0) f = 0; if (f > 1) f = 1;
    int nx = (int)(f * w + 0.5f);
    int a = px < 0 ? 0 : min(px, nx), b = px < 0 ? w : max(px, nx);
    for (int i = a; i < b; i++) {
      const bool red = ((float)i / (float)w * RPM_MAX >= RPM_WARN);
      uint16_t c = i < nx ? (red ? rgb565(252, 24, 40) : lerpc(rgb565(0, 90, 255), rgb565(70, 205, 255), (float)i / (float)(w - 1)))
                          : (red ? rgb565(80, 10, 18) : rgb565(5, 18, 30));
      if (i % 5 == 4) c = N_BG;
      tft.drawFastVLine(x + i, top(i), h, c);
    }
    px = nx;
  }
};
static GpRamp s8Ramp;
static void s8Enter() {
  sBg();
  gpvN = 0;
  sCard(8, 5, 304, 28, S_MAGB, 6);                                 // แถบ BAT
  sSolid(10, 7, 84, 24, S_MAGB);
  tft.fillTriangle(94, 7, 94, 30, 104, 30, S_MAGB);
  gpLbl(20, 19, "BAT", C_TXT, 2, ML_DATUM);
  for (int k = 0; k < 6; k++) tft.fillRect(120 + k * 9, 17, 6, 3, K_CYAN);
  gpvAdd(214, 8, 70, 22, 2, 2, GV_BAT, K_CYAN);
  gpLbl(306, 24, "V", C_TXT, 2, BR_DATUM);
  sCard(8, 38, 304, 72, A_RPM, 8);
  gpLbl(16, 46, "RPM", A_RPM, 2);
  gpLbl(16, 64, "x1000", G_LBL, 1);
  gpvAdd(62, 40, 176, 68, 1, 4, GV_RPM, C_TXT);
  gpLbl(250, 44, "ECT", A_TEMP, 2);
  gpvAdd(246, 60, 52, 36, 2, 3, GV_TEMP, A_TEMP);
  gpLbl(304, 88, "C", A_TEMP, 2, TR_DATUM);
  s8Ramp.init(12, 150, 124, 296, 14);
  tft.drawLine(12, 150 - 4, 307, 124 - 4, S_MAGB);                 // เส้นม่วงบนแถบ
  const int kmax = (int)(RPM_MAX / 1000.0f + 0.5f);
  char nb[4];
  for (int k = 0; k <= kmax; k += 2) {                              // ตัวเลขสเกลเหลืองใต้แถบ
    int xi = (int)((float)(s8Ramp.w - 1) * k / kmax);
    snprintf(nb, sizeof nb, "%d", k);
    gpLbl(s8Ramp.x + xi, s8Ramp.top(xi) + s8Ramp.h + 3, nb, (k * 1000.0f >= RPM_WARN) ? K_RED : K_YEL, 2, k == 0 ? TL_DATUM : (k == kmax ? TR_DATUM : TC_DATUM));
  }
  sCard(8, 182, 170, 54, S_MAGB, 8);                                // AFR (แทน SPEED)
  gpLbl(16, 187, "AFR", S_MAGB, 2);
  gpLbl(170, 187, "A/F", G_LBL, 1, TR_DATUM);
  gpvAdd(58, 198, 110, 34, 2, 4, GV_AFR, A_AFR);
  sCard(184, 182, 128, 54, A_TPS, 8);
  gpLbl(192, 187, "TPS", A_TPS, 2);
  gpLbl(304, 189, "deg", G_LBL, 1, TR_DATUM);
  gpvAdd(226, 198, 78, 34, 2, 3, GV_TPS, C_TXT);
  gpvUpdate(true);
  s8Ramp.set(gpRpmFrac());
}
static void s8Update(uint32_t now) { gpShiftFlash(now); s8Ramp.set(gpRpmFrac()); gpvUpdate(); }
