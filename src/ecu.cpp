#include "ecu.h"
#include "config.h"
#include "ecu_db.h"
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <math.h>

// ============================================================
//  Honda PGM-FI K-Line  (10400 8N1, Big-Endian)
//  ทุกคำสั่ง TX สร้างด้วย checksum = (0x100 - sum) & 0xFF
//  ซึ่งตรงกับค่าในเอกสาร (เช่น 72 05 71 17 01)
// ============================================================

static SemaphoreHandle_t g_mtx = nullptr;
static EcuData g_data;
static DtcInfo g_dtc;

static volatile EcuState g_state = ECU_OFF;
static volatile bool g_enabled = true;
static volatile bool g_reconnect = false;
static volatile bool g_cmdDtc = false, g_cmdClear = false, g_cmdReset = false;
static volatile CmdResult g_dtcSt = CMD_NONE, g_clrSt = CMD_NONE, g_rstSt = CMD_NONE;
static volatile uint8_t g_profile = VEH_AUTO;      // เปิดสวิตช์กุญแจแล้วอ่านเป็นรุ่นออโต้ทันที (ค่าที่เลือกไว้ถูกโหลดจาก flash ใน uiBegin)
static volatile float g_rate = 0;
static volatile uint32_t g_err = 0;

// ---------------- ตาราง ----------------
struct DtcDesc { uint16_t v; const char* d; };
static const DtcDesc DTC_TABLE[] = {
  {257, "MAP LOW"},        {258, "MAP HIGH"},
  {1793, "ECT LOW"},       {1794, "ECT HIGH"},
  {2049, "TPS LOW"},       {2050, "TPS HIGH"},
  {2305, "IAT LOW"},       {2306, "IAT HIGH"},
  {2817, "SPEED SENSOR"},  {3073, "INJECTOR #1"},
  {7425, "IACV"},          {8450, "EPROM"},
  {13825, "BANK ANGLE LOW"}, {14593, "OVER HEATING"},
};

// ชื่อตามรหัสหลัก (ไบต์สูงของ DTC เช่น 21-1 -> 21) ใช้เมื่อไม่พบรหัสเต็มในตารางด้านบน
struct DtcMajor { uint8_t m; const char* d; };
static const DtcMajor DTC_MAJOR[] = {
  {1, "MAP SENSOR"},   {2, "MAP PERFORMANCE"}, {6, "BARO SENSOR"},  {7, "ECT SENSOR"},
  {8, "TPS SENSOR"},   {9, "IAT SENSOR"},      {11, "SPEED SENSOR"}, {12, "INJECTOR #1"},
  {18, "CMP SIGNAL"},  {19, "CKP SIGNAL"},     {21, "O2 SENSOR"},   {23, "O2 HEATER"},
  {29, "IACV"},        {33, "ECM EEPROM"},     {54, "BANK ANGLE"},  {86, "SERIAL COMM"},
  {91, "IGN COIL #1"},
};

void dtcFormat(uint16_t v, char* codeOut, const char** descOut) {
  snprintf(codeOut, 8, "%u-%u", (unsigned)(v >> 8), (unsigned)(v & 0xFF));
  *descOut = "UNKNOWN (see manual)";
  for (size_t i = 0; i < sizeof(DTC_TABLE) / sizeof(DTC_TABLE[0]); i++)
    if (DTC_TABLE[i].v == v) { *descOut = DTC_TABLE[i].d; return; }
  for (size_t i = 0; i < sizeof(DTC_MAJOR) / sizeof(DTC_MAJOR[0]); i++)
    if (DTC_MAJOR[i].m == (v >> 8)) { *descOut = DTC_MAJOR[i].d; return; }
}

void ecuIdHex(const EcuData& d, char* buf, size_t n) {
  if (!d.hasId || d.ecuIdLen == 0) { snprintf(buf, n, "--"); return; }
  size_t k = 0;
  for (uint8_t i = 0; i < d.ecuIdLen && i < 5 && k + 3 <= n; i++) k += snprintf(buf + k, n - k, "%02X", d.ecuId[i]);
}

