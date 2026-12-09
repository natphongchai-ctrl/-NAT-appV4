/* ============================================================
   NAT Racing app — แกนหลัก : ค่าตั้ง, การเชื่อมต่อเกจ, จำลอง, GPS, บันทึก, แจ้งเตือน
   เกจส่งมาแต่ "ค่า" (JSON ผ่าน WebSocket) ; หน้าจอทั้งหมดวาดบนมือถือเอง
   ============================================================ */
"use strict";
const $ = (s, r) => (r || document).querySelector(s);
const $$ = (s, r) => Array.from((r || document).querySelectorAll(s));
const clamp = (v, a, b) => v < a ? a : v > b ? b : v;
const isNum = v => typeof v === "number" && isFinite(v);
const LS = {
  get(k) { try { return localStorage.getItem(k); } catch (e) { return null; } },
  set(k, v) { try { localStorage.setItem(k, v); return true; } catch (e) { return false; } },
  del(k) { try { localStorage.removeItem(k); } catch (e) {} }
};
const QS = new URLSearchParams(location.search);

/* ---------- ไอคอน (SVG เส้น) ---------- */
const IC = {
  back2: '<path d="M12 5l-7 7 7 7M21 5l-7 7 7 7" stroke-width="2.8"/>',
  chev: '<path d="M9 5l7 7-7 7" stroke-width="2.4"/>',
  home: '<path d="M2.5 11.5L12 3l9.5 8.5" stroke-width="2.4"/><path d="M5 10.5V21h5v-6h4v6h5V10.5L12 4z" fill="currentColor" stroke="none"/>',
  bars: '<path d="M5 20v-8M10 20V7M15 20v-6M20 20V4" stroke-width="3.6"/>',
  warn: '<path d="M12 2.8L1.8 20.8h20.4z" fill="currentColor" stroke="currentColor" stroke-width="1.6"/><path d="M12 9v6M12 17.7v.3" stroke="#fff" stroke-width="2.4"/>',
  pulse: '<path d="M1.5 12.5h5l2.2-6.5 4 12.5 3-9 1.6 3H22.5" stroke-width="2.2"/>',
  car: '<path d="M3.5 14.5l2-6c.3-1 1.2-1.7 2.3-1.7h8.4c1.1 0 2 .7 2.3 1.7l2 6" stroke-width="2"/><rect x="2.5" y="13.5" width="19" height="6" rx="2.2" fill="currentColor" stroke="none"/><circle cx="7" cy="16.5" r="1.4" fill="#000" stroke="none"/><circle cx="17" cy="16.5" r="1.4" fill="#000" stroke="none"/><path d="M5 21v1.5M19 21v1.5" stroke-width="2.4"/>',
  gear: '<circle cx="12" cy="12" r="6.6" stroke-width="3.2"/><circle cx="12" cy="12" r="2.4" fill="currentColor" stroke="none"/><path d="M12 1.8v3M12 19.2v3M1.8 12h3M19.2 12h3M4.8 4.8l2.1 2.1M17.1 17.1l2.1 2.1M19.2 4.8l-2.1 2.1M6.9 17.1l-2.1 2.1" stroke-width="3.4"/>',
  sliders: '<path d="M3 6h18M3 12h18M3 18h18" stroke-width="2"/><rect x="14" y="3.6" width="4" height="4.8" rx="1" fill="currentColor"/><rect x="6" y="9.6" width="4" height="4.8" rx="1" fill="currentColor"/><rect x="12" y="15.6" width="4" height="4.8" rx="1" fill="currentColor"/>',
  wifi: '<path d="M2 9a14.5 14.5 0 0120 0M5.2 12.6a10 10 0 0113.6 0M8.5 16.2a5.2 5.2 0 017 0" stroke-width="2.4"/><circle cx="12" cy="19.6" r="1.6" fill="currentColor" stroke="none"/>',
  bell: '<path d="M5.5 17.5V11a6.5 6.5 0 0113 0v6.5l2 2h-17z" fill="currentColor" stroke="none"/><path d="M9.5 21.4a2.6 2.6 0 005 0" stroke-width="2.2"/><path d="M12 2.3v1.6" stroke-width="2.2"/>',
  info: '<circle cx="12" cy="12" r="10.4" fill="currentColor" stroke="none"/><path d="M12 10.6v6.4M12 7v.5" stroke="#fff" stroke-width="2.6"/>',
  sat: '<g transform="rotate(-45 12 12)"><rect x="9.3" y="8.6" width="5.4" height="6.8" rx="1" fill="currentColor"/><rect x="1.6" y="8.6" width="6" height="6.8" rx=".6"/><rect x="16.4" y="8.6" width="6" height="6.8" rx=".6"/><path d="M7.6 12h1.7M14.7 12h1.7M12 8.6V6" /></g><path d="M5 19.5a7 7 0 004.4 1.6M3 16.3a10 10 0 007 5" stroke-width="1.6" opacity=".8"/>',
  fuel: '<rect x="4" y="3" width="10" height="18" rx="1.8" fill="currentColor" stroke="none"/><rect x="6.2" y="5.6" width="5.6" height="4" fill="#000" stroke="none"/><path d="M14 9h3l2.4 2.4V18a1.7 1.7 0 003.4 0V9.2l-3.4-3.4" stroke-width="2"/><path d="M3 21.5h12" stroke-width="2"/>',
  tps: '<path d="M2.8 16.5a9.4 9.4 0 0118.4 0" stroke-width="2.4"/><path d="M12 16.5l4.4-6.4" stroke-width="2.8"/><circle cx="12" cy="16.5" r="2" fill="currentColor"/><path d="M5.6 11.8l1.4 1M12 7v1.6M18.4 11.8l-1.4 1" stroke-width="1.8"/>',
  map: '<path d="M3 18.5a9.5 9.5 0 1118 0" stroke-width="2.6"/><path d="M12 18.5l5.2-6" stroke-width="2.8"/><circle cx="12" cy="18.5" r="2" fill="currentColor"/><path d="M5 13l1.6 1M8.5 8.4l1 1.5M15.5 8.4l-1 1.5" stroke-width="1.8"/>',
  therm: '<path d="M9.5 14.2V5a2.5 2.5 0 015 0v9.2a4.6 4.6 0 11-5 0z" stroke-width="2.2"/><circle cx="12" cy="17.6" r="2.6" fill="currentColor" stroke="none"/><path d="M12 8v9" stroke-width="2.4"/><path d="M17.4 5.5h3M17.4 8.5h2" stroke-width="1.8"/>',
  plug: '<path d="M10.6 2L4.5 13.6h5.6L8.6 22l10-13.4h-6z" fill="currentColor" stroke="none"/>',
  inj: '<rect x="7.4" y="2.6" width="9.2" height="5.4" rx="1" fill="currentColor" stroke="none"/><path d="M9 8v6.4L12 20l3-5.6V8" fill="currentColor" stroke="none"/><path d="M12 20.6V23" stroke-width="2.4"/><path d="M3.5 5h3.4M17.1 5h3.4" stroke-width="2.4"/>',
  chip: '<rect x="6" y="6" width="12" height="12" rx="1.6" stroke-width="2.2"/><rect x="9.6" y="9.6" width="4.8" height="4.8" fill="currentColor" stroke="none"/><path d="M9 2.4v3.4M15 2.4v3.4M9 18.2v3.4M15 18.2v3.4M2.4 9h3.4M2.4 15h3.4M18.2 9h3.4M18.2 15h3.4" stroke-width="2"/>',
  flag: '<path d="M3.5 22V2.5" stroke-width="2.4"/><path d="M4.5 3.5h16v11.5h-16z" stroke-width="1.6"/><path d="M4.5 3.5h4v3.8h-4zM12.5 3.5h4v3.8h-4zM8.5 7.3h4v3.9h-4zM16.5 7.3h4v3.9h-4zM4.5 11.2h4v3.8h-4zM12.5 11.2h4v3.8h-4z" fill="currentColor" stroke="none"/>',
  dial: '<path d="M2.6 18.4a9.8 9.8 0 1118.8 0" stroke-width="2.4"/><path d="M12 18.4l4.6-6.6" stroke-width="2.8"/><circle cx="12" cy="18.4" r="1.9" fill="currentColor"/><path d="M4.4 12.4l1.5.8M12 6.6v1.6M19.6 12.4l-1.5.8" stroke-width="1.8"/>',
  nav: '<path d="M2.5 11.2L21.5 2.5l-8.7 19-2.2-8.1z" fill="currentColor" stroke="none"/>',
  trash: '<path d="M3.5 6.5h17M9 6.5V3.5h6v3M5.7 6.5l1 14.3h10.6l1-14.3M10 10.5v6.5M14 10.5v6.5" stroke-width="2"/>',
  check: '<path d="M3.5 12.4l5.6 5.6L20.5 6" stroke-width="3.6"/>',
  refresh: '<path d="M20 11.5A8 8 0 006.4 6.2L4 8.6M4 3.8v5h5M4 12.5a8 8 0 0013.6 5.3L20 15.4M20 20.2v-5h-5" stroke-width="2.2"/>',
  rec: '<circle cx="12" cy="12" r="6.4" fill="currentColor" stroke="none"/>'
};
function svgIcon(n) { return '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-linecap="round" stroke-linejoin="round" stroke-width="2">' + (IC[n] || "") + "</svg>"; }
function injectIcons(root) { $$("[data-ic]", root).forEach(e => { if (!e.dataset.done) { e.innerHTML = svgIcon(e.dataset.ic); e.dataset.done = 1; if (e.tagName === "SPAN") e.style.display = "inline-flex"; } }); }

