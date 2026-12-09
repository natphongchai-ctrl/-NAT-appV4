/* ============================================================
   ไล่รถ (Drive log) + วิเคราะห์อาการ, ตั้งค่า, การนำทาง, เริ่มระบบ
   ============================================================ */
const DV = { tab: "run", viewId: null, sel: { rpm: 1, tps: 1, af: 1, spd: 1, eot: 0, lt: 0, st: 0, bat: 0, map: 0, spk: 0 }, sumT: 0 };
function demoRows() {                                   // ตัวอย่าง 40 วินาที (ใช้ตอนโหมดจำลองและยังไม่เคยบันทึก)
  const rows = [];
  for (let i = 0; i <= 200; i++) {
    const t = i * 0.2, k = t / 40;
    const rpm = 3800 + 5600 * Math.sin(Math.min(1, k * 1.9) * Math.PI / 2) * (k < .55 ? 1 : 1 - (k - .55) * .9) + 120 * Math.sin(t * 5);
    const tps = clamp(40 + 55 * Math.sin(k * Math.PI * 1.1) + 6 * Math.sin(t * 1.3), 20, 98);
    const af = 13.0 + 0.5 * Math.sin(t * .8) + 0.25 * Math.sin(t * 9) - (k < .1 ? 2 * (1 - k * 10) : 0);
    rows.push([t, rpm, tps, af, 70 + 26 * k, 40 + 143 * Math.sin(k * Math.PI * .85), 13.6, 2.3, 1.1, 60, 15, 3, 0]);
  }
  return rows;
}
function driveView() {                                  // {rows, running, title}
  if (Rec.on) return { rows: Rec.rows, running: true };
  const ss = sessions();
  if (DV.viewId) { const x = ss.find(s => s.id === DV.viewId); if (x) return { rows: x.rows, running: false, sess: x }; }
  if (ss.length) return { rows: ss[0].rows, running: false, sess: ss[0] };
  if (cfg.sim) { if (!DV._demo) DV._demo = demoRows(); return { rows: DV._demo, running: false, demo: true }; }
  return { rows: [], running: false };
}
function renderDrive() {
  const V = driveView(), rows = V.rows, st = calcStats(rows);
  $("#recPill").className = "recPill " + (Rec.on ? "on" : "idle");
  if (DV.tab === "run") {
    put("dMaxSpd", rows.length ? String(Math.round(st.maxSpd)) : "--"); put("dMaxRpm", rows.length ? Math.round(st.maxRpm).toLocaleString("en-US") : "--");
    put("dAvgAf", st.avgAf ? fx(st.avgAf, 1) : "--"); put("dMaxT", rows.length ? String(Math.round(st.maxT)) : "--");
    const dur = st.dur, xmax = Math.max(40, Math.ceil(Math.min(dur, 1e5) / 10) * 10), win = Math.min(xmax, 120), xmin = xmax > 120 ? xmax - 120 : 0;
    const rmax = Math.max(10000, Math.ceil(st.maxRpm / 2000) * 2000);
    const pts = f => rows.map(r => [r[0], f(r)]);
    drawChart($("#drvCv"), { xmin, xmax: xmin + win, xticks: tk(xmin, xmin + win, win > 60 ? 20 : 10, v => v + "s"),
      axes: [{ min: 0, max: rmax, ticks: tk(0, rmax, 2000, v => v === 0 ? "0" : v / 1000 + "k"), color: "#ff2a3a" }, { min: 0, max: 100, ticks: tk(0, 100, 20), color: "#ffe500" }],
      series: [{ pts: pts(r => r[1]), color: "#ff1a1a", ax: 0 }, { pts: pts(r => r[2]), color: "#ffe500", ax: 1 }, { pts: pts(r => r[3] * 3), color: "#1e9bff", ax: 1, w: 2.6 }],
      legend: [["RPM", "#ff1a1a"], ["AF", "#1e9bff"], ["TPS", "#ffe500"]] });
  } else if (DV.tab === "graph") renderDrvGraph(rows);
  else if (DV.tab === "sum" && nowMs() - DV.sumT > 1500) { DV.sumT = nowMs(); renderSummary(V); }
}
const GS = [["rpm", "RPM", "#ff1a1a", 1, r => r[1], 0, () => Math.max(10000, cfg.rpmMax * .8)], ["tps", "TPS", "#ffe500", 1, r => r[2], 0, () => 100], ["af", "AF", "#1e9bff", 1, r => r[3], 8, () => 20],
  ["spd", "ความเร็ว", "#ffffff", 1, r => r[5], 0, () => 200], ["eot", "อุณหภูมิ", "#ff7a00", 1, r => r[4], 0, () => 130], ["lt", "LTFT", "#36f902", 1, r => r[7], -25, () => 25],
  ["st", "STFT", "#39cdfc", 1, r => r[8], -25, () => 25], ["bat", "แบต", "#d608f7", 1, r => r[6], 8, () => 16], ["map", "MAP", "#37dbff", 1, r => r[9], 0, () => 110], ["spk", "จุดระเบิด", "#ffdd01", 1, r => r[10], 0, () => 45]];