bool ecuIdLookup(const EcuData& d, const char** model, const char** part, bool* approx) {
  if (!d.hasId || d.ecuIdLen < 3) return false;
  const uint8_t full = d.ecuIdLen > 5 ? 5 : d.ecuIdLen;
  const EcuDbEntry* near = nullptr;
  for (size_t i = 0; i < ECU_DB_N; i++) {
    if (memcmp(ECU_DB[i].id, d.ecuId, 3) != 0) continue;              // ต้นรหัส 3 ไบต์ต้องตรงก่อน
    if (memcmp(ECU_DB[i].id, d.ecuId, full) == 0) {                   // ตรงทุกไบต์ที่อ่านได้
      *model = ECU_DB[i].model; *part = ECU_DB[i].part; *approx = (full < 5); return true;
    }
    if (!near) near = &ECU_DB[i];
  }
  if (near) { *model = near->model; *part = near->part; *approx = true; return true; }
  return false;
}

void ecuIdShort(const EcuData& d, char* buf, size_t n) {
  const char* m; const char* p; bool ap;
  if (ecuIdLookup(d, &m, &p, &ap) && p[0]) {
    if (strlen(p) > 6 && p[5] == '-' && isdigit((unsigned char)p[0])) p += 6;     // ตัด "38770-" / "30400-" ข้างหน้า
    size_t k = 0;
    if (ap && k + 1 < n) buf[k++] = '~';
    for (; *p && *p != ' ' && *p != '/' && k + 1 < n; p++) buf[k++] = *p;
    buf[k] = 0;
    return;
  }
  ecuIdHex(d, buf, n);
}

// Lookup AF จากแรงดัน 0-1 V (interpolate เชิงเส้น)
static float afrFromVolts(float v) {
  float afr = 14.70f;
  if (v <= 0.14f) afr = 19.00f - ((v / 0.15f) * 1.50f);
  else if (v <= 0.34f) afr = 17.50f - (((v - 0.15f) / 0.19f) * 1.70f);
  else if (v <= 0.59f) afr = 15.80f - (((v - 0.34f) / 0.25f) * 1.05f);
  else if (v <= 0.71f) afr = 14.75f - (((v - 0.59f) / 0.12f) * 0.25f);
  else if (v <= 0.84f) afr = 14.50f - (((v - 0.71f) / 0.13f) * 0.70f);
  else if (v <= 0.95f) afr = 13.80f - (((v - 0.84f) / 0.11f) * 0.80f);
  else if (v <= 1.09f) afr = 13.00f - (((v - 0.95f) / 0.14f) * 0.80f);
  else if (v <= 1.23f) afr = 12.20f - (((v - 1.09f) / 0.14f) * 1.20f);
  else afr = 11.00f - (((v - 1.23f) / 0.27f) * 1.00f);
  return constrain(afr, 10.00f, 20.00f);
}

// ตาราง CTS (จาก Giorno.xml, id "L01"): ไบต์ ADC อุณหภูมิ (0x08) ทุก 16 -> องศา C (interpolate เชิงเส้น)
static float ctsFromRaw(uint8_t x) {
  static const float C[16] = {125.0f, 125.0f, 125.0f, 78.6f, 59.2f, 47.5f, 37.9f, 29.5f,
                              22.0f, 14.0f, 6.2f, -1.8f, -11.8f, -28.7f, -55.0f, -55.0f};
  int i = x >> 4;
  if (i >= 15) return C[15];
  float t = (x - i * 16) / 16.0f;
  return C[i] + t * (C[i + 1] - C[i]);
}

