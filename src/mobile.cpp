#include "mobile.h"
#include "ui.h"
#include "ecu.h"
#include "map.h"
#include "config.h"
#include "web_index.h"
#include <WiFi.h>
#include <WebServer.h>
#include <WebSocketsServer.h>
#include <Preferences.h>
#include <stdarg.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>

// ---------------- สถานะที่ใช้ร่วมกัน ----------------
static volatile int      g_clients = 0;       // จำนวนมือถือที่ต่ออยู่
static volatile bool     g_enabled = true;    // เปิด Wi-Fi ไว้ไหม (จำใน flash)
static volatile float    g_kmh = 0;           // ความเร็ว GPS ล่าสุดจากมือถือ
static volatile uint32_t g_kmhT = 0;          // เวลาที่รับ (0 = ไม่มีสัญญาณ GPS)

enum EvType : uint8_t { EV_SET, EV_CMD };
struct Ev { uint8_t t; int16_t a, b; };
static QueueHandle_t g_evq = nullptr;         // มือถือ (task เครือข่าย) -> UI (loop)

static WebServer        g_http(80);
static WebSocketsServer g_ws(81);
static Preferences      g_pref;
static bool             g_netUp = false;

// คีย์ตั้งค่าที่มือถือสั่งได้ (ลำดับต้องตรงกับที่ uiRemoteSet รู้จัก)
static const char* const KEYS[] = {"bri", "lang", "veh", "ecu", "tOn", "tC", "sOn", "sR", "rec", "spd", "mc", "ms"};
constexpr int NKEYS = sizeof(KEYS) / sizeof(KEYS[0]);

// ---------------- API ----------------
int  mobileClients() { return g_clients; }
bool mobileEnabled() { return g_enabled; }
void mobileSetEnabled(bool on) {
  g_enabled = on;
  g_pref.putBool("on", on);
}
bool mobileSpeed(float& kmh) {
  uint32_t t = g_kmhT;
  if (!t || (int32_t)(millis() - t) > 3000) return false;
  kmh = g_kmh;
  return true;
}

static void postEv(uint8_t t, int a = 0, int b = 0) {
  if (!g_evq) return;
  Ev e = {t, (int16_t)a, (int16_t)b};
  xQueueSend(g_evq, &e, 0);
}

// ---------------- ตัวช่วยประกอบ JSON ----------------
static char g_tx[10240];                       // บัฟเฟอร์ส่งออก (ใช้เฉพาะใน task เครือข่าย)
struct Out {
  char* b; size_t cap, n;
  Out(char* buf, size_t c) : b(buf), cap(c), n(0) { b[0] = 0; }
  void f(const char* fmt, ...) {
    if (n + 1 >= cap) return;
    va_list ap; va_start(ap, fmt);
    int w = vsnprintf(b + n, cap - n, fmt, ap);
    va_end(ap);
    if (w < 0) return;
    n += ((size_t)w < cap - n) ? (size_t)w : (cap - n - 1);
  }
};

static int ecuStateCode() {
  switch (ecuState()) { case ECU_ONLINE: return 2; case ECU_CONNECTING: return 1; default: return 0; }
}

// ค่าสดจาก ECU (ส่งถี่)
static size_t buildLive(char* buf, size_t cap) {
  EcuData d; ecuGet(d);
  UiInfo u; uiGetInfo(u);
  Out o(buf, cap);
  o.f("{\"t\":\"d\",\"s\":%d,\"rpm\":%u,\"tps\":%.1f,\"tv\":%.2f,\"eot\":%.1f,\"bat\":%.1f,\"inj\":%.2f,\"duty\":%.1f,"
      "\"spk\":%.1f,\"lt\":%.3f,\"st\":%.3f,\"md\":%u,\"o2\":%.2f,\"af\":%.1f,\"nt\":%d,\"scs\":%d,\"pmp\":%d,"
      "\"bn\":%d,\"ta\":%d,\"sa\":%d",
      ecuStateCode(), (unsigned)d.rpm, d.tpsPct, d.tpsV, d.eotC, d.batt, d.injMs, d.injDuty,
      d.spark, d.ltft, d.stft, (unsigned)d.mode, d.o2V, d.afr, d.neutral ? 1 : 0, d.scsOn ? 1 : 0, d.pump ? 1 : 0,
      u.bounce ? 1 : 0, u.tempAct ? 1 : 0, u.shiftAct ? 1 : 0);
  if (d.hasIat)   o.f(",\"iat\":%.1f", d.iatC);
  if (d.hasMap)   o.f(",\"map\":%.1f", d.mapKpa);
  if (d.hasSpeed) o.f(",\"spd\":%.0f", d.speed);
  o.f("}");
  return o.n;
}