/* ---------- ค่าตั้งของแอป (จำในมือถือ) ---------- */
const DEF = {
  ip: "", gps: true, wake: true, sim: false,
  redStart: 7000, rpmMax: 12000,
  vib: true, beep: true,
  afLeanOn: true, afLean: 16.5, afRichOn: true, afRich: 11.0, battOn: true, battLow: 11.8,
  logHz: 2, logMax: 20, autoRec: false
};
let cfg = Object.assign({}, DEF);
try { Object.assign(cfg, JSON.parse(LS.get("nat.cfg") || "{}")); } catch (e) {}
if (QS.get("sim") === "1") cfg.sim = true;
if (QS.get("sim") === "0") cfg.sim = false;
const STILL = QS.get("still") === "1";                 // โหมดภาพนิ่ง (ใช้ทำภาพตัวอย่าง)
function saveCfg() { LS.set("nat.cfg", JSON.stringify(cfg)); }

/* ---------- สถานะรวม ---------- */
const S = {
  link: "off",            // off | connecting | on
  live: null, liveT: 0,   // ค่าสดล่าสุดจากเกจ
  st: {},                 // สถานะ/ค่าตั้งของเกจ
  dtc: null, map: null,
  page: "home",
  hist: [],               // ประวัติ 60 วินาทีสำหรับกราฟ (ทุก 200 ms)
  gps: { kmh: null, t: 0, state: "off" },
  dirty: true
};
const nowMs = () => Date.now();
const live = () => (S.live && nowMs() - S.liveT < 2500 && (S.live.s === 2 || S.live.s === 3)) ? S.live : null;  // null = ยังไม่มีข้อมูลจาก ECU
const tpsPct = L => clamp((L.tps || 0) / 72.5 * 100, 0, 100);
const gpsKmh = () => (S.gps.kmh != null && nowMs() - S.gps.t < 3500) ? S.gps.kmh : null;
const trimPct = r => (r - 1) * 100;