// ตาราง MMODE: 91->4, 96->3, 102->2, 128->1, 135->0 (เลือกค่าที่ใกล้ที่สุด)
static uint8_t modeFromByte(uint8_t x) {
  static const uint8_t K[] = {91, 96, 102, 128, 135};
  static const uint8_t M[] = {4, 3, 2, 1, 0};
  int best = 0, bd = 999;
  for (int i = 0; i < 5; i++) {
    int d = abs((int)x - (int)K[i]);
    if (d < bd) { bd = d; best = i; }
  }
  return M[best];
}

// ---------------- K-Line low level ----------------
static inline uint8_t cks(const uint8_t* d, uint8_t n) {
  uint8_t s = 0;
  for (uint8_t i = 0; i < n; i++) s += d[i];
  return (uint8_t)(0x100 - s);
}

static void mkReq(uint8_t* tx, uint8_t type, uint8_t tbl) {  // 72 05 <type> <tbl> <ck>
  tx[0] = 0x72; tx[1] = 0x05; tx[2] = type; tx[3] = tbl; tx[4] = cks(tx, 4);
}

static void kDrain() { while (Serial2.available()) Serial2.read(); }

static void kBegin() {
  Serial2.setRxBufferSize(256);
  Serial2.begin(K_BAUD, SERIAL_8N1, PIN_K_RX, PIN_K_TX);
}

// ส่ง tx แล้วรับ (echo + reply) ใส่ rx; expectTotal = จำนวนไบต์รวมที่คาดหวัง (0 = ความยาวไม่แน่นอน)
// คืนจำนวนไบต์รวม (รวม echo) หรือ -1 ถ้า echo ผิด
static int kTxRx(const uint8_t* tx, uint8_t txLen, uint8_t* rx, uint8_t rxMax, int expectTotal, uint32_t timeoutMs) {
  kDrain();
  Serial2.write(tx, txLen);
  Serial2.flush();
  int n = 0;
#if !K_HAS_ECHO
  memcpy(rx, tx, txLen);
  n = txLen;
#endif
  uint32_t t0 = millis(), tLast = t0;
  for (;;) {
    while (Serial2.available() && n < rxMax) { rx[n++] = (uint8_t)Serial2.read(); tLast = millis(); }
    if (expectTotal > 0 && n >= expectTotal) break;
    if (n >= rxMax) break;
    uint32_t now = millis();
    if (now - t0 > timeoutMs) break;
    if (expectTotal == 0 && n > txLen && now - tLast > 40) break;
    delay(1);
  }
#if K_HAS_ECHO
  if (n >= txLen && memcmp(rx, tx, txLen) != 0) return -1;
#endif
  return n;
}

static bool replyChecksumOk(const uint8_t* rx, int n, uint8_t txLen) {
#if K_STRICT_CHECKSUM
  uint8_t s = 0;
  for (int i = txLen; i < n; i++) s += rx[i];
  return s == 0;
#else
  (void)rx; (void)n; (void)txLen;
  return true;
#endif
}

static void kInit() {
  kDrain();
  for (int i = 0; i < 90; i++) Serial2.write((uint8_t)0x00);   // 1) 0x00 x90
  Serial2.flush();
  delay(160);                                                    // 2) silence 160 ms
  kDrain();
  const uint8_t a[] = {0x81, 0x12, 0xF1, 0x81};                  // 3)
  Serial2.write(a, sizeof a); Serial2.flush(); delay(160); kDrain();
  const uint8_t b[] = {0xFE, 0x04, 0x72, 0x8C};                  // 4)
  Serial2.write(b, sizeof b); Serial2.flush(); delay(160); kDrain();
}

static void kDisconnect() {
  const uint8_t d[] = {0x72, 0x05, 0x00, 0xF1, 0x98};
  Serial2.write(d, sizeof d); Serial2.flush(); delay(50); kDrain();
}

// ---------------- อ่านตาราง ----------------
static inline uint16_t be16(const uint8_t* p) { return ((uint16_t)p[0] << 8) | p[1]; }