function buildGTgl() {
  $("#gTgl").innerHTML = GS.map(g => '<button class="chip' + (DV.sel[g[0]] ? " on" : "") + '" data-g="' + g[0] + '" style="flex:0 0 auto;padding:0 12px;min-width:0;border-color:' + g[2] + '">' + g[1] + "</button>").join("");
}
function renderDrvGraph(rows) {
  const st = calcStats(rows), xmax = Math.max(40, Math.ceil(st.dur / 10) * 10), xmin = xmax > 300 ? xmax - 300 : 0;
  const series = GS.filter(g => DV.sel[g[0]]).map(g => ({ pts: rows.map(r => [r[0], (g[4](r) - g[5]) / (g[6]() - g[5]) * 100]), color: g[2], ax: 0, w: 2.8 }));
  drawChart($("#drvCv2"), { xmin, xmax, xticks: tk(xmin, xmax, (xmax - xmin) > 100 ? 60 : 10, v => v + "s"), axes: [{ min: 0, max: 100, ticks: tk(0, 100, 25, v => v + "%"), color: "#cfd8ea" }], series, pad: { l: 70, r: 24, t: 64 } });
}
function sev(level, title, text) { return '<div class="sumcard ' + level + '"><div class="dot"></div><div><h5>' + title + "</h5><p>" + text + "</p></div></div>"; }
function analyze(rows) {
  const out = [], st = S.st || {}, avg = (a, f) => a.length ? a.reduce((s, r) => s + f(r), 0) / a.length : null, sd = (a, f) => { if (a.length < 3) return 0; const m = avg(a, f); return Math.sqrt(avg(a, r => (f(r) - m) ** 2)); };
  const valid = rows.filter(r => r[3] > 5);
  if (rows.length < 20) return [sev("info", "ข้อมูลยังน้อย", "ต้องมีข้อมูลอย่างน้อยประมาณ 10 วินาทีขึ้นไป — กด REC ที่แท็บ \"ไล่รถ\" แล้วขับหรือเร่งเครื่องตามปกติ จากนั้นกด หยุด")];
  const wot = valid.filter(r => r[2] >= 70 && r[1] > 3000), cru = valid.filter(r => r[2] >= 5 && r[2] <= 35 && r[1] >= 2000 && r[1] <= 6000), idl = valid.filter(r => r[1] >= 900 && r[1] <= 2200 && r[2] < 6);
  if (wot.length >= 3) { const a = avg(wot, r => r[3]); out.push(a > 13.8 ? sev("bad", "เปิดคันเร่งมาก: ผสมบาง (AF " + a.toFixed(1) + ")", "ช่วงคันเร่ง ≥70% ผสมบางกว่าเป้าหมาย 12.2–13.2 เสี่ยงร้อน/น็อค/กำลังตก ควรเติมน้ำมันที่ช่วงรอบนี้ หรือตรวจรั่วอากาศ/หัวฉีด/ปั๊ม") :
    a < 11.5 ? sev("warn", "เปิดคันเร่งมาก: ผสมหนา (AF " + a.toFixed(1) + ")", "น้ำมันหนาเกินไป เปลืองและอาจทำให้รอบแรงไม่ไป/หัวเทียนดำ ลองลดน้ำมันช่วงนี้") : sev("ok", "เปิดคันเร่งมาก: AF " + a.toFixed(1) + " ปกติ", "อยู่ในช่วงที่เหมาะกับการเร่งเต็ม (ประมาณ 11.5–13.8)")); }
  else out.push(sev("info", "ยังไม่มีช่วงเร่งเต็ม", "ไม่พบข้อมูลช่วงคันเร่ง ≥70% และรอบ >3000 — ลองเร่งช่วงที่ปลอดภัยแล้วบันทึกใหม่"));
  if (cru.length >= 5) { const a = avg(cru, r => r[3]); out.push(a > 16 ? sev("bad", "ช่วงเดินทาง: บางเกิน (AF " + a.toFixed(1) + ")", "อาจมีอาการสะอึก/เร่งไม่ขึ้น/ร้อน — เช็กรั่วอากาศ ท่อไอดี และค่าน้ำมันช่วงคันเร่งน้อย") : a < 13.2 ? sev("warn", "ช่วงเดินทาง: หนา (AF " + a.toFixed(1) + ")", "ช่วงคันเร่งน้อยหนากว่าปกติ อาจเปลืองน้ำมัน") : sev("ok", "ช่วงเดินทาง: AF " + a.toFixed(1) + " ปกติ", "ผสมอยู่ในช่วงประหยัด/ลื่น (ประมาณ 13.2–16)")); }
  if (idl.length >= 5) { const s = sd(idl, r => r[3]); out.push(s > 1.2 ? sev("warn", "รอบเดินเบา: AF แกว่ง (±" + s.toFixed(1) + ")", "เดินเบาไม่นิ่ง/สะดุด — ตรวจหัวเทียน หัวฉีด รั่วอากาศ และสายเซ็นเซอร์ O2") : sev("ok", "รอบเดินเบา: นิ่งดี", "AF แกว่งเพียง ±" + s.toFixed(1))); }
  const lt = avg(rows, r => Math.abs(r[7])), sts = sd(rows, r => r[8]);
  out.push(lt > 8 ? sev("bad", "ค่าชดเชยระยะยาว (LTFT) สูง: เฉลี่ย ±" + lt.toFixed(1) + "%", "ECU ต้องชดเชยมาก แปลว่าการจ่ายน้ำมัน/อากาศผิดจากแมพ — ตรวจรั่วอากาศ หัวฉีดตัน ปั๊มอ่อน หรือรีเซ็ตค่าเรียนรู้") : lt > 4 ? sev("warn", "LTFT ค่อนข้างสูง ±" + lt.toFixed(1) + "%", "เริ่มชดเชยมากกว่าปกติ ควรติดตามต่อ") : sev("ok", "ค่าชดเชย (LTFT) ปกติ", "เฉลี่ย ±" + lt.toFixed(1) + "%"));
  if (sts > 6) out.push(sev("warn", "STFT แกว่งมาก (σ " + sts.toFixed(1) + "%)", "ค่าชดเชยระยะสั้นแกว่ง อาจเป็นเซ็นเซอร์ O2 เริ่มเสื่อม/โหมดเด้ง (ยังไม่ล็อกโหมด)"));
  const bn = rows.filter(r => r[12]).length; if (bn > rows.length * .2) out.push(sev("warn", "โหมดเด้ง " + Math.round(bn / rows.length * 100) + "% ของเวลา", "ECU ยังไม่ล็อกโหมด — ควรล็อกโหมดด่วนก่อนไล่รถเพื่อให้ผลแม่นยำ"));
  const mt = Math.max.apply(null, rows.map(r => r[4])), lim = st.tC || 110;
  out.push(mt >= lim ? sev("bad", "อุณหภูมิสูงสุด " + mt.toFixed(0) + "°C (เกินที่ตั้งเตือน " + lim + "°C)", "เครื่องร้อน — ตรวจน้ำหล่อเย็น/น้ำมันเครื่อง พัดลม และอย่าเร่งต่อเนื่อง") : mt >= lim - 12 ? sev("warn", "อุณหภูมิสูงสุด " + mt.toFixed(0) + "°C ใกล้ค่าเตือน", "ควรระวังการเร่งหนักต่อเนื่อง") : sev("ok", "อุณหภูมิสูงสุด " + mt.toFixed(0) + "°C ปกติ", "ต่ำกว่าค่าเตือน " + lim + "°C"));
  const mr = Math.max.apply(null, rows.map(r => r[1])), sr = st.sR || 9000, over = rows.filter(r => r[1] >= sr).length;
  if (over) out.push(sev("info", "รอบเกินจุดเปลี่ยนเกียร์ " + over + " ตัวอย่าง", "รอบสูงสุด " + Math.round(mr).toLocaleString("en-US") + " rpm (ตั้งเตือนไว้ที่ " + sr + ")"));
  const bmin = Math.min.apply(null, rows.map(r => r[6]).filter(v => v > 1)); if (isFinite(bmin) && bmin < cfg.battLow) out.push(sev("warn", "แบตเตอรี่ต่ำสุด " + bmin.toFixed(1) + " V", "แรงดันต่ำขณะวิ่ง ตรวจชุดชาร์จ/แบตเตอรี่"));
  if (S.dtc && S.dtc.valid && S.dtc.cur.length) out.push(sev("bad", "พบ DTC " + S.dtc.cur.length + " รายการ", S.dtc.cur.map(d => { const x = dtcInfo(d); return x.code + " " + x.desc; }).join(" , ") + " — ดูที่หน้า DTC"));
  return out;
}
function renderSummary(V) {
  const ss = sessions(); let h = analyze(V.rows).join("");
  h += '<div class="sessions"><h5>การไล่รถที่บันทึกไว้' + (V.demo ? " (กำลังแสดงข้อมูลตัวอย่างจากโหมดจำลอง)" : "") + "</h5>" + (ss.length ? ss.map(s => '<div class="srow"><div class="grow"><b>' + new Date(s.t0).toLocaleString("th-TH", { dateStyle: "short", timeStyle: "short" }) + "</b> — " + fmtDur(s.st.dur) + " นาที<small>เร็วสุด " + Math.round(s.st.maxSpd) + " km/h • " + Math.round(s.st.maxRpm) + " rpm • AF เฉลี่ย " + fx(s.st.avgAf, 1) + " • " + Math.round(s.st.maxT) + "°C</small></div>" +
    '<button class="btn sm" data-sopen="' + s.id + '">ดู</button><button class="btn sm ghost" data-scsv="' + s.id + '">CSV</button><button class="btn sm red" data-sdel="' + s.id + '">ลบ</button></div>').join("") : '<div class="note">ยังไม่มีข้อมูล — กด REC ที่แท็บ "ไล่รถ"</div>') + "</div>";
  $("#sumWrap").innerHTML = h;
}
function setDvTab(t) {
  DV.tab = t; $$("#drvTabs .tabb").forEach(b => b.classList.toggle("on", b.dataset.dv === t));
  ["run", "graph", "sum"].forEach(k => $("#dv-" + k).classList.toggle("on", k === t)); DV.sumT = 0; S.dirty = true;
}
function initDrive() {
  $$("#drvTabs .tabb").forEach(b => b.onclick = () => setDvTab(b.dataset.dv));
  $("#recPill").onclick = () => { if (Rec.on) return; if (S.link !== "on" && !cfg.sim) toast("ยังไม่ได้เชื่อมต่อเกจ — จะบันทึกเมื่อมีข้อมูล"); recStart(); };
  $("#recStop").onclick = () => { if (Rec.on) recStop(); else toast("ยังไม่ได้เริ่มบันทึก (กด REC)"); };
  buildGTgl();
  $("#gTgl").onclick = e => { const b = e.target.closest("button"); if (!b) return; DV.sel[b.dataset.g] = DV.sel[b.dataset.g] ? 0 : 1; b.classList.toggle("on"); S.dirty = true; };
  $("#sumWrap").onclick = async e => {
    const b = e.target.closest("button"); if (!b) return; const ss = sessions();
    if (b.dataset.sopen) { DV.viewId = +b.dataset.sopen; DV.sumT = 0; toast("แสดงการไล่รถที่เลือก"); setDvTab("run"); }
    else if (b.dataset.scsv) { const s = ss.find(x => x.id === +b.dataset.scsv); if (s) exportCsv(s.rows, "nat-drive-" + s.id + ".csv"); }
    else if (b.dataset.sdel && await confirmBox("ลบการไล่รถนี้?", "ลบ")) { LS.set("nat.sess", JSON.stringify(ss.filter(x => x.id !== +b.dataset.sdel))); if (DV.viewId === +b.dataset.sdel) DV.viewId = null; DV.sumT = 0; S.dirty = true; }
  };
  window.onSessions = () => { DV.sumT = 0; DV.viewId = null; S.dirty = true; };
}