/* ---------- ตัวช่วยตกแต่งตัวเลข ---------- */
const fx = (v, d) => isNum(v) ? v.toFixed(d) : "--";
const sgn = (v, d) => isNum(v) ? (v >= 0 ? "+" : "") + v.toFixed(d) : "--";
const pad2 = n => (n < 10 ? "0" : "") + n;
const fmtDur = s => pad2(Math.floor(s / 60)) + ":" + pad2(Math.floor(s % 60));
function afColor(a) {
  if (!(a > 1)) return "#6b7c96";
  if (a < 11.8) return "#ff2a3a";
  if (a < 12.6) return "#ffd400";
  if (a <= 15.5) return "#2cf53a";
  if (a <= 17) return "#ffd400";
  return "#ff9a1f";
}
/* สีช่องตาราง AF : น้ำเงิน (จาง/บาง) -> เขียว -> เหลือง -> ส้ม -> แดง (หนา) ตามภาพ */
const AF_STOPS = [[15.0, [10, 77, 255]], [14.5, [10, 140, 255]], [14.2, [0, 200, 216]], [14.0, [31, 209, 138]], [13.6, [63, 221, 29]],
  [13.2, [155, 225, 10]], [12.8, [232, 225, 0]], [12.4, [255, 200, 0]], [12.0, [255, 160, 0]], [11.5, [255, 122, 0]],
  [11.0, [255, 80, 8]], [10.5, [245, 26, 16]], [10.0, [230, 0, 24]]];
function afCellColor(a) {
  if (a >= AF_STOPS[0][0]) return "rgb(" + AF_STOPS[0][1].join(",") + ")";
  for (let i = 1; i < AF_STOPS.length; i++) {
    if (a >= AF_STOPS[i][0]) {
      const A = AF_STOPS[i - 1], B = AF_STOPS[i], t = (A[0] - a) / (A[0] - B[0]);
      return "rgb(" + [0, 1, 2].map(k => Math.round(A[1][k] + (B[1][k] - A[1][k]) * t)).join(",") + ")";
    }
  }
  return "rgb(" + AF_STOPS[AF_STOPS.length - 1][1].join(",") + ")";
}
function igtCellColor(v) { const t = clamp((v - 0) / 40, 0, 1); return "hsl(" + Math.round(220 - 220 * t) + ",90%,52%)"; }
function injCellColor(v) { const t = clamp((v - 1) / 9, 0, 1); return "hsl(" + Math.round(200 - 200 * t) + ",90%,52%)"; }