static bool poll17(EcuData& d) {                 // TX 72 05 71 17 01 | RX 29
  uint8_t tx[5], rx[48]; mkReq(tx, 0x71, 0x17);
  int n = kTxRx(tx, 5, rx, sizeof rx, 29, K_REPLY_TIMEOUT_MS);
  if (n < 29 || !replyChecksumOk(rx, n, 5)) return false;
  d.rpm     = be16(&rx[9]);
  if (d.rpm > d.peakRpm) d.peakRpm = d.rpm;
  d.tpsV    = rx[11] / 255.0f * 5.0f;
  d.tpsPct  = rx[12] * 0.5f;
  d.tpsRaw  = (uint16_t)(rx[12] * 5);
  d.tps100  = constrain(rx[12] * 5.0f * 0.0969f, 0.0f, 100.0f);
  d.eotV    = rx[13] / 255.0f * 5.0f;
  switch (g_profile) {                                          // ECT ต่างกันตามรุ่นรถ
    case VEH_AUTO:     d.eotC = rx[13] * 0.5f; break;           // ออโต้ Giorno: ไบต์ 0x08 x 0.5
    case VEH_AUTO_CTS: d.eotC = ctsFromRaw(rx[13]); break;      // ออโต้ (ทางเลือก): ตาราง CTS
    default:           d.eotC = (float)((int)rx[14] - 40); break; // เกียร์: ไบต์ 0x09 - 40
  }
  d.batt    = rx[19] * 0.1f;
  d.injMs   = be16(&rx[20]) * 0.003921f;
  d.injDuty = d.injMs * d.rpm * 0.00083333f;
  d.spark   = ((int)rx[22] - 128) * 0.5f;
  d.ltft    = rx[23] / 128.255f;
  d.mode    = modeFromByte(rx[23]);
  return true;
}

static bool poll20(EcuData& d) {                 // TX 72 05 71 20 F8 | RX 13
  uint8_t tx[5], rx[32]; mkReq(tx, 0x71, 0x20);
  int n = kTxRx(tx, 5, rx, sizeof rx, 13, K_REPLY_TIMEOUT_MS);
  if (n < 13 || !replyChecksumOk(rx, n, 5)) return false;
  d.o2V  = (rx[9] / 753.75f) * 14.7f;
  d.afr  = afrFromVolts(d.o2V);
  d.stft = rx[10] / 128.255f;
  return true;
}

static bool pollD1(EcuData& d) {                 // TX 72 05 71 D1 47 | RX 16
  uint8_t tx[5], rx[32]; mkReq(tx, 0x71, 0xD1);
  int n = kTxRx(tx, 5, rx, sizeof rx, 16, K_REPLY_TIMEOUT_MS);
  if (n < 16 || !replyChecksumOk(rx, n, 5)) return false;
  d.neutral = (rx[9] & 0x01) != 0;
  d.scsOn   = (rx[9] & 0x04) == 0;
  d.pump    = (rx[13] & 0x01) != 0;
  return true;
}

// อ่านรหัส ECU : TX 72 05 71 00 18 | RX = echo 5 + ตอบ [02 len 71 00 <ID...> ck]  (len = 9 -> ID 4 ไบต์, 10 -> ID 5 ไบต์)
// ไม่ล็อกความยาวตายตัวอีกแล้ว (เดิมรอครบ 14 ไบต์พอดี ถ้าความยาวเพี้ยนไปก็ไม่ได้ค่าเลย) และ checksum ไม่ผ่านก็ยังรับ
static bool readId(EcuData& d) {
  uint8_t tx[5], rx[40]; mkReq(tx, 0x71, 0x00);
  int n = kTxRx(tx, 5, rx, sizeof rx, 0, K_REPLY_TIMEOUT_MS);
  if (n < 5 + 8) return false;                       // อย่างน้อย 02 len 71 00 + ID 3 ไบต์ + ck
  const uint8_t* r = &rx[5];
  const int rn = n - 5;
  int idLen = (int)r[1] - 5;                         // len รวมหัว/ท้าย: 2 + 2 + ID + 1
  if (idLen < 3 || idLen > 5 || idLen + 5 > rn) idLen = rn - 5 >= 5 ? 5 : rn - 5;   // len เพี้ยน -> ใช้เท่าที่ได้จริง
  if (idLen < 3) return false;
  const uint8_t* id = &r[4];
  bool allZero = true;
  for (int i = 0; i < idLen; i++) if (id[i]) allZero = false;
  if (allZero) return false;                         // ไม่ใช่รหัสจริง (ECU ยังไม่พร้อม)
  memset(d.ecuId, 0, sizeof d.ecuId);
  memcpy(d.ecuId, id, idLen);
  d.ecuIdLen = (uint8_t)idLen;
  d.partCode = ((uint32_t)id[0] << 16) | ((uint32_t)id[1] << 8) | id[2];
  d.hasId = true;
  return true;
}