// สถานะ/ค่าตั้งของเกจ (ส่งทุก 1 วินาที)
static size_t buildStatus(char* buf, size_t cap) {
  EcuData d; ecuGet(d);
  UiInfo u; uiGetInfo(u);
  char id[16]; ecuIdHex(d, id, sizeof id);
  char mdl[72] = ""; { const char* m; const char* p; bool ap; if (ecuIdLookup(d, &m, &p, &ap)) snprintf(mdl, sizeof mdl, "%s%s / %s", ap ? "~" : "", m, p); }
  Out o(buf, cap);
  o.f("{\"t\":\"s\",\"rate\":%.1f,\"err\":%lu,\"id\":\"%s\",\"mdl\":\"%s\",\"fl\":%d,\"veh\":%u,\"lang\":%u,\"bri\":%u,"
      "\"tOn\":%d,\"tC\":%u,\"sOn\":%d,\"sR\":%u,\"rec\":%d,\"cells\":%lu,\"pts\":%lu,\"spd\":%u,"
      "\"ecuOn\":%d,\"heap\":%lu,\"up\":%lu,\"cl\":%d,\"ssid\":\"%s\"}",
      ecuRateHz(), (unsigned long)ecuErrors(), d.hasId ? id : "--", mdl, d.hasFlash ? (int)d.flashCount : -1,
      (unsigned)ecuProfile(), (unsigned)u.lang, (unsigned)u.bri,
      u.tempOn ? 1 : 0, (unsigned)u.tempC, u.shiftOn ? 1 : 0, (unsigned)u.shiftRpm, u.rec ? 1 : 0,
      (unsigned long)mapCells(), (unsigned long)mapPoints(), (unsigned)u.spdSrc,
      ecuEnabled() ? 1 : 0, (unsigned long)ESP.getFreeHeap(), (unsigned long)(millis() / 1000),
      (int)g_clients, MOBILE_SSID);
  return o.n;
}

// รหัสความผิดปกติ (ตอบ "Q d")
static void dtcArr(Out& o, const DtcList& L) {
  o.f("[");
  for (uint8_t i = 0; i < L.count; i++) {
    char code[8]; const char* desc = "";
    dtcFormat(L.code[i], code, &desc);
    o.f("%s{\"v\":%u,\"c\":\"%s\",\"d\":\"%s\"}", i ? "," : "", (unsigned)L.code[i], code, desc);
  }
  o.f("]");
}
static size_t buildDtc(char* buf, size_t cap) {
  DtcInfo di; ecuGetDtc(di);
  Out o(buf, cap);
  o.f("{\"t\":\"dtc\",\"valid\":%d,\"rd\":%d,\"cl\":%d,\"rs\":%d,\"cur\":", di.valid ? 1 : 0,
      (int)ecuDtcStatus(), (int)ecuClearStatus(), (int)ecuResetStatus());
  dtcArr(o, di.cur);
  o.f(",\"his\":");
  dtcArr(o, di.hist);
  o.f("}");
  return o.n;
}