/* ---------- เลย์เอาต์ : ปรับความสูง 720 หน่วยให้พอดีจอ ---------- */
const appEl = $("#app");
let APPSCALE = 1;
function layout() {
  const iw = innerWidth, ih = innerHeight, portrait = ih > iw;
  const aw = portrait ? ih : iw, ah = portrait ? iw : ih;
  let s = ah / 720, w = aw / s;
  if (w < 1000) { w = 1000; s = aw / 1000; }
  APPSCALE = s;
  document.documentElement.style.setProperty("--s", s);
  appEl.style.width = w + "px";
  appEl.style.height = (ah / s) + "px";
  appEl.style.transform = portrait ? "translate(" + iw + "px,0) rotate(90deg) scale(" + s + ")" : "scale(" + s + ")";
  S.dirty = true;
  if (window.onRelayout) window.onRelayout();
}
addEventListener("resize", layout);
addEventListener("orientationchange", () => setTimeout(layout, 150));

/* ---------- ข้อความ/กล่องยืนยัน ---------- */
let toastT = null;
function toast(msg, ms) {
  const t = $("#toast"); t.textContent = msg; t.classList.add("show");
  clearTimeout(toastT); toastT = setTimeout(() => t.classList.remove("show"), ms || 2200);
}
function confirmBox(msg, yesLabel) {
  return new Promise(res => {
    const m = $("#modal"); $("#mdMsg").textContent = msg; $("#mdYes").textContent = yesLabel || "ยืนยัน";
    m.classList.add("show");
    const done = v => { m.classList.remove("show"); $("#mdYes").onclick = $("#mdNo").onclick = null; res(v); };
    $("#mdYes").onclick = () => done(true); $("#mdNo").onclick = () => done(false);
  });
}

/* ============================================================
   การเชื่อมต่อเกจ (WebSocket)  ws://<ip>:81/
   ============================================================ */
let ws = null, retryT = null, simTimer = null;
function host() {
  if (cfg.ip) return cfg.ip;
  const l = location.hostname;
  if (/^\d+\.\d+\.\d+\.\d+$/.test(l) && l !== "127.0.0.1") return l;      // เปิดหน้านี้จาก http://192.168.4.1 ของเกจโดยตรง
  return "192.168.4.1";
}
function send(s) { if (cfg.sim) return simCmd(s), true; if (ws && ws.readyState === 1) { ws.send(s); return true; } return false; }
function setLink(v) { if (S.link !== v) { S.link = v; S.dirty = true; updateBanner(); } }
function connect() {
  clearTimeout(retryT);
  if (ws) { try { ws.onclose = ws.onerror = ws.onmessage = ws.onopen = null; ws.close(); } catch (e) {} ws = null; }
  if (cfg.sim) { startSim(); return; }
  stopSim();
  setLink("connecting");
  try { ws = new WebSocket("ws://" + host() + ":81/"); } catch (e) { retryT = setTimeout(connect, 1800); return; }
  ws.onmessage = e => { if (typeof e.data === "string") onMsg(e.data); };
  ws.onopen = () => { /* รอ hello */ };
  ws.onclose = ws.onerror = () => {
    if (ws) { ws.onclose = ws.onerror = null; }
    setLink("off"); S.live = null; retryT = setTimeout(connect, 1500);
  };
}
function onMsg(txt) {
  let o; try { o = JSON.parse(txt); } catch (e) { return; }
  switch (o.t) {
    case "hello": setLink("on"); gpsKick(); send("Q s"); break;
    case "d": S.live = o; S.liveT = nowMs(); onLive(o); break;
    case "s": S.st = o; S.dirty = true; if (window.onStatus) window.onStatus(); break;
    case "dtc": S.dtc = o; S.dirty = true; if (window.onDtc) window.onDtc(o); break;
    case "map": S.map = o; S.mapT = nowMs(); S.dirty = true; if (window.onMap) window.onMap(); break;
  }
}
/* สั่งตั้งค่าที่เกจ (เกจจำค่าไว้เอง) ; ปรับค่าในแอปทันทีให้หน้าจอไม่ค้าง */
function gset(key, val) {
  if (S.st) S.st[key] = val;
  send("P " + key + " " + Math.round(val));
  S.dirty = true;
}
function updateBanner() {
  const b = $("#banner");
  if (cfg.sim || S.link === "on") { b.classList.remove("show"); return; }
  $("#banMsg").textContent = S.link === "connecting" ? "กำลังเชื่อมต่อเกจ… ต่อ Wi-Fi ชื่อ NAT-GAUGE (รหัส 12345678) ก่อน" : "ไม่ได้เชื่อมต่อเกจ — ตรวจว่าต่อ Wi-Fi NAT-GAUGE แล้ว (ถ้ามีถามว่า 'ไม่มีอินเทอร์เน็ต' ให้เลือกคงการเชื่อมต่อไว้)";
  b.classList.add("show");
}
$("#banBtn").onclick = () => connect();
$("#banSim").onclick = () => { cfg.sim = true; saveCfg(); connect(); };

/* ============================================================
   โหมดจำลอง (ไม่ต้องต่อเกจ) : สร้างค่าเหมือนที่เกจส่งมา
   ============================================================ */