// จำนวนครั้งที่แฟลช : TX 7D 06 01 01 03 78 | RX = echo 6 + ตอบ [0D len 01 01 03 ?? <จำนวน> ?? ck] -> จำนวน = ไบต์รวมที่ 12 (0x0C)
static bool readFlash(EcuData& d) {
  const uint8_t tx[6] = {0x7D, 0x06, 0x01, 0x01, 0x03, 0x78};
  uint8_t rx[40];
  int n = kTxRx(tx, 6, rx, sizeof rx, 0, K_REPLY_TIMEOUT_MS);
  if (n < 6 + 7) return false;                       // ต้องมีถึงไบต์ที่ 12 อย่างน้อย
  if (rx[6] != 0x0D && rx[6] != 0x02) return false;  // หัวคำตอบไม่ใช่ของคำสั่งนี้
  d.flashCount = rx[0x0C];
  d.hasFlash = true;
  return true;
}

// สถานะ Recovery/บูตของกล่อง (คำสั่ง 7D 06 01 01 00 7B) : ไบต์ตอบกลับที่ 3 และ 4 = 0x20 0x20 -> ปกติ
static bool readRecovery(EcuData& d) {
  const uint8_t tx[6] = {0x7D, 0x06, 0x01, 0x01, 0x00, 0x7B};
  uint8_t rx[48];
  int n = kTxRx(tx, 6, rx, sizeof rx, 0, K_REPLY_TIMEOUT_MS);
  if (n < 6 + 10) return false;
  const uint8_t* r = &rx[6];                      // ข้าม echo
  if (r[0] != 0x0D) return false;
  d.recovery = (r[3] == 0x20 && r[4] == 0x20) ? 1 : 2;
  return true;
}

// DTC: ชุดที่ 1-6 เปลี่ยนไบต์ที่ 4 ของคำสั่ง
static bool readDtcSet(uint8_t type, uint8_t set, uint16_t out[3]) {
  uint8_t tx[5], rx[48]; mkReq(tx, type, set);
  for (int t = 0; t < 3; t++) {                  // ลองซ้ำ 3 ครั้งต่อชุด
    int n = kTxRx(tx, 5, rx, sizeof rx, 0, K_REPLY_TIMEOUT_MS);
    if (n >= 16) {
      out[0] = be16(&rx[0x0A]);
      out[1] = be16(&rx[0x0C]);
      out[2] = be16(&rx[0x0E]);
      return true;
    }
    delay(30);
  }
  return false;
}

static bool readDtcList(uint8_t type, DtcList& L) {
  L.count = 0;
  bool any = false;
  for (uint8_t set = 1; set <= 6; set++) {
    uint16_t c[3];
    if (!readDtcSet(type, set, c)) continue;
    any = true;
    for (int i = 0; i < 3; i++) {
      if (c[i] == 0) continue;
      bool dup = false;
      for (uint8_t k = 0; k < L.count; k++) if (L.code[k] == c[i]) dup = true;
      if (!dup && L.count < 18) L.code[L.count++] = c[i];
    }
    delay(10);
  }
  return any;
}