// ตาราง AF/INJ/IGT แบบย่อ 23x16 : RPM 1000..12000 ทุก 500 x TPS (ค่าดิบ ECU) 0..75 ทุก 5 : รวมช่องละเอียดของเกจเป็นช่วง ๆ
constexpr int MAP_NR = 23, MAP_NC = 16;
static inline int dispRpm(int i) { return 1000 + i * 500; }
static inline float dispTps(int j) { return j * 5.0f; }
static size_t buildMap(char* buf, size_t cap) {
  int r0[MAP_NR], r1[MAP_NR], c0[MAP_NC], c1[MAP_NC];
  for (int i = 0; i < MAP_NR; i++) { r0[i] = 9999; r1[i] = -1; }
  for (int j = 0; j < MAP_NC; j++) { c0[j] = 9999; c1[j] = -1; }
  for (int r = 0; r < MAP_ROWS; r++) {                       // แถว RPM ของเกจ -> แถวที่ใกล้ที่สุดในตารางแสดงผล
    int rpm = MAP_RPM_MIN + r * MAP_RPM_STEP, best = 0, bd = 99999;
    for (int i = 0; i < MAP_NR; i++) { int d = abs(rpm - dispRpm(i)); if (d < bd) { bd = d; best = i; } }
        if (r < r0[best]) r0[best] = r;
    if (r > r1[best]) r1[best] = r;
  }
  for (int c = 0; c < MAP_COLS; c++) {                       // คอลัมน์ TPS (ค่าดิบ ECU 0-72.5) -> คอลัมน์ที่ใกล้ที่สุด
    float pct = MAP_TPS_AXIS[c]; int best = 0; float bd = 1e9f;
    for (int i = 0; i < MAP_NC; i++) { float d = fabsf(pct - dispTps(i)); if (d < bd) { bd = d; best = i; } }
    if (c < c0[best]) c0[best] = c;
    if (c > c1[best]) c1[best] = c;
  }
  static MapAgg A[MAP_NR][MAP_NC];
  for (int i = 0; i < MAP_NR; i++)
    for (int j = 0; j < MAP_NC; j++) {
      if (r1[i] < 0 || c1[j] < 0) A[i][j] = MapAgg();
      else mapAggregate(r0[i], r1[i], c0[j], c1[j], A[i][j]);
    }
  Out o(buf, cap);
  o.f("{\"t\":\"map\",\"cells\":%lu,\"pts\":%lu,\"rec\":%d,\"rows\":[", (unsigned long)mapCells(), (unsigned long)mapPoints(), mapReady() ? 1 : 0);
  for (int i = 0; i < MAP_NR; i++) o.f("%s%d", i ? "," : "", dispRpm(i));
  o.f("],\"cols\":[");
  for (int j = 0; j < MAP_NC; j++) o.f("%s%.0f", j ? "," : "", dispTps(j));
  const char* names[4] = {"afr", "inj", "igt", "n"};
  for (int k = 0; k < 4; k++) {
    o.f("],\"%s\":[", names[k]);
    for (int i = 0; i < MAP_NR; i++)
      for (int j = 0; j < MAP_NC; j++) {
        const MapAgg& a = A[i][j];
        if (k == 3) o.f("%s%u", (i || j) ? "," : "", (unsigned)a.cnt);
        else if (!a.cnt) o.f("%s0", (i || j) ? "," : "");
        else o.f("%s%.*f", (i || j) ? "," : "", k == 0 ? 1 : 2, a.v[k]);
      }
  }
  o.f("]}");
  return o.n;
}

// ---------------- WebSocket : รับคำสั่งจากมือถือ (ข้อความธรรมดา) ----------------
static void sendTo(uint8_t num, size_t n) { if (n) g_ws.sendTXT(num, (const char*)g_tx, n); }