/* ============================================================
   ตั้งค่า
   ============================================================ */
const SETT = { ui: "ตั้งค่าการแสดงผล (UI)", log: "ตั้งค่าการเก็บข้อมูล / Log", veh: "เลือกโมเดลรถ / โปรโตคอล", conn: "การเชื่อมต่อ ECU / เกจ (Wi-Fi)", alert: "แจ้งเตือน (เตือนความร้อน/น้ำมันหนา)", about: "เกี่ยวกับแอป" };
let setSub = null;
const oh = (t, sub, right) => '<div class="opt"><div class="t">' + t + (sub ? "<small>" + sub + "</small>" : "") + '</div><div class="r">' + (right || "") + "</div></div>";
const osw = (id, on) => '<div class="sw' + (on ? " on" : "") + '" data-sw="' + id + '"></div>';
const oseg = (id, arr, cur) => '<div class="seg">' + arr.map(a => '<button data-seg="' + id + '" data-v="' + a[0] + '" class="' + (String(a[0]) === String(cur) ? "on" : "") + '">' + a[1] + "</button>").join("") + "</div>";
const ostep = (id, val, unit) => '<button class="stepbtn" data-st="' + id + '" data-d="-1">−</button><span class="val num">' + val + (unit || "") + '</span><button class="stepbtn" data-st="' + id + '" data-d="1">+</button>';
const obtn = (act, label, cls) => '<button class="btn sm ' + (cls || "") + '" data-act="' + act + '">' + label + "</button>";
const okv = (k, v) => '<div class="kv"><span>' + k + "</span><b>" + v + "</b></div>";
function fmtUp(s) { return pad2(Math.floor(s / 3600)) + ":" + pad2(Math.floor(s / 60 % 60)) + ":" + pad2(Math.floor(s % 60)); }
const GPSTXT = { off: "ปิด", ok: "ได้สัญญาณ", wait: "รอสัญญาณ…", denied: "ไม่ได้รับอนุญาต", nosupport: "ใช้ไม่ได้ในหน้าเว็บนี้ (ต้องใช้แอป)", sim: "จำลอง" };
function renderSetSub() {
  const st = S.st || {}, box = $("#setOpts"); let h = "";
  switch (setSub) {
    case "ui":
      h = oh("ความสว่างหน้าจอเกจ", "ปรับที่ตัวเกจ (บันทึกในเกจ)", '<input type="range" min="10" max="255" value="' + (st.bri || 200) + '" data-rng="bri">') +
        oh("ภาษาหน้าจอเกจ", "", oseg("lang", [[0, "English"], [1, "ไทย"]], st.lang || 0)) +
        oh("ค้างหน้าจอแอปไว้", "ไม่ให้จอมือถือดับขณะใช้งาน", osw("wake", cfg.wake)) +
        oh("เริ่มโซนสีแดงของวงรอบ", "สีของวงรอบบนหน้า Home", ostep("redStart", cfg.redStart)) +
        oh("รอบสูงสุดของวงรอบ", "", oseg("rpmMax", [[10000, "10,000"], [11000, "11,000"], [12000, "12,000"], [14000, "14,000"]], cfg.rpmMax)) +
        oh("แสดงเต็มจอ", "", obtn("fs", "เต็มจอ"));
      break;
    case "log":
      h = oh("อัตราเก็บข้อมูลขณะ REC", "ครั้งต่อวินาที", oseg("logHz", [[1, "1 Hz"], [2, "2 Hz"], [5, "5 Hz"]], cfg.logHz)) +
        oh("เวลาสูงสุดต่อรอบ", "หยุดบันทึกอัตโนมัติเมื่อครบ", oseg("logMax", [[5, "5 นาที"], [10, "10"], [20, "20"], [30, "30"]], cfg.logMax)) +
        oh("เริ่ม/หยุด REC อัตโนมัติ", "เริ่มเมื่อเครื่องติด หยุดเมื่อดับเกิน 10 วินาที", osw("autoRec", cfg.autoRec)) +
        oh("บันทึกตารางแมพ AF ที่เกจ", "เกจบันทึก AF/INJ/IGT ตามรอบ×TPS ตลอดเวลา", osw("rec", st.rec)) +
        oh("เซฟ / ล้างตารางแมพที่เกจ", "จำนวนช่องที่มีข้อมูล " + (st.cells || 0), obtn("msave", "เซฟแมพ") + obtn("mclr", "ล้างแมพ", "red")) +
        oh("การไล่รถที่เก็บในแอป", sessions().length + " รายการ", obtn("csvlast", "ส่งออก CSV", "ghost") + obtn("clrsess", "ล้างทั้งหมด", "red"));
      break;
    case "veh":
      h = oh("รุ่นรถ (วิธีอ่านอุณหภูมิเครื่อง ECT)", "เลือกให้ตรงกับรถ มีผลกับค่าอุณหภูมิ", oseg("veh", [[1, "ออโต้ (Giorno)"], [2, "ออโต้ (CTS)"], [0, "เกียร์"]], st.veh != null ? st.veh : 1)) +
        oh("โปรโตคอล", "Honda PGM-FI K-Line 10400 baud 8N1", '<b style="color:#ffd400;font-size:22px">K-Line</b>') +
        oh("เปิดอ่าน ECU", "ปิดเพื่อหยุดสื่อสาร K-Line", osw("ecuOn", st.ecuOn));
      break;
    case "conn": {
      const L = S.live, es = S.link !== "on" ? "—" : !L ? "—" : ["ปิด", "กำลังเชื่อมต่อ", "เชื่อมต่อแล้ว", "โหมดทดลอง"][L.s];
      h = oh("สถานะเกจ", S.link === "on" ? "ต่อ Wi-Fi " + (st.ssid || "NAT-GAUGE") + " แล้ว" : "ยังไม่ได้เชื่อมต่อ", '<b style="color:' + (S.link === "on" ? "#2cf53a" : "#ff3b3b") + ';font-size:24px">' + (cfg.sim ? "จำลอง" : S.link === "on" ? "ONLINE" : "OFFLINE") + "</b>") +
        oh("สถานะ ECU", "จำนวนมือถือที่ต่อเกจ: " + (st.cl != null ? st.cl : "--"), '<b style="color:#ffd400;font-size:24px">' + es + "</b>") +
        oh("ที่อยู่เกจ (IP)", "ค่าเริ่มต้น 192.168.4.1 — Wi-Fi: NAT-GAUGE", '<input type="text" id="ipIn" inputmode="decimal" autocomplete="off" autocapitalize="off" spellcheck="false" placeholder="192.168.4.1" value="' + (cfg.ip || "") + '">' + obtn("reconn", "เชื่อมต่อใหม่")) +
        oh("ต่อ ECU ใหม่", "เริ่มเซสชัน K-Line อีกครั้ง", obtn("ecure", "ต่อ ECU ใหม่")) +
        oh("ใช้ GPS มือถือวัดความเร็ว", "สถานะ: " + (GPSTXT[S.gps.state] || "--"), osw("gps", cfg.gps)) +
        oh("แหล่งความเร็วบนหน้าจอเกจ", "แอปใช้ GPS มือถือเสมอ", oseg("spd", [[0, "อัตโนมัติ"], [1, "ECU"], [2, "มือถือ"]], st.spd || 0)) +
        oh("โหมดจำลองในแอป", "ดูหน้าตาแอปโดยไม่ต้องต่อเกจ", osw("sim", cfg.sim));
    } break;
    case "alert":
      h = oh("เตือนเครื่องร้อน", "เกจเตือนที่จอด้วย", osw("tOn", st.tOn)) + oh("อุณหภูมิที่เตือน", "", ostep("tC", st.tC != null ? st.tC : 110, "°C")) +
        oh("เตือนเปลี่ยนเกียร์", "", osw("sOn", st.sOn)) + oh("รอบที่เตือน", "", ostep("sR", st.sR != null ? st.sR : 9000)) +
        oh("เตือนผสมบาง (AF สูง)", "ตอนคันเร่ง ≥60% ในแอป", osw("afLeanOn", cfg.afLeanOn)) + oh("AF บางกว่า", "", ostep("afLean", cfg.afLean.toFixed(1))) +
        oh("เตือนน้ำมันหนา (AF ต่ำ)", "", osw("afRichOn", cfg.afRichOn)) + oh("AF หนากว่า", "", ostep("afRich", cfg.afRich.toFixed(1))) +
        oh("เตือนแบตเตอรี่ต่ำ", "", osw("battOn", cfg.battOn)) + oh("แรงดันต่ำกว่า", "", ostep("battLow", cfg.battLow.toFixed(1), " V")) +
        oh("สั่นเมื่อเตือน", "", osw("vib", cfg.vib)) + oh("เสียงบี๊บเมื่อเตือน", "", osw("beep", cfg.beep)) + oh("ทดสอบการแจ้งเตือน", "", obtn("testal", "ทดสอบ"));
      break;
    case "about":
      h = '<div class="about"><svg class="logo" style="height:64px" viewBox="0 0 270 52">' + $(".logo").innerHTML + '</svg><div style="font-size:24px;font-weight:700">NAT Smart Gauge</div><div class="note">เวอร์ชันแอป 2.0.0 — เกจส่งเฉพาะค่า หน้าจอวาดบนมือถือ</div></div>' +
        '<div class="box">' + okv("รหัส ECU", (st.id || "--") + (st.mdl ? "  (" + st.mdl + ")" : "")) + okv("จำนวนแฟลช ECU", st.fl >= 0 && st.fl != null ? st.fl : "--") + okv("อัตราอ่าน ECU", st.rate != null ? fx(st.rate, 1) + " Hz" : "--") + okv("ข้อผิดพลาดการอ่าน", st.err != null ? st.err : "--") +
        okv("หน่วยความจำว่างของเกจ", st.heap ? Math.round(st.heap / 1024) + " KB" : "--") + okv("เกจเปิดมานาน", st.up != null ? fmtUp(st.up) : "--") + okv("Wi-Fi เกจ", st.ssid || "--") + okv("ตัวอย่างแมพที่เกจ", st.pts != null ? st.pts : "--") + "</div>" +
        '<div class="note">ค่า MAP / IAT / ความเร็วจาก ECU แสดงเมื่อเกจส่งมา; ความเร็วบนแอปใช้ GPS มือถือ</div>';
      break;
  }
  if (box._h !== h) { box.innerHTML = h; box._h = h; injectIcons(box); }
}
function openSet(k) {
  setSub = k; $("#setList").style.display = k ? "none" : "flex"; $("#setOpts").style.display = k ? "flex" : "none";
  $("#setOpts")._h = null; if (k) renderSetSub(); updateTitle(); S.dirty = true;
}
const STEPS = { redStart: [500, 3000, null], tC: [1, 60, 150], sR: [100, 3000, 12000], afLean: [.5, 13, 20], afRich: [.5, 8, 13], battLow: [.2, 9, 13] };
function initSettings() {
  $$("[data-set]").forEach(b => b.onclick = () => openSet(b.dataset.set));
  const box = $("#setOpts");
  box.addEventListener("click", async e => {
    const t = e.target.closest("[data-sw],[data-seg],[data-st],[data-act]"); if (!t) return;
    if (t.dataset.sw) {
      const k = t.dataset.sw, G = ["rec", "tOn", "sOn", "ecuOn"];
      if (G.includes(k)) { const nv = S.st[k] ? 0 : 1; S.st[k] = nv; send("P " + (k === "ecuOn" ? "ecu" : k) + " " + nv); }
      else { cfg[k] = !cfg[k]; saveCfg(); if (k === "wake") wakeKick(); if (k === "gps") { cfg.gps ? gpsKick() : gpsStop(); } if (k === "sim") { connect(); } }
    } else if (t.dataset.seg) {
      const k = t.dataset.seg, v = +t.dataset.v;
      if (["lang", "veh", "spd"].includes(k)) gset(k, v); else { cfg[k] = v; saveCfg(); if (k === "rpmMax") { buildDial(); } }
    } else if (t.dataset.st) {
      const k = t.dataset.st, d = +t.dataset.d, sp = STEPS[k], isG = ["tC", "sR"].includes(k), cur = isG ? (S.st[k] || 0) : cfg[k], mx = sp[2] == null ? cfg.rpmMax : sp[2];
      const nv = clamp(+(cur + d * sp[0]).toFixed(2), sp[1], mx);
      if (isG) gset(k, nv); else { cfg[k] = nv; saveCfg(); if (k === "redStart") buildDial(); }
    } else if (t.dataset.act) {
      const a = t.dataset.act;
      if (a === "fs") { const d = document.documentElement; try { (d.requestFullscreen || d.webkitRequestFullscreen).call(d); } catch (x) {} }
      else if (a === "msave") { send("P ms 1"); toast("สั่งเกจเซฟแมพแล้ว"); }
      else if (a === "mclr") { if (await confirmBox("ล้างตารางแมพที่เกจบันทึกไว้ทั้งหมด?", "ล้างแมพ")) { gset("mc", 1); toast("ล้างแมพแล้ว"); } }
      else if (a === "csvlast") { const v = driveView(); if (v.rows.length) exportCsv(v.rows); else toast("ยังไม่มีข้อมูลไล่รถ"); }
      else if (a === "clrsess") { if (await confirmBox("ลบการไล่รถที่เก็บไว้ทั้งหมด?", "ลบทั้งหมด")) { LS.del("nat.sess"); DV.viewId = null; toast("ลบแล้ว"); } }
      else if (a === "reconn") { cfg.ip = ($("#ipIn").value || "").trim(); saveCfg(); connect(); toast("กำลังเชื่อมต่อใหม่…"); }
      else if (a === "ecure") { if (S.link === "on") { send("C n"); toast("สั่งต่อ ECU ใหม่"); } else toast("ยังไม่ได้เชื่อมต่อเกจ"); }
      else if (a === "testal") { const o = { s: 3, rpm: 9500, tps: 70, eot: 118, bat: 13, lt: 1, st: 1, md: 1, ta: 1, sa: 1, bn: 0, af: 13, o2: .5, spk: 20, inj: 3, duty: 10, tv: 3 }; alertCheck(o, nowMs()); setTimeout(() => { $("#alertbar").innerHTML = ""; $("#alertbar").style.display = "none"; AL.act = {}; }, 2500); }
    }
    $("#setOpts")._h = null; renderSetSub(); S.dirty = true;
  });
  box.addEventListener("change", e => { const r = e.target.dataset.rng; if (r) gset(r, +e.target.value); });
  window.onStatus = () => { if (S.page === "settings" && setSub && !(document.activeElement && document.activeElement.tagName === "INPUT")) renderSetSub(); S.dirty = true; };
}