static bool cmdSimple(uint8_t tbl) {             // 72 05 60 <tbl> ck  -> เช็กไบต์ 0x08 == 1
  uint8_t tx[5], rx[32]; mkReq(tx, 0x60, tbl);
  int n = kTxRx(tx, 5, rx, sizeof rx, 0, K_REPLY_TIMEOUT_MS);
  return n > 8 && rx[8] == 1;
}

// ---------------- Task ----------------
static uint32_t g_seq = 0;
static void publish(const EcuData& d) {
  xSemaphoreTake(g_mtx, portMAX_DELAY);
  g_data = d;
  g_data.seq = ++g_seq;
  xSemaphoreGive(g_mtx);
}

static void handleCommands(bool online) {
  if (g_cmdDtc) {
    g_cmdDtc = false;
    DtcInfo di; di.valid = false;
    bool ok;
    if (online) {
      ok = readDtcList(0x74, di.cur);
      bool ok2 = readDtcList(0x73, di.hist);
      ok = ok || ok2;
      if (!ok) {                             // อ่านไม่ได้ -> เริ่มเซสชัน K-Line ใหม่เอง (แทนการปิด/เปิดสวิตช์) แล้วลองอีกรอบ
        kInit();
        uint8_t tx[5], rx[48]; mkReq(tx, 0x71, 0x17);
        for (int i = 0; i < 3; i++) if (kTxRx(tx, 5, rx, sizeof rx, 29, K_REPLY_TIMEOUT_MS) >= 29) break;
        ok = readDtcList(0x74, di.cur);
        ok2 = readDtcList(0x73, di.hist);
        ok = ok || ok2;
      }
      di.valid = ok;
    } else ok = false;
    if (ok) { xSemaphoreTake(g_mtx, portMAX_DELAY); g_dtc = di; xSemaphoreGive(g_mtx); }
    g_dtcSt = ok ? CMD_OK : CMD_FAIL;
  }
  if (g_cmdClear) {
    g_cmdClear = false;
    bool ok;
    ok = online && cmdSimple(0x01);
    g_clrSt = ok ? CMD_OK : CMD_FAIL;
    if (ok) g_cmdDtc = true;       // อ่านโค้ดใหม่หลังลบ
  }
  if (g_cmdReset) {
    g_cmdReset = false;
    bool ok = online && cmdSimple(0x03);
    g_rstSt = ok ? CMD_OK : CMD_FAIL;
  }
}