const AF_ROWS = (() => { const a = []; for (let r = 1000; r <= 12000; r += 500) a.push(r); return a; })(), AF_COLS = (() => { const a = []; for (let c = 0; c <= 75; c += 5) a.push(c); return a; })();
const SIM = { t0: performance.now(), rpm: 1400, st: null, dtc: null, map: null };
function simInitState() {
  SIM.st = { t: "s", rate: 18.4, err: 0, id: "K0F-A01/K0F-T01", fl: 3, veh: 1, lang: 1, bri: 200, tOn: 1, tC: 110, sOn: 1, sR: 9000, rec: 1,
    cells: 412, pts: 18652, spd: 0, demo: 1, ecuOn: 1, heap: 128000, up: 600, cl: 1, ssid: "NAT-GAUGE" };
  SIM.dtc = { t: "dtc", valid: 1, rd: 2, cl: 0, rs: 0, cur: [{ v: 2306, c: "9-2", d: "IAT HIGH" }], his: [{ v: 2050, c: "8-2", d: "TPS HIGH" }, { v: 257, c: "1-1", d: "MAP LOW" }] };
  const rows = AF_ROWS, cols = AF_COLS, NR = rows.length, NC = cols.length, AFR = [], INJ = [], IGT = [];
  for (let i = 0; i < NR; i++) { AFR[i] = []; INJ[i] = []; IGT[i] = []; const a = i / (NR - 1);
    for (let j = 0; j < NC; j++) { const b = j / (NC - 1), n = Math.sin(i * 1.7 + j * 2.3) * 0.08;
      AFR[i][j] = +(14.7 - 2.2 * b - 0.6 * a - 1.3 * a * b + n).toFixed(1); INJ[i][j] = +(0.9 + a * 5.5 + b * 3.2 + a * b * 3).toFixed(2); IGT[i][j] = +(10 + a * 22 - b * 8).toFixed(1); } }
  const flat = a => [].concat.apply([], a), skip = (i, j) => (i + j) % 7 === 0 && i > 18;
  SIM.map = { t: "map", rows, cols, cells: NR * NC, pts: 18652, rec: 1, afr: flat(AFR), inj: flat(INJ), igt: flat(IGT), n: flat(AFR.map((r, i) => r.map((v, j) => skip(i, j) ? 0 : 40))) };
}
function simLive() {
  const t = (performance.now() - SIM.t0) / 1000;
  let o;
  if (STILL) {
    o = { t: "d", s: 2, rpm: 7200, tps: 78.4 * 0.725, tv: 3.4, eot: 82, ect: 92, bat: 13.6, inj: 0.32, duty: 14, spk: 14.5, lt: 1.023, st: 1.011, md: 1, o2: 0.72, af: 13.1,
      nt: 0, scs: 1, pmp: 1, bn: 0, ta: 0, sa: 0, iat: 34, map: 92.5, spd: 128 };
    S.gps.kmh = 128; S.gps.t = nowMs(); S.gps.state = "ok";
  } else {
    let th = 0.5 + 0.5 * Math.sin(t * 0.45); th *= th;
    const target = 1400 + th * 7800 + 220 * Math.sin(t * 7) * th;
    SIM.rpm += (target - SIM.rpm) * 0.08;
    const tpsDeg = th * 72.5, locked = (t % 40) >= 28;
    o = { t: "d", s: 3, rpm: Math.round(SIM.rpm), tps: tpsDeg, tv: tpsDeg / 72.5 * 4.2, eot: 40 + 58 * (1 - Math.exp(-t / 90)), bat: 13.6 + 0.3 * Math.sin(t * 0.3),
      inj: 1.8 + th * 5, duty: 0, spk: 10 + th * 22, lt: locked ? 0.998 : 1 + 0.02 * Math.sin(t * 0.2), st: locked ? 0.998 : 1 + 0.05 * Math.sin(t * 1.7),
      md: locked ? 1 : 2 + Math.floor(t * 1.5) % 3, o2: clamp(0.45 + 0.35 * Math.sin(t * 2.3), 0, 1), af: 0, nt: (t % 40) < 6 ? 1 : 0, scs: 1, pmp: 1,
      bn: locked ? 0 : 1, ta: 0, sa: 0, iat: 31.9 + 4 * Math.sin(t * 0.2), map: 20 + tpsDeg * 1.4, spd: SIM.rpm * 0.011 };
    o.duty = o.inj * o.rpm * 0.00083333; o.af = 20 - o.o2 * 10;
    o.ect = o.eot + 10; o.sa = o.rpm >= SIM.st.sR ? 1 : 0; o.ta = o.eot >= SIM.st.tC ? 1 : 0;
    if (!cfg.gps || S.gps.state !== "ok") { S.gps.kmh = o.nt ? 0 : o.spd; S.gps.t = nowMs(); S.gps.state = "sim"; }
  }
  return o;
}
function startSim() {
  clearInterval(simTimer);
  if (!SIM.st) simInitState();
  S.st = SIM.st; S.dtc = SIM.dtc; S.map = SIM.map; S.mapT = nowMs();
  setLink("on"); updateBanner();
  simTimer = setInterval(() => { const o = simLive(); S.live = o; S.liveT = nowMs(); onLive(o); }, 80);
  S.dirty = true;
  if (window.onStatus) window.onStatus();
}
setInterval(() => { if (cfg.sim && SIM.st) { SIM.st.up++; S.dirty = true; } }, 1000);
function stopSim() { clearInterval(simTimer); simTimer = null; if (S.st === SIM.st) { S.st = {}; S.dtc = null; S.map = null; } }
function simCmd(s) {                                   // คำสั่งไปเกจ -> ตอบเองในโหมดจำลอง
  if (!SIM.st) simInitState();
  const parts = s.trim().split(/\s+/);
  if (parts[0] === "P" && parts.length >= 3) { SIM.st[parts[1]] = +parts[2]; if (parts[1] === "mc") { SIM.map.n = SIM.map.n.map(() => 0); } S.dirty = true; if (window.onStatus) window.onStatus(); }
  else if (parts[0] === "C" && parts[1] === "r") { SIM.dtc.rd = 1; setTimeout(() => { SIM.dtc.rd = 2; S.dtc = SIM.dtc; if (window.onDtc) window.onDtc(SIM.dtc); }, 700); }
  else if (parts[0] === "C" && parts[1] === "c") { SIM.dtc.cl = 1; setTimeout(() => { SIM.dtc.cl = 2; SIM.dtc.cur = []; SIM.dtc.his = []; S.dtc = SIM.dtc; if (window.onDtc) window.onDtc(SIM.dtc); }, 700); }
  else if (parts[0] === "C" && parts[1] === "e") { SIM.dtc.rs = 1; setTimeout(() => { SIM.dtc.rs = 2; if (window.onDtc) window.onDtc(SIM.dtc); }, 700); }
  else if (parts[0] === "Q" && parts[1] === "d") { if (window.onDtc) window.onDtc(SIM.dtc); }
  else if (parts[0] === "Q" && parts[1] === "m") { S.map = SIM.map; if (window.onMap) window.onMap(); }
}