/* ============================================================
   การนำทาง + วาดหน้าจอ
   ============================================================ */
const TITLES = { home: "", afmap: "ตารางเก็บค่า AF รายละเอียด", dtc: "DTC และสถานะเซ็นเซอร์", sensors: "Sensors และข้อมูลเครื่อง", drive: "ไล่รถตามมอก & วิเคราะห์อาการ", settings: "ตั้งค่าต่างๆ" };
function updateTitle() { $("#ttl").textContent = S.page === "settings" && setSub ? SETT[setSub] : TITLES[S.page]; }
function go(p) {
  if (p === S.page && p === "settings" && setSub) { openSet(null); return; }
  S.page = p; document.body.dataset.page = p;
  $$(".view").forEach(v => v.classList.toggle("on", v.id === "v-" + p));
  $$("#nav .nb").forEach(b => b.classList.toggle("on", b.dataset.go === p));
  if (p === "settings") openSet(null);
  updateTitle();
  if (p === "afmap") { buildAfTableIfNeeded(); setAfTab(AFS.tab); send("Q m"); }
  if (p === "dtc") send("Q d");
  S.dirty = true; setTimeout(() => { S.dirty = true; }, 60);
}
function render() {
  const now = new Date(); put("clock", pad2(now.getHours()) + ":" + pad2(now.getMinutes()));
  switch (S.page) {
    case "home": renderHome(); break;
    case "afmap": renderAf(); break;
    case "dtc": renderDtc(); break;
    case "sensors": renderSensors(); break;
    case "drive": renderDrive(); break;
  }
  if (S.page !== "dtc") renderDtcList();
  if (S.page !== "home") renderHomeStatusOnly();
}
function renderHomeStatusOnly() { /* ป้ายตัวเลข DTC ถูกอัปเดตใน renderDtcList */ }
let lastR = 0;
function loop(t) { requestAnimationFrame(loop); if (t - lastR < 45) return; if (!S.dirty && t - lastR < 400) return; lastR = t; S.dirty = false; try { render(); } catch (e) { console.error(e); } }

/* ---------- เริ่มระบบ ---------- */
injectIcons(document);
layout();
buildDial(); initAf(); initDtc(); initDrive(); initSettings();
$$("[data-go]").forEach(b => b.onclick = () => go(b.dataset.go));
$("#btnBack").onclick = () => { if (S.page === "settings" && setSub) openSet(null); else go("home"); };
window.onRelayout = () => { S.dirty = true; setTimeout(() => { S.dirty = true; }, 80); };
go(QS.get("page") || "home");
if (QS.get("sub")) openSet(QS.get("sub"));
if (QS.get("tab") && S.page === "afmap") setAfTab(QS.get("tab"));
if (QS.get("dv")) setDvTab(QS.get("dv"));
if (QS.get("dt")) setDtTab(QS.get("dt"));
connect(); wakeKick(); gpsKick();
requestAnimationFrame(loop);
window.NAT = { S, cfg, go, onMsg, simLive };