static void ecuTask(void*) {
  kBegin();
  EcuData local;
  bool connected = false;
  uint8_t fails = 0, slow = 0;
  uint32_t nextTry = 0, rateT = millis();
  uint16_t cycles = 0;
  uint32_t nextIdTry = 0; uint8_t idTries = 0;     // ลองอ่านรหัส ECU / จำนวนแฟลช ซ้ำจนกว่าจะได้

  for (;;) {
    if (!g_enabled) {
      if (connected) { kDisconnect(); connected = false; }
      g_state = ECU_OFF;
      local = EcuData(); publish(local);
      handleCommands(false);
      vTaskDelay(pdMS_TO_TICKS(100));
      continue;
    }
    if (g_reconnect) {
      g_reconnect = false;
      if (connected) kDisconnect();
      connected = false; nextTry = 0;
    }

    if (!connected) {
      g_state = ECU_CONNECTING;
      handleCommands(false);
      if (millis() < nextTry) { vTaskDelay(pdMS_TO_TICKS(50)); continue; }
      local.peakRpm = 0; local.recovery = 0;            // เริ่มนับรอบสูงสุด/สถานะ Recovery ใหม่ทุกครั้งที่ต่อ
      local.hasId = false; local.hasFlash = false; local.idGaveUp = false;      // อ่านรหัส ECU/จำนวนแฟลชใหม่ทุกครั้งที่ต่อ (กันค่าค้างจากกล่องเดิม)
      kInit();
      bool ok = false;
      for (int i = 0; i < 3 && !ok; i++) ok = poll17(local);
      if (ok) {
        connected = true; fails = 0; g_state = ECU_ONLINE;
        poll20(local); pollD1(local);
        for (int i = 0; i < 3 && !local.hasId; i++)    { if (i) delay(40); readId(local); }
        delay(20);
        for (int i = 0; i < 3 && !local.hasFlash; i++) { if (i) delay(40); readFlash(local); }
        readRecovery(local);
        idTries = 0; nextIdTry = millis() + 1500;
        publish(local);
        g_cmdDtc = true; g_dtcSt = CMD_PENDING;          // อ่าน DTC อัตโนมัติหลังต่อติด
      } else {
        g_err++;
        local = EcuData(); publish(local);
        nextTry = millis() + 1500;
      }
      continue;
    }

    handleCommands(true);

    // รหัส ECU / จำนวนแฟลช ยังไม่ได้ -> ลองใหม่ทุก 1.5 วิ (10 ครั้งแรก) แล้วทุก 5 วิ จนครบ 20 ครั้ง (~65 วิ) แล้วเลิกลอง ; ได้ครบแล้วเลิกลอง
    if ((!local.hasId || !local.hasFlash) && !local.idGaveUp && millis() >= nextIdTry) {
      if (!local.hasId) readId(local);
      if (!local.hasFlash) { delay(20); readFlash(local); }
      if (idTries < 255) idTries++;
      nextIdTry = millis() + (idTries < 10 ? 1500 : 5000);
      if ((!local.hasId || !local.hasFlash) && idTries >= 20) local.idGaveUp = true;   // ~65 วิ ยังไม่ได้ -> เลิกลอง (กันกระตุกข้อมูลสดทุกรอบ)
    }

    bool ok1 = poll17(local);
    bool ok2 = poll20(local);
    bool ok3 = true;
    if (++slow >= 5) { slow = 0; ok3 = pollD1(local); }

    if (ok1 || ok2) {
      fails = 0;
      publish(local);
      cycles++;
    } else {
      g_err++;
      if (++fails >= 6) {
        connected = false; nextTry = millis() + 1000;
        local = EcuData(); publish(local);
        continue;
      }
    }
    (void)ok3;

    uint32_t now = millis();
    if (now - rateT >= 1000) {
      g_rate = cycles * 1000.0f / (now - rateT);
      cycles = 0; rateT = now;
    }
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

// ---------------- API ----------------
void ecuBegin() {
  g_mtx = xSemaphoreCreateMutex();
  xTaskCreatePinnedToCore(ecuTask, "ecu", 6144, nullptr, 2, nullptr, 0);
}
void ecuGet(EcuData& out) {
  if (!g_mtx) return;
  xSemaphoreTake(g_mtx, portMAX_DELAY); out = g_data; xSemaphoreGive(g_mtx);
}
void ecuGetDtc(DtcInfo& out) {
  if (!g_mtx) return;
  xSemaphoreTake(g_mtx, portMAX_DELAY); out = g_dtc; xSemaphoreGive(g_mtx);
}
EcuState ecuState() { return g_state; }
void ecuSetEnabled(bool en) { g_enabled = en; }
bool ecuEnabled() { return g_enabled; }
void ecuSetProfile(uint8_t p) { g_profile = p < VEH_COUNT ? p : VEH_AUTO; }
uint8_t ecuProfile() { return g_profile; }
void ecuReconnect() { g_reconnect = true; }
void ecuReadDtc()  { g_dtcSt = CMD_PENDING; g_cmdDtc = true; }
void ecuClearDtc() { g_clrSt = CMD_PENDING; g_cmdClear = true; }
void ecuResetEcu() { g_rstSt = CMD_PENDING; g_cmdReset = true; }
CmdResult ecuDtcStatus()   { return g_dtcSt; }
CmdResult ecuClearStatus() { return g_clrSt; }
CmdResult ecuResetStatus() { return g_rstSt; }
float ecuRateHz() { return g_rate; }
uint32_t ecuErrors() { return g_err; }