/* ============================================================
   GPS มือถือ -> ความเร็ว (แอปใช้ GPS นี้ ; ส่งให้เกจแสดงด้วย)
   ============================================================ */
let gpsWatch = null, gpsPrev = null;
function gpsKmhOf(c, t) {
  if (c.speed != null && !isNaN(c.speed) && c.speed >= 0) return c.speed * 3.6;
  if (gpsPrev && t > gpsPrev.t) {
    const R = 6371000, dLa = (c.latitude - gpsPrev.la) * Math.PI / 180, dLo = (c.longitude - gpsPrev.lo) * Math.PI / 180, la = c.latitude * Math.PI / 180;
    const a = Math.sin(dLa / 2) ** 2 + Math.cos(la) * Math.cos(gpsPrev.la * Math.PI / 180) * Math.sin(dLo / 2) ** 2;
    return 2 * R * Math.asin(Math.sqrt(a)) / ((t - gpsPrev.t) / 1000) * 3.6;
  }
  return null;
}
function onGpsFix(c, ts) {
  let k = gpsKmhOf(c, ts); gpsPrev = { la: c.latitude, lo: c.longitude, t: ts };
  if (k == null || (c.accuracy && c.accuracy > 80)) return;
  if (k < 1.5) k = 0;                                  // นิ่ง: กัน GPS สั่น
  S.gps.kmh = k; S.gps.t = nowMs(); S.gps.state = "ok"; S.dirty = true;
}
function gpsStop() {
  if (gpsWatch != null) {
    const C = window.Capacitor && window.Capacitor.Plugins && window.Capacitor.Plugins.Geolocation;
    try { if (C && typeof gpsWatch === "string") C.clearWatch({ id: gpsWatch }); else navigator.geolocation.clearWatch(gpsWatch); } catch (e) {}
  }
  gpsWatch = null; gpsPrev = null; S.gps.kmh = null; S.gps.state = "off"; send("S -1");
}
function gpsKick() {
  if (!cfg.gps) { gpsStop(); return; }
  if (gpsWatch != null || STILL) return;
  const C = window.Capacitor && window.Capacitor.Plugins && window.Capacitor.Plugins.Geolocation;
  if (C && C.watchPosition) {
    gpsWatch = "pending"; S.gps.state = "wait";
    C.requestPermissions().catch(() => {}).then(() => C.watchPosition({ enableHighAccuracy: true, timeout: 15000, maximumAge: 0 }, (p, err) => {
      if (err || !p) { S.gps.state = "wait"; return; }
      onGpsFix(p.coords, p.timestamp || Date.now());
    })).then(id => { gpsWatch = id; }, () => { S.gps.state = "denied"; gpsWatch = null; });
    return;
  }
  if (!navigator.geolocation || !window.isSecureContext) { S.gps.state = "nosupport"; return; }
  S.gps.state = "wait";
  gpsWatch = navigator.geolocation.watchPosition(p => onGpsFix(p.coords, p.timestamp), e => { S.gps.state = e.code === 1 ? "denied" : "wait"; },
    { enableHighAccuracy: true, maximumAge: 0, timeout: 15000 });
}
setInterval(() => {                                    // ส่งความเร็ว GPS ให้เกจ (ให้ช่อง SPEED ของเกจยังทำงานเหมือนเดิม)
  if (cfg.sim || S.link !== "on") return;
  const k = gpsKmh();
  send(k != null ? "S " + k.toFixed(1) : "S -1");
}, 1000);

