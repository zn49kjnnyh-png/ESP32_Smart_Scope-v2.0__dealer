/*
 * ESP32 智能瞄具 —— 网页模拟器
 * 布局、字模、按键逻辑与弹道模型均按固件源码 1:1 复刻。
 * 字模数据来自 assets.js（由 tools/build_sim.py 从源码提取）。
 */
(() => {
  'use strict';

  const W = 128, H = 64;
  const { ascii: ASCII_FONT, cjk: CJK, pig: PIG_HEX, meme: MEME_HEX } = window.SIM_DATA;

  /* ============================ 显示层 ============================ */

  const canvas = document.getElementById('oled');
  const ctx = canvas.getContext('2d');
  const img = ctx.createImageData(W, H);
  const buf = new Uint8Array(W * H);
  // 直视屏幕的小画面：光路经镜片反射会左右镜像，故把 buf 水平翻转后单独输出
  const rawCanvas = document.getElementById('oled_raw');
  const rawCtx = rawCanvas ? rawCanvas.getContext('2d') : null;
  const rawImg = rawCtx ? rawCtx.createImageData(W, H) : null;
  const HEX2BYTES = (hex) => {
    const out = new Uint8Array(hex.length / 2);
    for (let i = 0; i < out.length; i++) out[i] = parseInt(hex.substr(i * 2, 2), 16);
    return out;
  };

  const uiWipe = { lastEnter: 0, phase: 0, t0: 0, from: null, to: null };

  const UI = { press: 0, pressTarget: 0, pressVel: 0, slide: 1, slideVel: 0, slideDir: 0, lastMode: null,
             sel: null, selTarget: 0, selVel: 0, selDir: 0, selLead: 0, selSuppress: false,
             selW: 0, selWTarget: 0, selWFrom: 0, selWStart: 0, selWDur: 180, selHasWidth: false,
             over: 0, overTarget: 0, overVel: 0 };

  const ROLL = [];
  window.NOROLL = new URLSearchParams(location.search).has('noroll');
  window.DEBUGPIX = new URLSearchParams(location.search).has('debugpix');

  const GFX = {
    clear() { buf.fill(0); },
    shift(dx) {
      if (!dx) return;
      const src = Uint8Array.from(buf);
      for (let y = 0; y < 64; y++) {
        for (let x = 0; x < W; x++) {
          const sx = x - dx;
          buf[y * W + x] = (sx >= 0 && sx < W) ? src[y * W + sx] : 0;
        }
      }
    },
    clip: null,
    px(x, y, c = 1) {
      x |= 0; y |= 0;
      if (x < 0 || y < 0 || x >= W || y >= H) return;
      if (GFX.clip && (y < GFX.clip[0] || y >= GFX.clip[1])) return;
      buf[y * W + x] = c;
    },
    fillRect(x, y, w, h, c = 1) {
      for (let j = 0; j < h; j++) for (let i = 0; i < w; i++) GFX.px(x + i, y + j, c);
    },
    xorRoundRect(x, y, w, h, r) {
      const rr = Math.max(0, Math.min(r, Math.floor(Math.min(w, h) / 2)));
      for (let j = 0; j < h; j++) {
        const py = y + j;
        if (py < 0 || py >= H) continue;
        for (let i = 0; i < w; i++) {
          const px = x + i;
          if (px < 0 || px >= W) continue;
          const dx = Math.max(0, rr - i, i - (w - rr - 1));
          const dy = Math.max(0, rr - j, j - (h - rr - 1));
          if (dx * dx + dy * dy > rr * rr) continue;
          buf[py * W + px] ^= 1;
        }
      }
    },
    roundRect(x, y, w, h, r, c = 1) {
      const rr = Math.max(0, Math.min(r, Math.floor(Math.min(w, h) / 2)));
      for (let j = 0; j < h; j++) {
        for (let i = 0; i < w; i++) {
          const dx = Math.max(0, rr - i, i - (w - rr - 1));
          const dy = Math.max(0, rr - j, j - (h - rr - 1));
          if (dx * dx + dy * dy > rr * rr) continue;
          const inner = (i > 0 && j > 0 && i < w - 1 && j < h - 1);
          if (!inner) { GFX.px(x + i, y + j, c); continue; }
          const idx = Math.max(0, rr - (i - 1), (i + 1) - (w - rr - 1));
          const idy = Math.max(0, rr - (j - 1), (j + 1) - (h - rr - 1));
          if (idx * idx + idy * idy > rr * rr) GFX.px(x + i, y + j, c);
        }
      }
    },
    fillRoundRect(x, y, w, h, r, c = 1) {
      const rr = Math.max(0, Math.min(r, Math.floor(Math.min(w, h) / 2)));
      for (let j = 0; j < h; j++) {
        for (let i = 0; i < w; i++) {
          const dx = Math.max(0, rr - i, i - (w - rr - 1));
          const dy = Math.max(0, rr - j, j - (h - rr - 1));
          if (dx * dx + dy * dy <= rr * rr) GFX.px(x + i, y + j, c);
        }
      }
    },
    hline(x, y, w, c = 1) { for (let i = 0; i < w; i++) GFX.px(x + i, y, c); },
    vline(x, y, h, c = 1) { for (let j = 0; j < h; j++) GFX.px(x, y + j, c); },
    line(x0, y0, x1, y1, c = 1) {
      // Adafruit_GFX::writeLine 的等价实现
      let steep = Math.abs(y1 - y0) > Math.abs(x1 - x0);
      if (steep) { [x0, y0] = [y0, x0]; [x1, y1] = [y1, x1]; }
      if (x0 > x1) { [x0, x1] = [x1, x0]; [y0, y1] = [y1, y0]; }
      const dx = x1 - x0;
      const dy = Math.abs(y1 - y0);
      let err = dx / 2;
      const ystep = y0 < y1 ? 1 : -1;
      for (; x0 <= x1; x0++) {
        steep ? GFX.px(y0, x0, c) : GFX.px(x0, y0, c);
        err -= dy;
        if (err < 0) { y0 += ystep; err += dx; }
      }
    },
    circle(cx, cy, r, c = 1) {
      let f = 1 - r, ddFx = 1, ddFy = -2 * r, x = 0, y = r;
      GFX.px(cx, cy + r, c); GFX.px(cx, cy - r, c);
      GFX.px(cx + r, cy, c); GFX.px(cx - r, cy, c);
      while (x < y) {
        if (f >= 0) { y--; ddFy += 2; f += ddFy; }
        x++; ddFx += 2; f += ddFx;
        GFX.px(cx + x, cy + y, c); GFX.px(cx - x, cy + y, c);
        GFX.px(cx + x, cy - y, c); GFX.px(cx - x, cy - y, c);
        GFX.px(cx + y, cy + x, c); GFX.px(cx - y, cy + x, c);
        GFX.px(cx + y, cy - x, c); GFX.px(cx - y, cy - x, c);
      }
    },
    bitmap(x, y, data, w, h, c = 1) {
      const stride = (w + 7) >> 3;
      for (let j = 0; j < h; j++) {
        for (let i = 0; i < w; i++) {
          const byte = data[j * stride + (i >> 3)];
          if (byte & (0x80 >> (i & 7))) GFX.px(x + i, y + j, c);
        }
      }
    },
    /* ASCII：内置 5x7，宽 6（与 drawCN 一致） */
    ascii(x, y, code, c = 1) {
      const g = HEX2BYTES(ASCII_FONT[code] || ASCII_FONT[32]);
      for (let i = 0; i < 5; i++) {
        let line = g[i];
        for (let j = 0; j < 8; j++) {
          if (line & 1) GFX.px(x + i, y + j, c);
          line >>= 1;
        }
      }
    },
    cjk(x, y, hex, c = 1) {
      const g = HEX2BYTES(hex);
      for (let row = 0; row < 16; row++) {
        const hi = g[row * 2], lo = g[row * 2 + 1];
        for (let col = 0; col < 16; col++) {
          const bit = col < 8 ? (hi >> (7 - col)) & 1 : (lo >> (15 - col)) & 1;
          if (bit) GFX.px(x + col, y + row, c);
        }
      }
    },
    /* 中英混排，等价于 cjk_text.cpp 的 drawCN() */
    text(x, y, str, c = 1) {
      let cx = x;
      for (const ch of str) {
        const code = ch.codePointAt(0);
        if (code < 0x80 || code === 0xF7) {
          GFX.ascii(cx, y + 5, code & 0xFF, c);
          cx += 6;
        } else if (CJK[ch]) {
          GFX.cjk(cx, y, CJK[ch], c);
          cx += 16;
        } else {
          cx += 16; // 字库缺字：留空（与固件一致）
        }
      }
      return cx - x;
    },
    textWidth(str) {
      let w = 0;
      for (const ch of str) {
        const code = ch.codePointAt(0);
        w += (code < 0x80 || code === 0xF7) ? 6 : 16;
      }
      return w;
    },
    rightText(right, y, str, c = 1) { GFX.text(right - GFX.textWidth(str), y, str, c); },
    /* 严格 y 对齐的 ASCII（主显示 HUD 用，与 display->print 行为一致） */
    asciiText(x, y, str, c = 1) {
      let cx = x;
      for (const ch of str) { GFX.ascii(cx, y, ch.charCodeAt(0) & 0xFF, c); cx += 6; }
      return cx - x;
    },
    asciiRight(right, y, str, c = 1) { GFX.asciiText(right - str.length * 6, y, str, c); },
    rollText(slot, x, y, text, right = true) {
      GFX.text(right ? x - GFX.textWidth(text) : x, y, text, 1);
    },
    scrollbar(x, y0, h, offset, visible, total) {
      if (total <= visible || h <= 4) return;
      for (let i = 0; i < h; i += 3) GFX.px(x + 1, y0 + i, 1);
      let thumbH = Math.max(6, Math.min(h, Math.floor(h * visible / total)));
      const range = total - visible;
      const top = range > 0 ? y0 + Math.floor((h - thumbH) * offset / range) : y0;
      GFX.fillRect(x, top, 3, thumbH, 1);
    },
    fadeEdges(x0, y0, w, h) {
      const bayer = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]];
      const fade = 4;
      for (let i = 0; i < w; i++) {
        const dist = Math.min(i, w - 1 - i);
        if (dist >= fade) continue;
        const keep = Math.floor(dist * 16 / fade);
        for (let j = 0; j < h; j++) {
          const px = x0 + i, py = y0 + j;
          if (px < 0 || px >= W || py < 0 || py >= H) continue;
          if (bayer[px & 3][py & 3] >= keep) buf[py * W + px] = 0;
        }
      }
    },
    flush() {
      for (let i = 0; i < buf.length; i++) {
        const on = buf[i] ? 255 : 0;
        img.data[i * 4] = on ? 216 : 0;
        img.data[i * 4 + 1] = on ? 248 : 0;
        img.data[i * 4 + 2] = on ? 238 : 0;
        img.data[i * 4 + 3] = 255;
      }
      ctx.putImageData(img, 0, 0);
      if (rawCtx) {
        // 左右镜像：列 x -> W-1-x，逐行复制
        for (let y = 0; y < H; y++) {
          for (let x = 0; x < W; x++) {
            const src = buf[y * W + x];
            const di = (y * W + (W - 1 - x)) * 4;
            rawImg.data[di] = src ? 216 : 0;
            rawImg.data[di + 1] = src ? 248 : 0;
            rawImg.data[di + 2] = src ? 238 : 0;
            rawImg.data[di + 3] = 255;
          }
        }
        rawCtx.putImageData(rawImg, 0, 0);
      }
    },
  };

  /* ============================ 配置（模拟 EEPROM） ============================ */

  const STORE_KEY = 'smartscope-sim-v1';

  function defaultPreset(n) {
    return {
      name: '预设' + n,
      crosshair: 0,
      arcMode: 0,
      tiltMode: false,
      ammoCap: 30,
      rangeMode: 'single',
      bulletVelocity: 50,
      mountX: 0,
      mountY: 0,
      compassEnabled: true,
      compassZero: 0,
      calib: { isCalibrated: false, points: 0, px5: 0, px10: 0, px15: 0 },
      calibFoam: { isCalibrated: false, points: 0, px5: 0, px10: 0, px15: 0 },
      quickZero: { enabled: false, pxY: 0, pxX: 0, refD: 0 },
    };
  }

  const cfg = {
    active: 0,
    presets: [defaultPreset(1), defaultPreset(2), defaultPreset(3)],
    ammoType: 0,          // 0 水弹 / 1 软弹
    contrastIdx: 2,       // 对比度档位 0~4，默认 2 = 出厂值
    foamMass: 1.0,
    mpuCalibrated: false,
  };

  function loadCfg() {
    try {
      const raw = localStorage.getItem(STORE_KEY);
      if (!raw) return;
      const saved = JSON.parse(raw);
      cfg.active = saved.active ?? 0;
      cfg.ammoType = saved.ammoType ?? 0;
      cfg.foamMass = saved.foamMass ?? 1.0;
      cfg.mpuCalibrated = !!saved.mpuCalibrated;
      cfg.contrastIdx = saved.contrastIdx ?? 2;
      if (Array.isArray(saved.presets)) {
        saved.presets.forEach((p, i) => { if (i < 3) cfg.presets[i] = Object.assign(defaultPreset(i + 1), p); });
      }
    } catch (e) { /* 忽略损坏数据 */ }
  }
  function saveCfg() {
    try { localStorage.setItem(STORE_KEY, JSON.stringify(cfg)); } catch (e) { /* 忽略 */ }
  }
  const preset = () => cfg.presets[cfg.active];
  const calibOf = (p) => (cfg.ammoType === 1 ? p.calibFoam : p.calib);
  const CONTRAST_FILTER = [0.45, 0.7, 1.0, 1.25, 1.45];
  function applyContrast() {
    const b = CONTRAST_FILTER[cfg.contrastIdx] ?? 1.0;
    canvas.style.filter = `drop-shadow(0 0 6px rgba(79,209,197,.35)) brightness(${b})`;
  }

  /* ============================ 运行时状态 ============================ */

  const MODES = {
    MAIN: 'MAIN', MENU: 'MENU', CROSSHAIR: 'CROSSHAIR', ARC: 'ARC', SENSOR: 'SENSOR',
    AMMO: 'AMMO', PRESET: 'PRESET', RANGE: 'RANGE', BALCAL: 'BALCAL',
    AMMOTYPE: 'AMMOTYPE', DISPLAY: 'DISPLAY', MOUNT: 'MOUNT', COMPASS: 'COMPASS', SELFTEST: 'SELFTEST',
  };

  const rt = {
    power: false,
    mode: MODES.MAIN,
    bootHoldEnter: false,
    menu: { idx: 0, scroll: 0, depth: 1 },
    exitIdx: 0,
    crosshair: { field: 0, type: 0 },
    arc: { field: 0, mode: 0, tilt: false },
    sensor: { field: 0, progress: 0, state: 'idle' },  // idle | cal | done
    ammo: { field: 0, cap: 30, status: 'idle', vibPeak: 0 },
    preset: { field: 0, scroll: 0 },
    range: { field: 0, mode: 'single' },
    balcal: { field: 0, adjusting: false, qzMode: false, pointIdx: 0, deltaX: 0, deltaY: 0, done: false, recorded: [null, null, null] },
    ammoType: { field: 0, scroll: 0, type: 0, velocity: 50, mass: 1.0 },
    displayCfg: { field: 0, idx: 2 },
    mount: { field: 0, adjusting: false, x: 0, y: 0 },
    compass: { field: 0, scroll: 0, enabled: true, zero: 0, adjusting: false },
    sensors: { distance: 12.5, wind: 0, windDir: 90, roll: 0, heading: 218, vib: 0.4 },
    blink: { on: true, t: 0 },
  };
  const alerts = [];
  function log(line) {
    alerts.push(line);
    if (alerts.length > 60) alerts.shift();
    const el = document.getElementById('log');
    if (el) el.textContent = alerts.join('\n');
  }

  const MENU_ITEMS = [
    { t: '准星设置', go: MODES.CROSSHAIR },
    { t: '弹道点设置', go: MODES.ARC },
    { t: '传感器校准', go: MODES.SENSOR },
    { t: '弹药计数', go: MODES.AMMO },
    { t: '预设管理', go: MODES.PRESET },
    { t: '测距仪', go: MODES.RANGE },
    { t: '弹道校准', go: MODES.BALCAL },
    { t: '弹种设置', go: MODES.AMMOTYPE },
    { t: '显示设置', go: MODES.DISPLAY },
    { t: '安装角度', go: MODES.MOUNT },
    { t: '电子罗盘', go: MODES.COMPASS },
    { t: '系统自检', go: MODES.SELFTEST },
    { t: '退出', sub: 'EXIT' },
  ];
  const EXIT_ITEMS = [{ t: '否' }, { t: '是' }];
  const ITEMS_PER_PAGE = 3;

  /* ============================ 弹道模型 ============================ */

  const CONST = {
    G: 9.80665, MOA: 3437.75,
    PX_PER_RAD_WATER: 12.0, PX_PER_RAD_FOAM: 48.0,
    FOAM_D: 0.013, FOAM_CD: 0.60, RHO: 1.225,
    FOAM_MASS_MIN: 0.8, FOAM_MASS_MAX: 1.5, FOAM_MIN_V: 2.0, FOAM_MAX_RANGE: 60,
    FOAM_WIND_FOLLOW: 0.85, TILT_SCALE: 1.0,
  };

  // 水弹：三点像素校准插值 / 外推
  function waterPixelOffsetY(distance, calib) {
    if (!calib.isCalibrated || calib.points < 3) return 0;
    const d = Math.trunc(distance);
    if (d <= 5) return Math.trunc(calib.px5 * (d / 5));
    if (d <= 10) {
      const r = (d - 5) / 5;
      return calib.px5 + Math.trunc((calib.px10 - calib.px5) * r);
    }
    if (d <= 15) {
      const r = (d - 10) / 5;
      return calib.px10 + Math.trunc((calib.px15 - calib.px10) * r);
    }
    const r = (d - 15) / 5;
    return calib.px15 + Math.trunc((calib.px15 - calib.px10) * r);
  }

  // 水弹：匀速假设下的横向风偏
  function waterYaw(distance, velocity, windSpeed, windDirDeg) {
    if (windSpeed <= 0.5 || velocity <= 0) return 0;
    const t = distance / velocity;
    const cross = -windSpeed * Math.sin(windDirDeg * Math.PI / 180);
    const drift = cross * t * 0.5;
    return Math.atan2(drift, distance);
  }

  function foamDragFactor(massG) {
    const m = Math.min(Math.max(massG, CONST.FOAM_MASS_MIN), CONST.FOAM_MASS_MAX) / 1000;
    const A = Math.PI * CONST.FOAM_D * CONST.FOAM_D / 4;
    return 0.5 * CONST.RHO * CONST.FOAM_CD * A / m;
  }

  // 软弹：二次阻力解析解
  function foamSolve(distance, v0, massG, windSpeed, windDirDeg) {
    const out = { valid: false, drop: 0, pitch: 0, yaw: 0, t: 0, impact: 0, k: 0 };
    if (!(distance > 0) || distance > CONST.FOAM_MAX_RANGE || !(v0 > 0)) return out;
    const k = foamDragFactor(massG);
    out.k = k;
    const kx = k * distance;
    if (kx > 6) return out;
    const impact = v0 * Math.exp(-kx);
    if (impact < CONST.FOAM_MIN_V) return out;
    const t = (Math.exp(kx) - 1) / (k * v0);
    if (!(t > 0) || t > 30) return out;
    const drop = 0.5 * CONST.G * t * t;
    const cross = -windSpeed * Math.sin(windDirDeg * Math.PI / 180);
    const drift = cross * CONST.FOAM_WIND_FOLLOW * t;
    out.drop = drop; out.t = t; out.impact = impact;
    out.pitch = Math.atan(drop / distance);
    out.yaw = Math.atan(drift / distance);
    out.valid = true;
    return out;
  }

  function calibrateFoamPixels(distance, modelPx, v0, massG, pxPerRad, measured) {
    const ref = [5, 10, 15];
    const delta = [];
    for (let i = 0; i < 3; i++) {
      const s = foamSolve(ref[i], v0, massG, 0, 0);
      if (!s.valid) return modelPx;
      delta.push(measured[i] - s.pitch * pxPerRad);
    }
    let correction;
    if (distance <= 5) correction = delta[0] * (distance / 5);
    else if (distance <= 10) correction = delta[0] + (delta[1] - delta[0]) * ((distance - 5) / 5);
    else if (distance <= 15) correction = delta[1] + (delta[2] - delta[1]) * ((distance - 10) / 5);
    else correction = delta[2] + ((delta[2] - delta[1]) / 5) * (distance - 15);
    return modelPx + correction;
  }

  function dropPointDeltas(distance, p) {
    let dx = 0, dy = 0;
    if (cfg.ammoType === 1) {
      const s = foamSolve(distance, p.bulletVelocity, cfg.foamMass, rt.sensors.wind, rt.sensors.windDir);
      if (s.valid) {
        let modelPx = s.pitch * CONST.PX_PER_RAD_FOAM;
        const fc = p.calibFoam;
        if (fc && fc.isCalibrated) {
          modelPx = calibrateFoamPixels(distance, modelPx, p.bulletVelocity, cfg.foamMass,
            CONST.PX_PER_RAD_FOAM, [fc.px5, fc.px10, fc.px15]);
        }
        dy = modelPx;
        dx = s.yaw * CONST.PX_PER_RAD_FOAM;
      } else {
        dy = waterPixelOffsetY(distance, p.calib);
        dx = waterYaw(distance, p.bulletVelocity, rt.sensors.wind, rt.sensors.windDir) * CONST.PX_PER_RAD_WATER;
      }
    } else {
      dy = waterPixelOffsetY(distance, p.calib);
      dx = waterYaw(distance, p.bulletVelocity, rt.sensors.wind, rt.sensors.windDir) * CONST.PX_PER_RAD_WATER;
    }
    if (p.tiltMode) {
      dx += rt.sensors.roll * CONST.TILT_SCALE * CONST.PX_PER_RAD_WATER * Math.PI / 180;
    }
    if (p.quickZero && p.quickZero.enabled) { dy += p.quickZero.pxY; dx += p.quickZero.pxX; }
    dy = Math.max(-30, Math.min(30, dy));
    dx = Math.max(-62, Math.min(62, dx));
    return { dx, dy };
  }

  /* ============================ 公共绘制 ============================ */

  function header(title) {
    GFX.text(5, 0, title, 1);
  }

  function pressInset() { return Math.min(2, Math.round(UI.press * 2)); }
  function pressOffset() { return UI.press > 0.55 ? 1 : 0; }

  function rowBg(y, selected) {
    if (selected) selectTarget(y);
    return 1;   // 文字始终白色，反白由异或选框完成
  }

  function selectTarget(rowY) {
    UI.selSuppress = false;
    const center = rowY + 8;
    if (UI.sel === null) {
      UI.sel = center; UI.selTarget = center; UI.selVel = 0; UI.selLead = 0;
      if (UI.selHasWidth) { UI.selW = UI.selWTarget; UI.selWFrom = UI.selWTarget; }
      return;
    }
    if (center !== UI.selTarget) {
      UI.selDir = center > UI.selTarget ? 1 : -1;
      UI.selLead = 1.5;
      UI.selTarget = center;
    }
  }

  function selectReset(rowY) {
    UI.selSuppress = false;
    const center = rowY + 8;
    UI.sel = center; UI.selTarget = center; UI.selVel = 0; UI.selDir = 0; UI.selLead = 0;
    if (UI.selHasWidth) { UI.selW = UI.selWTarget; UI.selWFrom = UI.selWTarget; }
  }

  function selectSuppress(on) { UI.selSuppress = on; }

  function selectWidth(px) {
    UI.selHasWidth = true;
    if (UI.sel === null || UI.selW <= 0) {
      UI.selWTarget = px; UI.selW = px; UI.selWFrom = px;
      return;
    }
    if (px !== UI.selWTarget) {
      UI.selWFrom = UI.selW;
      UI.selWTarget = px;
      UI.selWStart = performance.now();
    }
  }

  function drawSelection() {
    if (UI.sel === null || UI.selSuppress) return;
    let a = UI.sel, b = UI.selTarget;
    if (a > b) { const t = a; a = b; b = t; }
    let top = a - 8, bottom = b + 8;
    if (UI.selDir > 0) bottom += UI.selLead;
    else if (UI.selDir < 0) top -= UI.selLead;
    let y = Math.round(top) + pressOffset();
    let h = Math.max(16, Math.round(bottom - top));
    if (y < 16) { h -= (16 - y); y = 16; }
    if (y < 0) { h += y; y = 0; }
    if (y + h > 64) h = 64 - y;
    const inset = pressInset();
    const fullW = W - inset * 2 - 11;
    let w = fullW;
    if (UI.selHasWidth) {
      w = Math.max(16, Math.min(fullW, Math.round(UI.selW)));
    }
    GFX.xorRoundRect(inset, y, w, h, 4);
  }

  function scrollArrows(startIdx, endIdx, total, x = W - 8) {
    if (total <= ITEMS_PER_PAGE) return;
    if (startIdx > 0) { GFX.text(x, 0, '^', 0); }
    if (endIdx < total) { GFX.text(x, 48, 'v', 1); }
  }

  function drawCrosshair(cx, cy, type) {
    const size = 10, gap = 4;
    switch (type) {
      case 0:
        GFX.line(cx - size, cy, cx + size, cy);
        GFX.line(cx, cy - size, cx, cy + size);
        break;
      case 1:
        GFX.line(cx - size, cy, cx - gap, cy);
        GFX.line(cx + gap, cy, cx + size, cy);
        GFX.line(cx, cy + gap, cx, cy + size);
        break;
      case 2:
        GFX.circle(cx, cy, 8); GFX.circle(cx, cy, 16);
        break;
      case 3:
        GFX.circle(cx, cy, 12); GFX.px(cx, cy);
        break;
      case 4:
        GFX.bitmap(cx - 12, cy - 12, HEX2BYTES(PIG_HEX), 24, 24);
        break;
      case 5:
        GFX.bitmap(cx - 6, cy - 22, HEX2BYTES(MEME_HEX), 60, 60);
        break;
      case 6: {
        // 动态准星：中心白点 + 四段十字线，缝隙随抖动强度开合
        const n = Math.max(0, Math.min(1, (rt.sensors.vib || 0) / 10));
        const armLen = 4, armTh = 1;
        const d = 3 + Math.round(n * (12 - 3));
        GFX.fillRect(cx - 1, cy - 1, 2, 2, 1);                 // 中心白点
        GFX.fillRect(cx, cy - d - armLen, armTh, armLen, 1);    // 上
        GFX.fillRect(cx, cy + d, armTh, armLen, 1);             // 下
        GFX.fillRect(cx - d - armLen, cy, armLen, armTh, 1);    // 左
        GFX.fillRect(cx + d, cy, armLen, armTh, 1);             // 右
        break;
      }
    }
  }

  /* ============================ 主显示 HUD ============================ */

  // 顶部圆点罗盘：x=0..70、y=0..7，视野 ±35°（1 px/度），刻度用圆点、中央圆点指针
  function drawCompassBar(p, s) {
    if (!p.compassEnabled) return;
    const heading = ((s.heading + p.compassZero) % 360 + 360) % 360;
    const cx = 35, yMid = 4;
    for (let deg = 0; deg < 360; deg += 15) {
      let d = deg - heading;
      while (d > 180) d -= 360;
      while (d < -180) d += 360;
      if (Math.abs(d) > 34) continue;
      const x = cx + Math.round(d);
      if (x < 1 || x > 69) continue;
      if (deg % 90 === 0) GFX.fillRect(x, yMid - 1, 2, 3, 1);
      else GFX.px(x, yMid, 1);
    }
    GFX.fillRect(cx - 1, yMid - 1, 3, 3, 1);          // 中央圆点指针
    GFX.asciiRight(W - 2, 0, heading.toFixed(1) + '\xF7');   // 方位数字
  }

  // 水平仪式倾角：外圆 + 十字 + 气泡（朝高侧走）
  function drawBubbleLevelUnused() {}

  function drawMainDisplay(t) {
    const p = preset();
    const s = rt.sensors;

    // 罗盘：顶部刻度条（原右上航向数字已移除）
    drawCompassBar(p, s);

    // 预设标识（第二行左侧）
    GFX.asciiText(2, 10, 'set ' + (cfg.active + 1));

    // 测距距离（第二行右侧）
    if (s.distance > 0) {
      GFX.asciiRight(W - 2, 10, s.distance.toFixed(1) + 'm');
    }

    const cx = W / 2 + p.mountX;
    const cy = H / 2 + p.mountY;
    const hasDistance = s.distance > 0.5;

    if (hasDistance) {
      const { dx, dy } = dropPointDeltas(s.distance, p);
      // 闪烁模式
      if (p.arcMode === 1) {
        if (t - rt.blink.t > 500) { rt.blink.on = !rt.blink.on; rt.blink.t = t; }
      } else {
        rt.blink.on = true; rt.blink.t = t;
      }
      if (p.arcMode !== 2 && rt.blink.on) {
        const px = Math.min(W - 3, Math.max(0, Math.round(cx + dx) - 1));
        const py = Math.min(H - 3, Math.max(0, Math.round(cy + dy) - 1));
        GFX.fillRect(px, py, 3, 3, 1);
      }
      // 偏移方向箭头
      if (Math.abs(dy) > 8) {
        const ax = W - 10, ay = 10;
        if (dy < 0) {
          GFX.line(ax, ay + 3, ax, ay - 3); GFX.line(ax, ay - 3, ax - 2, ay - 1); GFX.line(ax, ay - 3, ax + 2, ay - 1);
        } else {
          GFX.line(ax, ay - 3, ax, ay + 3); GFX.line(ax, ay + 3, ax - 2, ay + 1); GFX.line(ax, ay + 3, ax + 2, ay + 1);
        }
      }
    } else {
      GFX.fillRect(cx - 1, cy - 1, 3, 3, 1);
    }

    drawCrosshair(cx, cy, rt.crosshair.type);

    // 弹药（左下）
    GFX.asciiText(2, H - 10, rt.ammo.cap + '/' + p.ammoCap);

    // 稳定性波形（右下）——动态准星已用十字开合表达抖动，此处不再重复显示
    if (rt.crosshair.type !== 6) {
      const ww = 30, wh = 12, sx = W - ww - 2, baseY = H - 8;
      GFX.fillRect(sx - 2, baseY - wh / 2 - 2, ww + 4, wh + 4, 0);
      GFX.hline(sx, baseY, ww, 1);
      const amp = Math.min(s.vib, 10) / 10 * 8;
      const tf = t * 0.01;
      for (let i = 0; i < ww; i++) {
        const y = Math.sin(tf + i * 0.3) * amp + (Math.random() - 0.5) * amp * 0.3;
        GFX.px(sx + i, baseY - Math.round(y), 1);
      }
    }
  }

  /* ============================ 菜单 ============================ */

  function currentMenu() {
    return rt.menu.depth === 1 ? MENU_ITEMS : EXIT_ITEMS;
  }
  function currentIndex() {
    return rt.menu.depth === 1 ? rt.menu.idx : rt.exitIdx;
  }
  function setIndex(v) {
    if (rt.menu.depth === 1) rt.menu.idx = v; else rt.exitIdx = v;
  }

  function drawMenu() {
    const items = currentMenu();
    const total = items.length;
    const idx = currentIndex();


    if (rt.menu.depth === 1) {
      if (idx >= rt.menu.scroll + ITEMS_PER_PAGE) rt.menu.scroll = idx - ITEMS_PER_PAGE + 1;
      if (idx < rt.menu.scroll) rt.menu.scroll = idx;
    }
    const start = rt.menu.depth === 1 ? rt.menu.scroll : 0;
    const end = Math.min(start + ITEMS_PER_PAGE, total);

    for (let i = start; i < end; i++) {
      const y = 16 + (i - start) * 16 + Math.round(UI.over || 0);
      if (y < 16) continue;
      const color = rowBg(y, i === idx);
      if (i === idx) selectWidth(8 + GFX.textWidth(items[i].t) + 8);
      GFX.text(8, y, items[i].t, color);
      if (items[i].sub) GFX.text(W - 24, y, '>>', color);
    }

    GFX.fillRect(0, 0, W, 16, 0);
    GFX.text(5, 0, rt.menu.depth === 1 ? '主菜单' : '确认退出', 1);
    if (total > ITEMS_PER_PAGE) {
      if (start > 0) GFX.text(W - 6, 0, '^', 1);
      if (end < total) GFX.text(W - 6, 48, 'v', 1);
      GFX.scrollbar(W - 4, 17, 30, start, ITEMS_PER_PAGE, total);
    }
  }

  /* ============================ 各设置页 ============================ */

  function enterPage(mode) {
    const p = preset();
    rt.mode = mode;
    switch (mode) {
      case MODES.CROSSHAIR:
        rt.crosshair.field = 0;
        rt.crosshair.type = (p.crosshair >= 0 && p.crosshair <= 6) ? p.crosshair : 0;
        break;
      case MODES.ARC:
        rt.arc.field = 0; rt.arc.mode = p.arcMode; rt.arc.tilt = p.tiltMode;
        break;
      case MODES.SENSOR:
        rt.sensor.field = 0; rt.sensor.state = cfg.mpuCalibrated ? 'done' : 'idle'; rt.sensor.progress = 0;
        break;
      case MODES.AMMO:
        rt.ammo.field = 0; break;
      case MODES.PRESET:
        rt.preset.field = cfg.active; rt.preset.scroll = 0; break;
      case MODES.RANGE:
        rt.range.field = 0; rt.range.mode = p.rangeMode; break;
      case MODES.BALCAL:
        rt.balcal.field = 0; rt.balcal.adjusting = false; rt.balcal.qzMode = false; rt.balcal.done = false;
        rt.balcal.pointIdx = 0; rt.balcal.deltaX = 0; rt.balcal.deltaY = 0;
        break;
      case MODES.AMMOTYPE:
        rt.ammoType.field = 0; rt.ammoType.scroll = 0;
        rt.ammoType.type = cfg.ammoType; rt.ammoType.velocity = p.bulletVelocity; rt.ammoType.mass = cfg.foamMass;
        break;
      case MODES.SELFTEST:
        break;
      case MODES.DISPLAY:
        rt.displayCfg.field = 0; rt.displayCfg.idx = cfg.contrastIdx; break;
      case MODES.MOUNT:
        rt.mount.field = 0; rt.mount.adjusting = false; rt.mount.x = p.mountX; rt.mount.y = p.mountY;
        break;
      case MODES.COMPASS:
        rt.compass.field = 0; rt.compass.scroll = 0; rt.compass.enabled = p.compassEnabled;
        rt.compass.zero = p.compassZero; rt.compass.adjusting = false;
        break;
    }
  }

  function backToMenu() { rt.mode = MODES.MENU; }

  const CONST_TPL = {
    crosshairNames: ['简单', '丁字', '双圈', '环点', '猪头', '指针', '动态准星'],
    arcNames: ['实心', '闪烁', '关闭'],
    ammoTypeNames: ['水弹', '软弹'],
  };

  function drawCrosshairPage() {
    const f = rt.crosshair;
    header('准星设置');
    for (let i = 0; i < 2; i++) {
      const y = 16 + i * 16;
      const c = rowBg(y, f.field === i);
      if (i === 0) {
        GFX.text(8, y, '类型:', c);
        const nm = CONST_TPL.crosshairNames[f.type];
        const vx = 8 + GFX.textWidth('类型:') + 4;
        GFX.rollText(9, vx, y, nm, false);
        if (f.field === i) selectWidth(vx + GFX.textWidth(nm) + 8);
      } else {
        GFX.text(8, y, '保存退出', c);
        if (f.field === i) selectWidth(8 + GFX.textWidth('保存退出') + 8);
      }
    }
  }

  function drawArcPage() {
    const a = rt.arc;
    header('弹道点');
    const values = [CONST_TPL.arcNames[a.mode], a.tilt ? '开' : '关', null];
    for (let i = 0; i < 3; i++) {
      const y = 16 + i * 16;
      const c = rowBg(y, a.field === i);
      if (i === 0) {
        GFX.text(8, y, '显示模式:', c);
        const vx = 8 + GFX.textWidth('显示模式:') + 4;
        GFX.rollText(7, vx, y, values[0], false);
        if (a.field === i) selectWidth(vx + GFX.textWidth(values[0]) + 8);
      } else if (i === 1) {
        GFX.text(8, y, '倾斜模式:', c);
        const vx = 8 + GFX.textWidth('倾斜模式:') + 4;
        GFX.rollText(8, vx, y, values[1], false);
        if (a.field === i) selectWidth(vx + GFX.textWidth(values[1]) + 8);
      } else {
        GFX.text(8, y, '保存退出', c);
        if (a.field === i) selectWidth(8 + GFX.textWidth('保存退出') + 8);
      }
    }
  }

  function drawSensorPage() {
    const s = rt.sensor;
    header('传感器校准');
    for (let i = 0; i < 3; i++) {
      const y = 16 + i * 16;
      const c = rowBg(y, s.field === i);
      if (i === 0) {
        GFX.text(6, y, '陀螺仪', c);
        if (s.state === 'done') {
          GFX.text(W - 34, y, '[OK]', c);
          if (s.field === i) selectWidth((W - 34) + GFX.textWidth('[OK]') + 8);
        } else if (s.field === i) {
          selectWidth(6 + GFX.textWidth('陀螺仪') + 8);
        }
      } else if (i === 1) {
        if (s.state === 'cal') GFX.text(6, y, '校准中 ' + Math.round(s.progress) + '%', c);
        else if (s.state === 'done') GFX.text(6, y, '校准完成', c);
        else GFX.text(6, y, '请保持静止!', c);
        if (s.state === 'cal') {
          const w = Math.trunc((W - 12) * s.progress / 100);
          GFX.fillRect(6, y + 15, w, 1, c);
        }
      } else {
        GFX.text(6, y, '保存退出', c);
        if (s.field === i) selectWidth(6 + GFX.textWidth('保存退出') + 8);
      }
    }
  }

  function drawAmmoPage() {
    const a = rt.ammo;
    const status = a.vibPeak > 2.0 ? '正常' : (a.status === 'detecting' ? '检测中' : '待机');
    header('弹药计数');
    for (let i = 0; i < 3; i++) {
      const y = 16 + i * 16;
      const c = rowBg(y, a.field === i);
      if (i === 0) {
        GFX.text(6, y, '容量:', c);
        const cap = String(a.cap);
        const vx = 6 + GFX.textWidth('容量:') + 4;
        GFX.rollText(5, vx, y, cap, false);
        if (a.field === i) selectWidth(vx + GFX.textWidth(cap) + 8);
      } else if (i === 1) {
        GFX.text(6, y, '检测:', c);
        const vx = 6 + GFX.textWidth('检测:') + 4;
        GFX.rollText(6, vx, y, status, false);
        if (a.field === i) selectWidth(vx + GFX.textWidth(status) + 8);
      } else {
        GFX.text(6, y, '保存退出', c);
        if (a.field === i) selectWidth(6 + GFX.textWidth('保存退出') + 8);
      }
    }
  }

  function drawPresetPage() {
    const pr = rt.preset;
    header('预设管理');
    const items = ['预设1', '预设2', '预设3', '保存退出'];
    const total = items.length;
    if (pr.field >= pr.scroll + ITEMS_PER_PAGE) pr.scroll = pr.field - ITEMS_PER_PAGE + 1;
    if (pr.field < pr.scroll) pr.scroll = pr.field;
    const start = pr.scroll, end = Math.min(start + ITEMS_PER_PAGE, total);
    for (let i = start; i < end; i++) {
      const y = 16 + (i - start) * 16 + Math.round(UI.over || 0);
      const c = rowBg(y, pr.field === i);
      if (i < 3) {
        GFX.text(6, y, i === cfg.active ? '*' : ' ', c);
        GFX.text(16, y, items[i], c);
        if (pr.field === i) selectWidth(16 + GFX.textWidth(items[i]) + 8);
      } else {
        GFX.text(10, y, '保存退出', c);
        if (pr.field === i) selectWidth(10 + GFX.textWidth('保存退出') + 8);
      }
    }
    scrollArrows(start, end, total);
  }

  function drawRangePage() {
    const r = rt.range;
    const d = rt.sensors.distance;
    header('测距仪');
    if (d > 0) GFX.text(8, 16, '距离:' + d.toFixed(2) + 'm');
    else GFX.text(8, 16, '无信号');
    for (let i = 0; i < 2; i++) {
      const y = 32 + i * 16;
      const c = rowBg(y, r.field === i);
      if (i === 0) {
        GFX.text(6, y, r.mode === 'single' ? '*' : ' ', c);
        GFX.text(14, y, '模式:', c);
        const nm = r.mode === 'single' ? '单次' : '连续';
        const vx = 14 + GFX.textWidth('模式:') + 4;
        GFX.rollText(10, vx, y, nm, false);
        if (r.field === i) selectWidth(vx + GFX.textWidth(nm) + 8);
      } else {
        GFX.text(8, y, '保存退出', c);
        if (r.field === i) selectWidth(8 + GFX.textWidth('保存退出') + 8);
      }
    }
  }

  const CAL_DISTANCES = [5, 10, 15];

  function drawBalCalPage() {
    const b = rt.balcal;
    const qz = preset().quickZero || { enabled: false, pxY: 0, pxX: 0, refD: 0 };

    if (b.qzMode) {
      const d = rt.sensors.distance;
      GFX.text(5, 0, '快速归零 ' + d.toFixed(1) + 'm');
      const cx = W / 2, cy = H / 2;
      GFX.line(cx - 5, cy, cx + 5, cy);
      GFX.line(cx, cy - 5, cx, cy + 5);
      GFX.fillRect(cx + b.deltaX - 1, cy + b.deltaY - 1, 3, 3, 1);
      GFX.text(5, H - 16, 'X:' + b.deltaX + ' Y:' + b.deltaY);
      selectSuppress(true);
      return;
    }

    if (b.adjusting) {
      const tag = cfg.ammoType === 1 ? '软弹' : '水弹';
      GFX.text(5, 0, tag + '校准 ' + CAL_DISTANCES[b.pointIdx] + 'm');
      const cx0 = W / 2, cy0 = H / 2;
      GFX.line(cx0 - 5, cy0, cx0 + 5, cy0);
      GFX.line(cx0, cy0 - 5, cx0, cy0 + 5);
      GFX.fillRect(cx0 + b.deltaX - 1, cy0 + b.deltaY - 1, 3, 3, 1);
      GFX.text(5, H - 16, 'X:' + b.deltaX + ' Y:' + b.deltaY);
      selectSuppress(true);
      return;
    }

    header('弹道校准');
    GFX.text(W - 22, 0, cfg.ammoType === 1 ? '软' : '水', 0);

    if (b.done) {
      GFX.text(8, 16, '校准完成', 1);
      GFX.text(8, 32, '退出', 1);
      selectReset(32);
      return;
    }

    const rows = ['校准', '快速归零', '退出'];
    for (let i = 0; i < 3; i++) {
      const y = 16 + i * 16;
      const c = rowBg(y, b.field === i);
      GFX.text(8, y, rows[i], c);
      if (i === 1) GFX.text(W - 24, y, qz.enabled ? '开' : '关', c);
      if (b.field === i) selectWidth(8 + GFX.textWidth(rows[i]) + 8);
    }
  }

  function drawAmmoTypePage() {
    const a = rt.ammoType;
    header('弹种设置');
    const total = 4;
    if (a.field >= a.scroll + ITEMS_PER_PAGE) a.scroll = a.field - ITEMS_PER_PAGE + 1;
    if (a.field < a.scroll) a.scroll = a.field;
    const start = a.scroll, end = Math.min(start + ITEMS_PER_PAGE, total);
    for (let i = start; i < end; i++) {
      const y = 16 + (i - start) * 16 + Math.round(UI.over || 0);
      const c = rowBg(y, a.field === i);
      if (i === 0) {
        GFX.text(6, y, '弹种:', c);
        const nm = CONST_TPL.ammoTypeNames[a.type];
        const vx = 6 + GFX.textWidth('弹种:') + 4;
        GFX.rollText(1, vx, y, nm, false);
        if (a.field === i) selectWidth(vx + GFX.textWidth(nm) + 8);
      } else if (i === 1) {
        GFX.text(6, y, '初速:', c);
        const vs = a.velocity + 'm/s';
        const vx = 6 + GFX.textWidth('初速:') + 4;
        GFX.rollText(2, vx, y, vs, false);
        if (a.field === i) selectWidth(vx + GFX.textWidth(vs) + 8);
      } else if (i === 2) {
        GFX.text(6, y, '弹重:', c);
        const ms = a.mass.toFixed(1) + 'g';
        const vx = 6 + GFX.textWidth('弹重:') + 4;
        GFX.rollText(3, vx, y, ms, false);
        if (a.field === i) selectWidth(vx + GFX.textWidth(ms) + 8);
      } else {
        GFX.text(6, y, '保存退出', c);
        if (a.field === i) selectWidth(6 + GFX.textWidth('保存退出') + 8);
      }
    }
    scrollArrows(start, end, total, W - 6);
  }

  function selfTestState() {
    const on = (id, dflt) => { const el = document.getElementById(id); return el ? el.checked : dflt; };
    const count = [on('stOled', true), on('stMpu', true), on('stHmc', true)].filter(Boolean).length;
    return { i2cCount: count, tofOk: rt.sensors.distance > 0, eepromOk: true };
  }

  function drawSelfTestPage() {
    const st = selfTestState();
    header('系统自检');
    const rows = [
      () => {
        GFX.text(6, 16, '设备:');
        GFX.rightText(W - 8, 16, st.i2cCount + '/3');
      },
      () => {
        GFX.text(6, 32, '测距:');
        GFX.text(W - 34, 32, st.tofOk ? '[OK]' : '[NG]');
      },
      () => {
        GFX.text(6, 48, '存储:');
        GFX.text(W - 34, 48, st.eepromOk ? '[OK]' : '[NG]');
      },
    ];
    rows.forEach((fn) => fn());
  }

  function drawDisplayPage() {
    const dc = rt.displayCfg;
    header('显示设置');
    for (let i = 0; i < 2; i++) {
      const y = 16 + i * 16;
      const c = rowBg(y, dc.field === i);
      if (i === 0) {
        GFX.text(6, y, '对比度:', c);
        const vs = (dc.idx + 1) + '/5';
        const vx = 6 + GFX.textWidth('对比度:') + 4;
        GFX.rollText(4, vx, y, vs, false);
        if (dc.field === i) selectWidth(vx + GFX.textWidth(vs) + 8);
      } else {
        GFX.text(6, y, '保存退出', c);
        if (dc.field === i) selectWidth(6 + GFX.textWidth('保存退出') + 8);
      }
    }
  }

  function drawMountPage() {
    const m = rt.mount;
    header('安装角度');
    if (m.adjusting) {
      const cx = W / 2 + m.x, cy = H / 2 + m.y;
      GFX.line(Math.max(0, cx - 10), cy, Math.min(W - 1, cx + 10), cy);
      GFX.line(cx, Math.max(0, cy - 10), cx, Math.min(H - 1, cy + 10));
      GFX.text(5, H - 16, 'X:' + m.x + ' Y:' + m.y);
      selectSuppress(true);
      return;
    }
    for (let i = 0; i < 2; i++) {
      const y = 16 + i * 16;
      const c = rowBg(y, m.field === i);
      const label = i === 0 ? '调整准星' : '保存退出';
      GFX.text(6, y, label, c);
      if (m.field === i) selectWidth(6 + GFX.textWidth(label) + 8);
    }
  }

  function drawCompassPage() {
    const c = rt.compass;
    const heading = ((rt.sensors.heading + c.zero) % 360 + 360) % 360;
    header('罗盘设置');
    GFX.text(6, 16, '航向:' + heading.toFixed(1) + '\xF7');
    const items = ['状态:', '微调', '归零', '保存退出'];
    const total = items.length, per = 2;
    if (c.field >= c.scroll + per) c.scroll = c.field - per + 1;
    if (c.field < c.scroll) c.scroll = c.field;
    const start = c.scroll, end = Math.min(start + per, total);
    for (let i = start; i < end; i++) {
      const y = 32 + (i - start) * 16;
      const col = rowBg(y, c.field === i);
      GFX.text(6, y, items[i], col);
      if (i === 0) {
        const st = c.enabled ? '开' : '关';
        const vx = 6 + GFX.textWidth(items[0]) + 4;
        GFX.rollText(11, vx, y, st, false);
        if (c.field === i) selectWidth(vx + GFX.textWidth(st) + 8);
      } else if (c.field === i) {
        selectWidth(6 + GFX.textWidth(items[i]) + 8);
      }
    }
    if (total > per) {
      if (start > 0) GFX.text(W - 8, 16, '^', 1);
      if (end < total) GFX.text(W - 8, 48, 'v', 1);
    }
  }

  /* ============================ 渲染总入口 ============================ */

  let running = false;
  let bootSeq = null;   // 开机序列状态（黑屏/动画/自检/转场）

  function startMenuWipe() {
    // 1) 抓 HUD
    render(performance.now());
    uiWipe.from = Uint8Array.from(buf);
    // 2) 切菜单并抓菜单帧
    rt.mode = MODES.MENU;
    rt.menu.idx = 0; rt.menu.scroll = 0; rt.menu.depth = 1;
    ROLL.length = 0; UI.sel = null; UI.slide = 1; UI.slideDir = 0; UI.lastMode = MODES.MENU;
    render(performance.now());
    uiWipe.to = Uint8Array.from(buf);
    // 3) 开始
    uiWipe.phase = 1; uiWipe.start = performance.now(); uiWipe.onDone = null;
  }

  const WIPE_COVER = 320, WIPE_HOLD = 900, WIPE_DRAIN = 320;
  const WIPE_TOTAL = WIPE_COVER + WIPE_HOLD + WIPE_DRAIN;
  const DSD_SHOW = 200, DSD_MOVE = 400, DSD_FADE = 300;

  function wipeComposite(now) {
    const el = now - uiWipe.start;
    if (el >= WIPE_TOTAL) {
      uiWipe.phase = 0;
      buf.set(uiWipe.to);
      GFX.flush();
      const cb = uiWipe.onDone; uiWipe.onDone = null;
      if (cb) cb();
      return;
    }

    const easeOut = (u) => (u <= 0 ? 0 : u >= 1 ? 1 : 1 - Math.pow(1 - u, 3));
    const easeInOut = (u) => (u <= 0 ? 0 : u >= 1 ? 1 : u < 0.5 ? 4 * u * u * u : 1 - Math.pow(-2 * u + 2, 3) / 2);
    let phase, t;
    if (el < WIPE_COVER) { phase = 1; t = easeOut(el / WIPE_COVER); }
    else if (el < WIPE_COVER + WIPE_HOLD) { phase = 2; t = 1; }
    else { phase = 3; t = easeOut((el - WIPE_COVER - WIPE_HOLD) / WIPE_DRAIN); }

    const bayer = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]];
    const src = phase === 1 ? uiWipe.from : uiWipe.to;
    for (let y = 0; y < H; y++) {
      for (let x = 0; x < W; x++) {
        const c = 0.5 * ((W - 1 - x) / (W - 1) + y / (H - 1)) + (bayer[x & 3][y & 3] / 16) * 0.06;
        let lid;
        if (phase === 1) lid = c <= t;
        else if (phase === 2) lid = true;
        else lid = c >= t;
        buf[y * W + x] = lid ? 1 : src[y * W + x];
      }
    }
    const hexToBytes = (h) => {
      const out = new Uint8Array(h.length / 2);
      for (let i = 0; i < out.length; i++) out[i] = parseInt(h.substr(i * 2, 2), 16);
      return out;
    };
    const drawLogo = (x0, y0, logo, scale, alpha) => {
      const b = hexToBytes(logo.data);
      const stride = (logo.w + 7) >> 3;
      const nw = Math.round(logo.w * scale), nh = Math.round(logo.h * scale);
      for (let y = 0; y < nh; y++) {
        const sy = Math.min(logo.h - 1, Math.floor(y / scale));
        for (let x = 0; x < nw; x++) {
          const sx = Math.min(logo.w - 1, Math.floor(x / scale));
          if (!(b[sy * stride + (sx >> 3)] & (0x80 >> (sx & 7)))) continue;
          if (alpha < 1 && (bayer[x & 3][y & 3] / 16) >= alpha) continue;
          const px = x0 + x, py = y0 + y;
          if (px < 0 || px >= W || py < 0 || py >= H) continue;
          buf[py * W + px] ^= 1;
        }
      }
    };

    if (el >= WIPE_COVER && el + 40 < WIPE_COVER + WIPE_HOLD + WIPE_DRAIN) {
      const holdEl = el - WIPE_COVER;
      const D = window.LOGO.dsd, L = window.LOGO.dealer;
      if (holdEl >= DSD_SHOW && holdEl < WIPE_HOLD) {
        drawLogo(Math.round((W - L.w) / 2), Math.round((H - L.h) / 2), L, 1, 1);
      }
      const x0 = Math.round((W - D.w) / 2), y0 = Math.round((H - D.h) / 2);
      let dx = x0, dy = y0, scale = 1, alpha = 1;
      if (holdEl < DSD_SHOW) {
        // 前 0.2s：居中原尺寸
      } else if (holdEl < DSD_SHOW + DSD_MOVE) {
        const u = Math.min(1, (holdEl - DSD_SHOW) / DSD_MOVE);
        const e = easeInOut(u);
        dx = x0 + Math.round((2 - x0) * e);
        dy = y0 + Math.round((1 - y0) * e);
        scale = 1 - 0.5 * e;
      } else {
        dx = 2; dy = 1; scale = 0.5;
        const u = Math.min(1, (holdEl - DSD_SHOW - DSD_MOVE) / DSD_FADE);
        alpha = 1 - easeOut(u);
      }
      drawLogo(dx, dy, D, scale, alpha);
    }

    GFX.flush();
  }

  function render(t) {
    GFX.clear();
    if (running) {
      switch (rt.mode) {
        case MODES.MAIN: drawMainDisplay(t); break;
        case MODES.MENU: drawMenu(); break;
        case MODES.CROSSHAIR: drawCrosshairPage(); break;
        case MODES.ARC: drawArcPage(); break;
        case MODES.SENSOR: drawSensorPage(); break;
        case MODES.AMMO: drawAmmoPage(); break;
        case MODES.PRESET: drawPresetPage(); break;
        case MODES.RANGE: drawRangePage(); break;
        case MODES.BALCAL: drawBalCalPage(); break;
        case MODES.AMMOTYPE: drawAmmoTypePage(); break;
        case MODES.SELFTEST: drawSelfTestPage(); break;
        case MODES.DISPLAY: drawDisplayPage(); break;
        case MODES.MOUNT: drawMountPage(); break;
        case MODES.COMPASS: drawCompassPage(); break;
      }
    }
    if (rt.mode !== MODES.MAIN) drawSelection();
    if (UI.slideDir !== 0 && UI.slide < 1) {
      const p = Math.max(0, Math.min(1, UI.slide));
      GFX.shift(Math.round((1 - p) * W * UI.slideDir));
    }
    GFX.flush();
  }

  /* ============================ 按键分发 ============================ */

  const KEYS = ['up', 'down', 'left', 'right', 'enter'];
  const held = new Set();

  const isActivateKey = (key) => key === 'enter' || (key === 'right' && rt.mode === MODES.MENU);

  let repeatTimer = null;
  let holdFrom = 0;

  function adjustStep() {
    const held = holdFrom ? (performance.now() - holdFrom) : 0;
    if (held >= 1600) return 3;
    if (held >= 600) return 2;
    return 1;
  }

  function stopRepeat() {
    if (repeatTimer) { clearTimeout(repeatTimer); repeatTimer = null; }
  }

  function startRepeat(key) {
    stopRepeat();
    let interval = 110;
    const tick = () => {
      handleKey(key);
      interval = Math.max(45, interval - 18);   // 加速
      repeatTimer = setTimeout(tick, interval);
    };
    repeatTimer = setTimeout(tick, 320);        // 首次延迟
  }

  function pressDown(key) {
    if (!running) return;
    if (bootSeq) { held.add(key); return; }   // 开机序列期间按键只记录不响应
    held.add(key);
    if (isActivateKey(key)) return;   // 按下只做视觉反馈
    if (key === 'left' || key === 'right') holdFrom = performance.now();
    handleKey(key);                   // 按下即响应一次
    if (key === 'up' || key === 'down' || key === 'left' || key === 'right') startRepeat(key);
  }

  function pressUp(key) {
    if (!held.delete(key)) return;
    if (bootSeq) return;   // 开机序列期间不派发
    stopRepeat();
    if (key === 'left' || key === 'right') holdFrom = 0;
    if (key === 'up' || key === 'down') UI.overTarget = 0;
    if (isActivateKey(key)) handleKey(key);   // 松手才触发
  }

  function handleKey(key) {
    if (!running) return;

    // 主显示：双击确认 → 盖子转场进菜单
    if (rt.mode === MODES.MAIN && key === 'enter') {
      const now = performance.now();
      if (uiWipe.lastEnter && now - uiWipe.lastEnter < 350) {
        uiWipe.lastEnter = 0;
        startMenuWipe();
        return;
      }
      uiWipe.lastEnter = now;
      return;
    }

    // 主显示：上键弹匣复位（固件行为）
    if (rt.mode === MODES.MAIN) {
      if (key === 'up') { rt.ammo.cap = preset().ammoCap; log('MAG: 弹匣复位 ' + rt.ammo.cap + '/' + preset().ammoCap); }
      if (key === 'enter') { /* 固件主显示不响应确认键 */ }
      return;
    }

    if (rt.mode === MODES.MENU) { handleMenuKey(key); return; }

    switch (rt.mode) {
      case MODES.CROSSHAIR: handleCrosshairKey(key); break;
      case MODES.ARC: handleArcKey(key); break;
      case MODES.SENSOR: handleSensorKey(key); break;
      case MODES.AMMO: handleAmmoKey(key); break;
      case MODES.PRESET: handlePresetKey(key); break;
      case MODES.RANGE: handleRangeKey(key); break;
      case MODES.BALCAL: handleBalCalKey(key); break;
      case MODES.AMMOTYPE: handleAmmoTypeKey(key); break;
      case MODES.SELFTEST: backToMenu(); break;
      case MODES.DISPLAY: handleDisplayKey(key); break;
      case MODES.MOUNT: handleMountKey(key); break;
      case MODES.COMPASS: handleCompassKey(key); break;
    }
  }

  function handleMenuKey(key) {
    const items = currentMenu();
    const total = items.length;
    let idx = currentIndex();
    if (key === 'up') {
      if (idx === 0) { UI.overTarget = 21; return; }
      UI.overTarget = 0; setIndex(idx - 1); return;
    }
    if (key === 'down') {
      if (idx >= total - 1) { UI.overTarget = -21; return; }
      UI.overTarget = 0; setIndex(idx + 1); return;
    }
    if (key === 'right' || key === 'enter') {
      const item = items[idx];
      if (item.sub) { rt.menu.depth = 2; rt.exitIdx = 0; log('MENU: 进入 ' + item.t); return; }
      if (rt.menu.depth === 2) {
        if (idx === 0) { rt.menu.depth = 1; log('MENU: 取消退出'); }
        else { exitToMain(); }
        return;
      }
      log('MENU: ' + item.t);
      enterPage(item.go);
    }
  }

  function exitToMain() {
    rt.menu.depth = 1;
    rt.mode = MODES.MAIN;
    saveCfg();
    log('EXIT: 进入主显示');
  }

  function okToMenu(msg) {
    saveCfg();
    if (msg) log(msg);
    backToMenu();
  }

  function handleCrosshairKey(key) {
    const f = rt.crosshair;
    if (key === 'up' && f.field === 1) f.field = 0;
    if (key === 'down' && f.field === 0) f.field = 1;
    if (f.field === 0) {
      const N = CONST_TPL.crosshairNames.length;   // 7
      if (key === 'right') f.type = (f.type + 1) % N;
      if (key === 'left') f.type = (f.type + N - 1) % N;
    }
    if (key === 'enter' && f.field === 1) {
      preset().crosshair = f.type;
      okToMenu('SAVE: 准星类型 = ' + CONST_TPL.crosshairNames[f.type]);
    }
  }

  function handleArcKey(key) {
    const a = rt.arc;
    if (key === 'up' && a.field > 0) a.field--;
    if (key === 'down' && a.field < 2) a.field++;
    if (key === 'left' || key === 'right') {
      const d = key === 'right' ? 1 : -1;
      if (a.field === 0) { a.mode = (a.mode + d + 3) % 3; }
      if (a.field === 1) { a.tilt = !a.tilt; }
    }
    if (key === 'enter' && a.field === 2) {
      const p = preset();
      p.arcMode = a.mode; p.tiltMode = a.tilt;
      okToMenu('SAVE: 弹道点 = ' + CONST_TPL.arcNames[a.mode] + ' / 倾斜 ' + (a.tilt ? '开' : '关'));
    }
  }

  function handleSensorKey(key) {
    const s = rt.sensor;
    if (key === 'up' && s.field > 0) s.field--;
    if (key === 'down' && s.field < 2) s.field++;
    if (key === 'enter') {
      if (s.field === 0 && s.state !== 'cal') {
        s.state = 'cal'; s.progress = 0;
        log('MPU: 开始陀螺仪校准（保持静止 3 秒）');
      } else if (s.field === 2) {
        cfg.mpuCalibrated = (s.state === 'done');
        okToMenu('SAVE: 传感器校准状态 = ' + (cfg.mpuCalibrated ? '已校准' : '未校准'));
      }
    }
  }

  function handleAmmoKey(key) {
    const a = rt.ammo;
    if (key === 'up' && a.field > 0) a.field--;
    if (key === 'down' && a.field < 2) a.field++;
    if (a.field === 0) {
      if (key === 'right') { a.cap = Math.min(999, a.cap + adjustStep()); }
      if (key === 'left') { a.cap = Math.max(0, a.cap - adjustStep()); }
    }
    if (key === 'enter' && a.field === 2) {
      preset().ammoCap = a.cap;
      okToMenu('SAVE: 弹匣容量 = ' + a.cap);
    }
  }

  function handlePresetKey(key) {
    const pr = rt.preset;
    if (key === 'up' && pr.field > 0) pr.field--;
    if (key === 'down' && pr.field < 3) pr.field++;
    if (key === 'enter') {
      if (pr.field < 3) { cfg.active = pr.field; log('PRESET: 切换到 预设' + (pr.field + 1)); }
      else okToMenu('SAVE: 当前预设 = 预设' + (cfg.active + 1));
    }
  }

  function handleRangeKey(key) {
    const r = rt.range;
    if (key === 'up' && r.field > 0) r.field--;
    if (key === 'down' && r.field < 1) r.field++;
    if (r.field === 0 && (key === 'left' || key === 'right')) {
      r.mode = r.mode === 'single' ? 'continuous' : 'single';
    }
    if (key === 'enter' && r.field === 1) {
      preset().rangeMode = r.mode;
      okToMenu('SAVE: 测距模式 = ' + (r.mode === 'single' ? '单次' : '连续'));
    }
  }

  function handleBalCalKey(key) {
    const b = rt.balcal;
    const qz = preset().quickZero;

    // 单点归零取点
    if (b.qzMode) {
      if (key === 'up') b.deltaY--;
      if (key === 'down') b.deltaY++;
      if (key === 'left') b.deltaX--;
      if (key === 'right') b.deltaX++;
      if (key === 'enter') {
        qz.enabled = true;
        qz.pxY = b.deltaY;
        qz.pxX = b.deltaX;
        qz.refD = rt.sensors.distance;
        b.qzMode = false;
        b.field = 1;
        saveCfg();
        log('QUICKZERO: 已记录 X:' + b.deltaX + ' Y:' + b.deltaY + ' @' + qz.refD.toFixed(1) + 'm');
      }
      return;
    }

    if (b.adjusting) {
      if (key === 'up') b.deltaY--;
      if (key === 'down') b.deltaY++;
      if (key === 'left') b.deltaX--;
      if (key === 'right') b.deltaX++;
      if (key === 'enter') {
        const px = b.deltaY;
        const store = calibOf(preset());
        if (b.pointIdx === 0) store.px5 = px;
        if (b.pointIdx === 1) store.px10 = px;
        if (b.pointIdx === 2) store.px15 = px;
        log('BALCAL: ' + CAL_DISTANCES[b.pointIdx] + 'm 记录 X:' + b.deltaX + ' Y:' + b.deltaY);
        b.pointIdx++;
        b.deltaX = 0; b.deltaY = 0;
        if (b.pointIdx >= 3) {
          const c = calibOf(preset());
          c.isCalibrated = true; c.points = 3;
          b.adjusting = false; b.done = true;
          log('BALCAL: 三点校准完成');
        }
      }
      return;
    }

    if (b.done) {
      if (key === 'enter') { b.done = false; backToMenu(); }
      return;
    }

    if (key === 'up' && b.field > 0) b.field--;
    if (key === 'down' && b.field < 2) b.field++;

    if (b.field === 1 && (key === 'left' || key === 'right')) {
      qz.enabled = !qz.enabled;
      saveCfg();
      log('QUICKZERO: ' + (qz.enabled ? '开' : '关'));
    }

    if (key === 'enter') {
      if (b.field === 0) {
        b.adjusting = true; b.pointIdx = 0; b.deltaX = 0; b.deltaY = 0;
        log('BALCAL: 进入取点，5m');
      } else if (b.field === 1) {
        if (rt.sensors.distance <= 0.5) {
          log('QUICKZERO: 无有效测距，先测距再归零');
          return;
        }
        b.qzMode = true;
        b.deltaX = qz.pxX;
        b.deltaY = qz.pxY;
        log('QUICKZERO: 进入取点 @' + rt.sensors.distance.toFixed(1) + 'm');
      } else {
        backToMenu();
      }
    }
  }

  function handleAmmoTypeKey(key) {
    const a = rt.ammoType;
    if (key === 'up' && a.field > 0) a.field--;
    if (key === 'down' && a.field < 3) a.field++;
    if (key === 'left' || key === 'right') {
      const d = key === 'right' ? 1 : -1;
      if (a.field === 0) a.type = a.type === 0 ? 1 : 0;
      if (a.field === 1) a.velocity = Math.min(500, Math.max(1, a.velocity + d * 5 * adjustStep()));
      if (a.field === 2) a.mass = Math.min(1.5, Math.max(0.8, Math.round((a.mass + d * 0.1 * adjustStep()) * 10) / 10));
    }
    if (key === 'enter' && a.field === 3) {
      cfg.ammoType = a.type;
      cfg.foamMass = a.mass;
      preset().bulletVelocity = a.velocity;
      okToMenu('SAVE: ' + CONST_TPL.ammoTypeNames[a.type] + ' / 初速 ' + a.velocity + 'm/s / 弹重 ' + a.mass.toFixed(1) + 'g');
    }
  }

  function handleDisplayKey(key) {
    const dc = rt.displayCfg;
    if (key === 'up' && dc.field > 0) dc.field--;
    if (key === 'down' && dc.field < 1) dc.field++;
    if (dc.field === 0 && (key === 'left' || key === 'right')) {
      dc.idx = Math.min(4, Math.max(0, dc.idx + (key === 'right' ? 1 : -1) * adjustStep()));
      cfg.contrastIdx = dc.idx;
      applyContrast();
      log('DISPLAY: 对比度 ' + (dc.idx + 1) + '/5');
    }
    if (key === 'enter' && dc.field === 1) {
      cfg.contrastIdx = dc.idx;
      applyContrast();
      okToMenu('SAVE: 对比度 = ' + (dc.idx + 1) + '/5');
    }
  }

  function handleMountKey(key) {
    const m = rt.mount;
    if (!m.adjusting) {
      if (key === 'up' && m.field > 0) m.field--;
      if (key === 'down' && m.field < 1) m.field++;
      if ((key === 'enter' || key === 'right') && m.field === 0) {
        m.adjusting = true; log('MOUNT: 进入准星调整');
      }
      if (key === 'enter' && m.field === 1) {
        preset().mountX = m.x; preset().mountY = m.y;
        okToMenu('SAVE: 安装角度 X:' + m.x + ' Y:' + m.y);
      }
      return;
    }
    if (key === 'left') m.x--;
    if (key === 'right') m.x++;
    if (key === 'up') m.y--;
    if (key === 'down') m.y++;
    if (key === 'enter') { m.adjusting = false; log('MOUNT: 调整结束 X:' + m.x + ' Y:' + m.y); }
  }

  function handleCompassKey(key) {
    const c = rt.compass;
    if (c.adjusting) {
      if (key === 'up') c.zero++;
      if (key === 'down') c.zero--;
      if (key === 'enter') { c.adjusting = false; log('COMPASS: 微调结束 零点 ' + c.zero); }
      return;
    }
    if (key === 'up' && c.field > 0) c.field--;
    if (key === 'down' && c.field < 3) c.field++;
    if (c.field === 0 && (key === 'left' || key === 'right')) c.enabled = !c.enabled;
    if (key === 'enter') {
      if (c.field === 0) c.enabled = !c.enabled;
      if (c.field === 1) { c.adjusting = true; log('COMPASS: 进入微调'); }
      if (c.field === 2) { c.zero = 0; log('COMPASS: 航向归零'); }
      if (c.field === 3) {
        const p = preset();
        p.compassEnabled = c.enabled; p.compassZero = c.zero;
        okToMenu('SAVE: 罗盘 ' + (c.enabled ? '开' : '关') + ' / 零点 ' + c.zero);
      }
    }
  }

  /* ============================ 电源与主循环 ============================ */

  const powerLed = document.getElementById('powerLed');
  const modeLabel = document.getElementById('modeLabel');

  function boot(toMenu, instant) {
    running = true;
    rt.sensors = Object.assign({}, rt.sensors);

    rt.ammo.cap = preset().ammoCap;
    rt.crosshair.type = preset().crosshair;
    powerLed.classList.add('on');

    if (instant) {
      // 瞬时开机（深链 / 调试用）：跳过开机序列，直接进入目标模式
      bootSeq = null;
      uiWipe.phase = 0; uiWipe.onDone = null;
      rt.mode = toMenu ? MODES.MENU : MODES.MAIN;
      if (toMenu) { rt.menu.idx = 0; rt.menu.scroll = 0; rt.menu.depth = 1; }
      UI.sel = null; UI.slide = 1; UI.slideDir = 0; UI.lastMode = null;
      modeLabel.textContent = modeName(rt.mode);
      log(toMenu ? 'BOOT: 按住确认 → 菜单模式' : 'BOOT: 进入主显示');
      return;
    }

    // 开机序列：黑屏 → [logo 转场] → 开机动画（准星 + 版本号）→ [logo 转场] → 系统自检 → [logo 转场] → 目标模式
    rt.mode = toMenu ? MODES.MENU : MODES.MAIN;
    bootSeq = { phase: 'black', t0: performance.now(), toMenu };
    modeLabel.textContent = '开机';
    GFX.clear(); GFX.flush();
    log('BOOT: 上电，开始开机序列');
  }

  /* ---------------- 开机序列（含 logo 转场） ---------------- */

  // 抓当前帧作为 from，绘制目标帧作为 to，启动一次与 HUD→菜单 同款的盖子转场
  function startBootWipe(drawTo, onDone) {
    uiWipe.from = Uint8Array.from(buf);
    GFX.clear();
    drawTo();
    uiWipe.to = Uint8Array.from(buf);
    uiWipe.phase = 1; uiWipe.start = performance.now();
    uiWipe.onDone = onDone;
  }

  // 开机动画帧：准星外圈 + 十字渐显，品牌字样「DSD-v1.0__dealer」按 blinkOn 闪烁
  function drawBootAnimFrame(u, blinkOn) {
    const cx = W >> 1, cy = H >> 1;
    if (u > 0.2) {
      let r = Math.min(15, Math.round(15 * u));
      for (let a = 0; a < 360; a += 10) {
        const rad = a * Math.PI / 180;
        const x1 = cx + Math.round(r * Math.cos(rad));
        const y1 = cy + Math.round(r * Math.sin(rad));
        const x2 = cx + Math.round((r - 1) * Math.cos(rad));
        const y2 = cy + Math.round((r - 1) * Math.sin(rad));
        GFX.line(x1, y1, x2, y2);
      }
    }
    if (u > 0.1) {
      const s = Math.min(8, Math.round(8 * u));
      GFX.line(cx, cy - s, cx, cy + s);
      GFX.line(cx - s, cy, cx + s, cy);
    }
    if (u > 0.3) GFX.px(cx, cy);
    if (u > 0.5 && blinkOn) {
      const txt = 'DSD-v1.0__dealer';
      GFX.text(Math.round((W - GFX.textWidth(txt)) / 2), cy + 16, txt);
    }
  }

  function bootSelfTestPass() {
    const st = selfTestState();
    return st.i2cCount === 3 && st.tofOk && st.eepromOk;
  }

  // 自检页结构化（用于打字机逐字输出）
  function selfTestParts() {
    const st = selfTestState();
    return [
      { y: 0, x: 5, s: '系统自检' },
      { y: 16, x: 6, s: '设备:' }, { y: 16, right: W - 8, s: st.i2cCount + '/3' },
      { y: 32, x: 6, s: '测距:' }, { y: 32, right: W - 34, s: st.tofOk ? '[OK]' : '[NG]' },
      { y: 48, x: 6, s: '存储:' }, { y: 48, right: W - 34, s: st.eepromOk ? '[OK]' : '[NG]' },
    ];
  }
  function selfTestTotalChars() {
    let t = 0;
    for (const p of selfTestParts()) t += [...p.s].length;
    return t;
  }
  // 打字机：只显示前 n 个字符（按 标题→设备行→测距行→存储行 的顺序）
  function drawSelfTestTyped(n) {
    let budget = n;
    for (const p of selfTestParts()) {
      if (budget <= 0) break;
      const chars = [...p.s];
      const showN = Math.min(chars.length, budget);
      const sub = chars.slice(0, showN).join('');
      const x = (p.right != null) ? (p.right - GFX.textWidth(p.s)) : p.x;
      GFX.text(x, p.y, sub);
      budget -= chars.length;
    }
  }

  function finalizeBoot(finalMode) {
    bootSeq = null;
    rt.mode = finalMode;
    if (finalMode === MODES.MENU) { rt.menu.idx = 0; rt.menu.scroll = 0; rt.menu.depth = 1; }
    ROLL.length = 0; UI.sel = null; UI.selSuppress = false; UI.selHasWidth = false;
    UI.slide = 1; UI.slideDir = 0; UI.lastMode = finalMode;
    modeLabel.textContent = modeName(finalMode);
    log(finalMode === MODES.MENU ? 'BOOT: 进入菜单' : 'BOOT: 进入主显示');
  }

  function captureModeFrame() {
    UI.sel = null; UI.selSuppress = false; UI.selHasWidth = false; UI.slide = 1; UI.slideDir = 0;
    const savedFlush = GFX.flush;
    GFX.flush = () => {};
    try { render(performance.now()); } finally { GFX.flush = savedFlush; }
  }

  const TYPE_MS_PER_CHAR = 38;   // 打字机速度

  function tickBoot(now) {
    const el = now - bootSeq.t0;
    if (bootSeq.phase === 'black') {
      if (el >= 260) {
        // logo 转场：黑屏 → 开机画面（揭出 60% 进度，准星已成形、无文字）
        startBootWipe(
          () => drawBootAnimFrame(0.6, false),
          () => { bootSeq.phase = 'anim'; bootSeq.t0 = performance.now(); }
        );
      }
    } else if (bootSeq.phase === 'anim') {
      // 0~500ms：0.6→1.0 续播；之后完整画面 + 文字闪烁
      let u, blink = false;
      if (el < 500) {
        u = 0.6 + 0.4 * (el / 500);
      } else {
        u = 1;
        const b = el - 500;
        blink = (Math.floor(b / 280) % 2 === 0) || b > 820;
      }
      drawBootAnimFrame(u, blink);
      GFX.flush();
      if (el >= 1400) {
        // 开机画面 → 自检：改用打字机式转场（不用 logo 盖板）
        bootSeq.phase = 'typed'; bootSeq.t0 = performance.now();
        GFX.clear(); GFX.flush();
      }
    } else if (bootSeq.phase === 'typed') {
      const total = selfTestTotalChars();
      const n = Math.floor(el / TYPE_MS_PER_CHAR);
      drawSelfTestTyped(n);
      GFX.flush();
      if (n >= total) { bootSeq.phase = 'test'; bootSeq.t0 = performance.now(); }
    } else if (bootSeq.phase === 'test') {
      drawSelfTestPage(); GFX.flush();
      const hold = bootSelfTestPass() ? 2000 : 4000;
      if (el >= hold) {
        const finalMode = bootSeq.toMenu ? MODES.MENU : MODES.MAIN;
        if (finalMode === MODES.MENU) {
          // 进入主菜单：logo 转场
          startBootWipe(() => captureModeFrame(), () => finalizeBoot(finalMode));
        } else {
          // 进入主显示：直接切（不用 logo 转场）
          finalizeBoot(finalMode);
          render(performance.now());
          GFX.flush();
        }
      }
    }
  }

  function powerOff() {
    running = false;
    bootSeq = null;
    uiWipe.phase = 0; uiWipe.onDone = null;
    powerLed.classList.remove('on');
    modeLabel.textContent = '待机';
    GFX.clear(); GFX.flush();
    log('POWER: 断电');
  }

  function tick(ts) {
    const t = ts || performance.now();

    // 开机序列优先：黑屏 → 转场 → 动画 → 转场 → 自检 → 转场 → 目标模式
    if (bootSeq) {
      if (uiWipe.phase !== 0) {
        wipeComposite(performance.now());
      } else {
        tickBoot(performance.now());
      }
      requestAnimationFrame(tick);
      return;
    }

    // 传感器校准进度
    if (running && rt.mode === MODES.SENSOR && rt.sensor.state === 'cal') {
      rt.sensor.progress += 1.6;
      if (rt.sensor.progress >= 100) {
        rt.sensor.progress = 100;
        rt.sensor.state = 'done';
        cfg.mpuCalibrated = true;
        log('MPU: 校准完成');
      }
    }

    // 弹药检测：由震动滑杆驱动
    if (running) {
      const vib = rt.sensors.vib;
      rt.ammo.status = vib > 1.0 ? 'detecting' : 'idle';
      rt.ammo.vibPeak = rt.ammo.vibPeak * 0.9 + vib * 0.1;
    }

    modeLabel.textContent = running ? modeName(rt.mode) : '待机';

    // 弹簧推进
    const dt = 0.016;
    const spring = (o, target, resp, damp, key) => {
      const w = 2 * Math.PI / resp;
      const a = -w * w * (o[key] - target) - 2 * damp * w * o[key + 'Vel'];
      o[key + 'Vel'] += a * dt;
      o[key] += o[key + 'Vel'] * dt;
    };
    UI.pressTarget = held.size > 0 ? 1 : 0;
    spring(UI, UI.pressTarget, 0.24, 0.98, 'press');
    UI.press = Math.max(0, Math.min(1.2, UI.press));
    spring(UI, UI.overTarget, 0.34, 0.55, 'over');
    if (UI.sel !== null) {
      spring(UI, UI.selTarget, 0.30, 1.00, 'sel');
      UI.selLead *= 0.90;
      if (UI.selLead < 0.05) UI.selLead = 0.05;
    }
    // 宽度缓动：easeInOut（先慢后快再慢），长按快速滚动时缩短时长
    if (UI.selHasWidth) {
      const holdMs = holdFrom ? (performance.now() - holdFrom) : 0;
      UI.selWDur = holdMs >= 400 ? 40 : (holdMs >= 200 ? 90 : 180);
      const el = performance.now() - UI.selWStart;
      if (el >= UI.selWDur) {
        UI.selW = UI.selWTarget;
      } else {
        const u = el / UI.selWDur;
        const e = u < 0.5 ? 4 * u * u * u : 1 - Math.pow(-2 * u + 2, 3) / 2;
        UI.selW = UI.selWFrom + (UI.selWTarget - UI.selWFrom) * e;
      }
    }
    if (UI.slide < 1) {
      spring(UI, 1, 0.45, 0.92, 'slide');
      if (UI.slide >= 1) { UI.slide = 1; UI.slideVel = 0; UI.slideDir = 0; }
    }

    // 模式切换 → 触发滑入
    if (running && UI.lastMode !== rt.mode) {
      if (rt.mode === MODES.MAIN) { UI.sel = null; UI.selSuppress = false; UI.selHasWidth = false; UI.overTarget = 0; UI.over = 0; UI.overVel = 0; }
      if (UI.lastMode !== null && rt.mode !== MODES.MAIN && UI.lastMode !== MODES.MAIN) {
        UI.sel = null; UI.selSuppress = false; UI.selHasWidth = false; UI.selLead = 0; ROLL.length = 0;
        UI.slideDir = (rt.mode === MODES.MENU) ? -1 : 1;
        UI.slide = 0;
        UI.slideVel = 0;
      }
      UI.lastMode = rt.mode;
    }

    if (uiWipe.phase !== 0) {
      wipeComposite(performance.now());
      requestAnimationFrame(tick);   // 关键：提前 return 也要续帧，否则动画卡在黑屏
      return;
    }

    try { render(t); } catch (err) {
      const el = document.getElementById('log');
      if (el) el.textContent = 'RENDER ERR: ' + err.message + ' | ' + (err.stack || '').split('\n')[1];
      throw err;
    }
    requestAnimationFrame(tick);
  }

  function modeName(m) {
    const map = {
      MAIN: '主显示', MENU: '菜单', CROSSHAIR: '准星设置', ARC: '弹道点设置', SENSOR: '传感器校准',
      AMMO: '弹药计数', PRESET: '预设管理', RANGE: '测距仪', BALCAL: '弹道校准',
      AMMOTYPE: '弹种设置', DISPLAY: '显示设置', MOUNT: '安装角度', COMPASS: '电子罗盘', SELFTEST: '系统自检',
    };
    return map[m] || m;
  }

  /* ============================ UI 绑定 ============================ */

  document.querySelectorAll('.pad button[data-key]').forEach((btn) => {
    const key = btn.dataset.key;
    const down = (e) => { e.preventDefault(); btn.classList.add('pressed'); pressDown(key); };
    const up = () => { btn.classList.remove('pressed'); pressUp(key); };
    btn.addEventListener('mousedown', down);
    btn.addEventListener('touchstart', down, { passive: false });
    btn.addEventListener('mouseup', up);
    btn.addEventListener('mouseleave', up);
    btn.addEventListener('touchend', up);
  });

  const KEYMAP = { ArrowUp: 'up', ArrowDown: 'down', ArrowLeft: 'left', ArrowRight: 'right', Enter: 'enter' };

  document.addEventListener('keydown', (e) => {
    if (e.repeat) return;
    const key = KEYMAP[e.key];
    if (key) { e.preventDefault(); pressDown(key); }
  });

  document.addEventListener('keyup', (e) => {
    const key = KEYMAP[e.key];
    if (key) { e.preventDefault(); pressUp(key); }
  });

  document.getElementById('bootMain').addEventListener('click', () => boot(false));
  document.getElementById('bootMenu').addEventListener('click', () => boot(true));
  document.getElementById('powerOff').addEventListener('click', powerOff);

  const bindSlider = (id, out, apply, fmt) => {
    const el = document.getElementById(id);
    const o = document.getElementById(out);
    const sync = () => { apply(parseFloat(el.value)); o.textContent = fmt(parseFloat(el.value)); };
    el.addEventListener('input', sync);
    sync();
  };

  bindSlider('sDist', 'oDist', (v) => { rt.sensors.distance = v; }, (v) => v.toFixed(1) + ' m');
  bindSlider('sWind', 'oWind', (v) => { rt.sensors.wind = v; }, (v) => v.toFixed(1) + ' m/s');
  bindSlider('sWindDir', 'oWindDir', (v) => { rt.sensors.windDir = v; }, (v) => v.toFixed(0) + '°');
  bindSlider('sRoll', 'oRoll', (v) => { rt.sensors.roll = v; }, (v) => v.toFixed(1) + '°');
  bindSlider('sHeading', 'oHeading', (v) => { rt.sensors.heading = v; }, (v) => v.toFixed(0) + '°');
  bindSlider('sVib', 'oVib', (v) => { rt.sensors.vib = v; }, (v) => (v / 10).toFixed(2));

  document.getElementById('resetCfg').addEventListener('click', () => {
    localStorage.removeItem(STORE_KEY);
    cfg.active = 0;
    cfg.presets = [defaultPreset(1), defaultPreset(2), defaultPreset(3)];
    cfg.ammoType = 0; cfg.foamMass = 1.0; cfg.mpuCalibrated = false;
    rt.ammo.cap = 30;
    log('EEPROM: 恢复出厂配置');
  });

  document.getElementById('saveCfg').addEventListener('click', () => {
    const blob = new Blob([JSON.stringify(cfg, null, 2)], { type: 'application/json' });
    const a = document.createElement('a');
    a.href = URL.createObjectURL(blob);
    a.download = 'smartscope-config.json';
    a.click();
    URL.revokeObjectURL(a.href);
  });

  /* ============================ 启动 ============================ */

  loadCfg();

  // 深链：?boot=main / ?boot=menu（便于演示与截图验证）
  const q = new URLSearchParams(location.search);
  const bootParam = q.get('boot');
  const pageParam = q.get('page');
  const ammoParam = q.get('ammo');
  const subParam = q.get('sub');
  if (ammoParam === 'foam') cfg.ammoType = 1;
  if (ammoParam === 'water') cfg.ammoType = 0;
  if (bootParam === 'main' || bootParam === 'menu') {
    setTimeout(() => {
      // 带 page 深链时瞬时进入（便于演示/截图）；否则播放完整开机序列
      boot(bootParam === 'menu', !!pageParam);
      if (pageParam && MODES[pageParam]) {
        if (pageParam !== 'MENU') enterPage(MODES[pageParam]);
        if (pageParam === 'BALCAL' && subParam === 'qz') {
          rt.balcal.qzMode = true;
          rt.balcal.deltaX = 0;
          rt.balcal.deltaY = 0;
        }
        if (pageParam === 'BALCAL' && subParam === 'cal') {
          rt.balcal.adjusting = true;
          rt.balcal.pointIdx = 0;
          rt.balcal.deltaX = 0;
          rt.balcal.deltaY = 0;
        }
      }
    }, 30);
  }

  rt.ammo.cap = preset().ammoCap;
  rt.crosshair.type = preset().crosshair;
  rt.sensor.state = cfg.mpuCalibrated ? 'done' : 'idle';
  rt.displayCfg.idx = cfg.contrastIdx;
  applyContrast();
  log('SIM: 已载入配置（预设' + (cfg.active + 1) + '，' + CONST_TPL.ammoTypeNames[cfg.ammoType] + '模式）');
  log('SIM: 按「开机 → 主显示」，或按住确认再开机进入菜单');
  // ?sel=N 定位选中项，?over=-21 预览越界态（仅调试用）
  {
    const q2 = new URLSearchParams(location.search);
    const sel = Number(q2.get('sel') || 0);
    if (sel > 0) setTimeout(() => { rt.menu.idx = sel; rt.menu.scroll = Math.max(0, sel - 2); }, 120);
    const ov = Number(q2.get('over') || 0);
    if (ov) { UI.over = ov; UI.overTarget = ov; }
  }

  // ?wipe=1：自动播放 HUD→菜单 的盖子转场（调试用，瞬时开机后播放）
  {
    const q3 = new URLSearchParams(location.search);
    if (q3.get('wipe') === '1') setTimeout(() => {
      if (!running) boot(false, true);
      startMenuWipe();
    }, 350);
  }

  // ?demo=flow：自动上下移动光标，用于观察流体选框
  if (new URLSearchParams(location.search).get('demo') === 'flow') {
    setTimeout(() => {
      boot(true, true);
      let dir = 1;
      setInterval(() => {
        const total = currentMenu().length;
        const idx = currentIndex();
        if (idx + dir < 0 || idx + dir >= total) dir = -dir;
        handleKey(dir > 0 ? 'down' : 'up');
      }, Number(new URLSearchParams(location.search).get('iv') || 900));
    }, 60);
  }

  requestAnimationFrame(tick);
})();