static void onText(uint8_t num, const char* s) {
  while (*s == ' ') s++;
  switch (s[0]) {
    case 'S': { float v = atof(s + 1); if (v < 0 || v > 400) { g_kmhT = 0; } else { g_kmh = v; g_kmhT = millis() | 1; } } break;
    case 'Q': {
      const char* q = s + 1; while (*q == ' ') q++;
      if (*q == 'd')      sendTo(num, buildDtc(g_tx, sizeof g_tx));
      else if (*q == 'm') sendTo(num, buildMap(g_tx, sizeof g_tx));
      else if (*q == 's') sendTo(num, buildStatus(g_tx, sizeof g_tx));
    } break;
    case 'C': {
      const char* q = s + 1; while (*q == ' ') q++;
      if (*q == 'r' || *q == 'c' || *q == 'e' || *q == 'n') postEv(EV_CMD, *q, 0);
    } break;
    case 'P': {
      char k[8]; int v = 0;
      if (sscanf(s + 1, " %7s %d", k, &v) >= 1)
        for (int i = 0; i < NKEYS; i++) if (!strcmp(k, KEYS[i])) { postEv(EV_SET, i, v); break; }
    } break;
    default: break;
  }
}
static void onWsEvent(uint8_t num, WStype_t type, uint8_t* p, size_t len) {
  switch (type) {
    case WStype_CONNECTED:
      g_ws.sendTXT(num, "{\"t\":\"hello\",\"v\":2}");
      g_clients = g_clients + 1;
      sendTo(num, buildStatus(g_tx, sizeof g_tx));
      break;
    case WStype_DISCONNECTED:
      if (g_clients > 0) g_clients = g_clients - 1;
      if (g_clients == 0) g_kmhT = 0;
      break;
    case WStype_TEXT: {
      char buf[48]; size_t n = len < sizeof buf - 1 ? len : sizeof buf - 1;
      memcpy(buf, p, n); buf[n] = 0;
      onText(num, buf);
    } break;
    default: break;
  }
}

// ---------------- เครือข่าย ----------------
static void netStart() {
  WiFi.mode(WIFI_AP);
  WiFi.softAP(MOBILE_SSID, MOBILE_PASS, MOBILE_CH, 0, 2);          // สูงสุด 2 เครื่อง
  WiFi.setSleep(false);                                            // ลดหน่วงของ Wi-Fi
  g_http.on("/", HTTP_GET, []() { g_http.sendHeader("Cache-Control", "no-cache"); g_http.send_P(200, "text/html", INDEX_HTML); });
  g_http.onNotFound([]() { g_http.send(404, "text/plain", "not found"); });
  g_http.begin();
  g_ws.begin();
  g_ws.onEvent(onWsEvent);
  g_ws.enableHeartbeat(15000, 3000, 2);                            // ตัดมือถือที่หายเงียบ ๆ
  g_netUp = true;
}
static void netStop() {
  g_clients = 0; g_kmhT = 0;
  g_ws.close();
  g_http.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
  g_netUp = false;
}

static void netPump() {
  if (g_enabled != g_netUp) { if (g_enabled) netStart(); else netStop(); }
  if (!g_netUp) return;
  g_http.handleClient();
  g_ws.loop();
  if (g_clients > 0) {
    static uint32_t tLive = 0, tStat = 0;
    uint32_t now = millis();
    if (now - tLive >= 80) {                                       // ~12 ครั้ง/วินาที
      tLive = now;
      size_t n = buildLive(g_tx, sizeof g_tx);
      if (n) g_ws.broadcastTXT((const char*)g_tx, n);
    }
    if (now - tStat >= 1000) {
      tStat = now;
      size_t n = buildStatus(g_tx, sizeof g_tx);
      if (n) g_ws.broadcastTXT((const char*)g_tx, n);
    }
  }
}
static void netTask(void*) {
  for (;;) { netPump(); vTaskDelay(pdMS_TO_TICKS(5)); }
}

void mobileBegin() {
  g_pref.begin("mobile", false);
  g_enabled = g_pref.getBool("on", true);
  g_evq = xQueueCreate(24, sizeof(Ev));
  xTaskCreatePinnedToCore(netTask, "mobile", 8192, nullptr, 1, nullptr, 0);   // core 0 (ร่วมกับ Wi-Fi) ความสำคัญต่ำกว่า task ECU
}

void mobileLoop(uint32_t now) {
  (void)now;
  if (!g_evq) return;
  Ev e;
  while (xQueueReceive(g_evq, &e, 0) == pdTRUE) {
    switch (e.t) {
      case EV_SET:
        if (e.a >= 0 && e.a < NKEYS) uiRemoteSet(KEYS[e.a], e.b);
        break;
      case EV_CMD:
        if (e.a == 'r') ecuReadDtc();
        else if (e.a == 'c') ecuClearDtc();
        else if (e.a == 'e') ecuResetEcu();
        else if (e.a == 'n') ecuReconnect();
        break;
    }
  }
}