/* ---------- ค้างหน้าจอ ---------- */
let wl = null;
function wakeKick() {
  if (!cfg.wake) { if (wl) { try { wl.release(); } catch (e) {} wl = null; } return; }
  try { if (navigator.wakeLock && !wl) navigator.wakeLock.request("screen").then(l => { wl = l; l.addEventListener("release", () => { wl = null; }); }).catch(() => {}); } catch (e) {}
}
document.addEventListener("visibilitychange", () => { if (!document.hidden) { wakeKick(); if (S.link !== "on" && !cfg.sim) connect(); } });

/* ============================================================
   ประวัติสำหรับกราฟ + บันทึกการไล่รถ (REC)
   ============================================================ */
let histT = 0;
function pushHist(L, now) {
  if (now - histT < 200) return; histT = now;
  S.hist.push({ t: now, rpm: L.rpm, tps: tpsPct(L), af: L.af, eot: L.eot, o2: L.o2, lt: trimPct(L.lt), st: trimPct(L.st), bat: L.bat });
  if (S.hist.length > 300) S.hist.shift();
}
const COLS = ["t", "rpm", "tps", "af", "eot", "spd", "bat", "lt", "st", "map", "spk", "inj", "bn"];   // ลำดับคอลัมน์ในแถวข้อมูลที่บันทึก
const Rec = { on: false, t0: 0, rows: [], last: 0, idle: 0, id: 0 };
function sessions() { try { return JSON.parse(LS.get("nat.sess") || "[]"); } catch (e) { return []; } }
function calcStats(rows) {
  const st = { n: rows.length, dur: rows.length ? rows[rows.length - 1][0] : 0, maxSpd: 0, maxRpm: 0, maxT: 0, avgAf: 0 };
  let afs = 0, afn = 0;
  rows.forEach(r => { if (r[5] > st.maxSpd) st.maxSpd = r[5]; if (r[1] > st.maxRpm) st.maxRpm = r[1]; if (r[4] > st.maxT) st.maxT = r[4]; if (r[3] > 5) { afs += r[3]; afn++; } });
  st.avgAf = afn ? afs / afn : 0;
  return st;
}
function recStart() {
  if (Rec.on) return;
  Rec.on = true; Rec.t0 = nowMs(); Rec.rows = []; Rec.last = 0; Rec.idle = 0;
  toast("เริ่มบันทึก (REC)"); S.dirty = true;
}
function recStop(auto) {
  if (!Rec.on) return;
  Rec.on = false;
  if (Rec.rows.length >= 5) {
    const list = sessions(), stt = calcStats(Rec.rows);
    const item = { id: Rec.t0, t0: Rec.t0, st: stt, rows: Rec.rows.map(r => r.map(v => typeof v === "number" ? +v.toFixed(2) : v)) };
    list.unshift(item);
    while (list.length > 8) list.pop();
    while (list.length && !LS.set("nat.sess", JSON.stringify(list))) list.pop();       // เต็มโควตา -> ทิ้งอันเก่า
    toast(auto ? "หยุดบันทึกอัตโนมัติ — เก็บการไล่รถแล้ว" : "หยุดบันทึก — เก็บการไล่รถแล้ว");
  } else toast("หยุดบันทึก (ข้อมูลสั้นเกินไป ไม่เก็บ)");
  S.dirty = true; if (window.onSessions) window.onSessions();
}
function recSample(L, now) {
  if (!Rec.on) return;
  if (now - Rec.last < 1000 / cfg.logHz) return;
  Rec.last = now;
  const g = gpsKmh();
  Rec.rows.push([(now - Rec.t0) / 1000, L.rpm, tpsPct(L), L.af, L.eot, g != null ? g : (isNum(L.spd) ? L.spd : 0), L.bat, trimPct(L.lt), trimPct(L.st), isNum(L.map) ? L.map : 0, L.spk, L.inj, L.bn ? 1 : 0]);
  if ((now - Rec.t0) / 1000 > cfg.logMax * 60) recStop(true);
}
function autoRecTick(L, now) {
  if (!cfg.autoRec) return;
  if (!Rec.on && L.rpm > 800) recStart();
  else if (Rec.on) { if (L.rpm < 300) { if (!Rec.idle) Rec.idle = now; else if (now - Rec.idle > 10000) recStop(true); } else Rec.idle = 0; }
}
function exportCsv(rows, name) {
  const csv = COLS.join(",") + "\n" + rows.map(r => r.map(v => typeof v === "number" ? +v.toFixed(3) : v).join(",")).join("\n");
  const file = name || "nat-drive.csv";
  try {
    const f = new File([csv], file, { type: "text/csv" });
    if (navigator.canShare && navigator.canShare({ files: [f] })) { navigator.share({ files: [f], title: file }).catch(() => {}); return; }
  } catch (e) {}
  try {
    const a = document.createElement("a"); a.href = URL.createObjectURL(new Blob([csv], { type: "text/csv" })); a.download = file;
    document.body.appendChild(a); a.click(); setTimeout(() => { URL.revokeObjectURL(a.href); a.remove(); }, 500); toast("ดาวน์โหลด " + file); return;
  } catch (e) {}
  try { navigator.clipboard.writeText(csv); toast("คัดลอก CSV ไว้ในคลิปบอร์ดแล้ว"); } catch (e) { toast("ส่งออกไม่ได้บนเครื่องนี้"); }
}

