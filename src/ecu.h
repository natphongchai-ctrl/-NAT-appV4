#pragma once
#include <Arduino.h>

// ข้อมูลเครื่องยนต์ที่แปลงเป็นค่าจริงแล้วทั้งหมด
struct EcuData {
  // TABLE 17
  uint16_t rpm = 0;
  float tpsV = 0;        // V
  float tpsPct = 0;      // X*0.5  (0-72.5)
  float tps100 = 0;      // สเกล 100%
  uint16_t tpsRaw = 0;   // 0-1024
  float eotV = 0;        // V
  float eotC = 0;        // C
  float batt = 0;        // V
  float injMs = 0;       // ms
  float injDuty = 0;     // %
  float spark = 0;       // deg TDC
  float ltft = 1.0f;     // ratio
  uint8_t mode = 0;      // MMODE
  // TABLE 20
  float o2V = 0;         // V
  float afr = 0;         // AF (จากตาราง Lookup)
  float stft = 1.0f;
  // TABLE D1
  bool neutral = false;
  bool scsOn = false;
  bool pump = false;
  // อื่นๆ
  uint32_t partCode = 0; bool hasId = false;
  bool idGaveUp = false;                           // อ่านรหัส ECU/แฟลชซ้ำหลายรอบแล้วยังไม่ได้ -> เลิกลอง (หน้าจอแสดง "--")
  uint8_t ecuId[5] = {0}; uint8_t ecuIdLen = 0;   // รหัส ECU ที่อ่านได้จริง (ปกติ 5 ไบต์ เช่น 01 02 CA 0D 01)
  uint8_t flashCount = 0; bool hasFlash = false;
  uint8_t recovery = 0;  // สถานะบูต/Recovery ของกล่อง: 0 = ไม่ทราบ, 1 = ปกติ (OK), 2 = ผิดปกติ
  uint16_t peakRpm = 0;  // รอบสูงสุดตั้งแต่ต่อ ECU ติด (รีเซ็ตเมื่อต่อใหม่)
  // ความเร็ว (km/h): ยังไม่มีไบต์ความเร็วใน TABLE ที่อ่านอยู่ -> hasSpeed=false จะแสดง "--" 
  float speed = 0; bool hasSpeed = false;
  // IAT / MAP : ยังไม่ได้ map ไบต์จาก ECU -> hasIat/hasMap=false แสดง "--" 
  float iatC = 0, mapKpa = 0; bool hasIat = false, hasMap = false;
  uint32_t seq = 0;      // เพิ่มทุกครั้งที่ได้ข้อมูลชุดใหม่จาก ECU (ใช้บันทึกตาราง MAP ตามอัตราจริง)
};

// โปรไฟล์รุ่นรถ (กำหนดวิธีอ่านอุณหภูมิเครื่องยนต์ ECT ซึ่งแต่ละรุ่นใช้ไบต์ไม่เหมือนกัน)
//   VEH_MANUAL   : รุ่นเกียร์ (เดิม)   ECT = ไบต์ 0x09 - 40            (rx[14])
//   VEH_AUTO     : รุ่นออโต้ Giorno    ECT = ไบต์ 0x08 x 0.5           (rx[13]) ตามแดชบอร์ดใน Giorno.xml
//   VEH_AUTO_CTS : รุ่นออโต้ (ทางเลือก) ECT = ไบต์ 0x08 -> ตาราง CTS ใน Giorno.xml (แรงดันเซ็นเซอร์ -> C)
enum VehProfile : uint8_t { VEH_MANUAL = 0, VEH_AUTO = 1, VEH_AUTO_CTS = 2, VEH_COUNT };
void    ecuSetProfile(uint8_t p);
uint8_t ecuProfile();

enum EcuState : uint8_t { ECU_OFF, ECU_CONNECTING, ECU_ONLINE };
enum CmdResult : int8_t { CMD_NONE = 0, CMD_PENDING, CMD_OK, CMD_FAIL };

struct DtcList { uint8_t count = 0; uint16_t code[18] = {0}; };
struct DtcInfo { bool valid = false; DtcList cur; DtcList hist; };

void     ecuBegin();                       // สร้าง task อ่าน ECU (core 0)
void     ecuGet(EcuData& out);
EcuState ecuState();
void     ecuSetEnabled(bool en);
bool     ecuEnabled();
void     ecuReconnect();

void     ecuReadDtc();
void     ecuClearDtc();
void     ecuResetEcu();
void     ecuGetDtc(DtcInfo& out);
CmdResult ecuDtcStatus();
CmdResult ecuClearStatus();
CmdResult ecuResetStatus();

float    ecuRateHz();
uint32_t ecuErrors();

void        dtcFormat(uint16_t v, char* codeOut /*>=8*/, const char** descOut);
// ---- รหัส ECU / ชื่อรุ่น (ตารางใน src/ecu_db.h) ----
void ecuIdHex(const EcuData& d, char* buf, size_t n);                       // "0102CA0D01" (หรือ "--" ถ้ายังไม่ได้อ่าน)
bool ecuIdLookup(const EcuData& d, const char** model, const char** part, bool* approx);  // false = ไม่พบในตาราง ; approx = ตรงแค่ต้นรหัส
void ecuIdShort(const EcuData& d, char* buf, size_t n);                     // เบอร์สั้น เช่น "K0F-T01" (ไม่พบในตาราง -> แสดงรหัส hex)