/* ============================================================
   แจ้งเตือน (แบนเนอร์ + สั่น + เสียงบี๊บ)
   ============================================================ */
let actx = null;
function beep(f, ms) {
  if (!cfg.beep) return;
  try {
    actx = actx || new (window.AudioContext || window.webkitAudioContext)();
    const o = actx.createOscillator(), g = actx.createGain(); o.type = "square"; o.frequency.value = f;
    g.gain.value = 0.12; o.connect(g); g.connect(actx.destination); o.start(); o.stop(actx.currentTime + ms / 1000);
  } catch (e) {}
}
document.addEventListener("pointerdown", () => { try { actx = actx || new (window.AudioContext || window.webkitAudioContext)(); if (actx.state === "suspended") actx.resume(); } catch (e) {} }, { once: true });
const AL = { act: {}, since: {}, last: {} };
function alertCheck(L, now) {
  const st = S.st || {};
  const tpc = tpsPct(L);
  const cond = {
    temp: !!L.ta || (st.tOn === 1 && L.eot >= (st.tC || 110)),
    shift: !!L.sa,
    bounce: !!L.bn && L.rpm >= 500,
    lean: cfg.afLeanOn && tpc >= 60 && L.rpm > 3000 && L.af > cfg.afLean,
    rich: cfg.afRichOn && L.rpm > 1200 && L.af > 5 && L.af < cfg.afRich,
    batt: cfg.battOn && L.rpm > 1500 && L.bat > 1 && L.bat < cfg.battLow
  };
  const txt = {
    temp: ["เครื่องร้อน! " + Math.round(L.eot) + "°C", ""], shift: ["เปลี่ยนเกียร์!", "y"], bounce: ["ล็อกโหมดด่วน (โหมดเด้ง)", "p"],
    lean: ["ผสมบาง AF " + fx(L.af, 1), "y"], rich: ["น้ำมันหนา AF " + fx(L.af, 1), "y"], batt: ["แบตเตอรี่ต่ำ " + fx(L.bat, 1) + " V", ""]
  };
  const bar = $("#alertbar"); let html = "";
  for (const k in cond) {
    if (cond[k]) { if (!AL.since[k]) AL.since[k] = now; } else AL.since[k] = 0;
    const need = (k === "lean" || k === "rich" || k === "batt") ? 1500 : 0;       // ต้องเข้าเงื่อนไขต่อเนื่องก่อน (กันเตือนผิดตอนปล่อยคันเร่ง)
    const on = cond[k] && now - AL.since[k] >= need;
    if (on) {
      html += '<div class="alertchip ' + txt[k][1] + '">' + txt[k][0] + "</div>";
      if (!AL.act[k] || now - (AL.last[k] || 0) > 6000) {
        AL.last[k] = now;
        if (cfg.vib && navigator.vibrate) { try { navigator.vibrate([220, 90, 220]); } catch (e) {} }
        beep(k === "shift" ? 1500 : 900, 160);
      }
    }
    AL.act[k] = on;
  }
  if (bar.innerHTML !== html) { bar.innerHTML = html; bar.style.display = html ? "flex" : "none"; }
  L._alert = AL.act;
}

/* ---------- เมื่อได้ค่าสดจากเกจ ---------- */
function onLive(L) {
  const now = nowMs();
  if (L.s === 2 || L.s === 3) { pushHist(L, now); recSample(L, now); autoRecTick(L, now); alertCheck(L, now); }
  S.dirty = true;
}
