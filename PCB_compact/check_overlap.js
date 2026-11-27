'use strict';
// 丝印-焊盘 / 丝印-丝印 重叠自检（几何级，不依赖出图）
// 用法: node check_overlap.js   （读取 calc.kicad_pcb）
// 退出码: 0 = 通过, 1 = 有丝印压在焊盘/阻焊开窗上或文字互相重叠
const path = require('path');
const { loadBoard, tf } = require('./render_svg.js');

const board = loadBoard(process.argv[2] || path.join(__dirname, 'calc.kicad_pcb'));

// ---- 焊盘矩形（阻焊开窗近似=焊盘外形） ----
const pads = [];
for (const fp of board.fp) {
  for (const p of fp.pads) {
    const [gx, gy] = tf(fp, p.x, p.y);
    let w = p.w, h = p.h;
    if (Math.abs(p.rot) % 180 === 90) { const t = w; w = h; h = t; }
    const sides = (p.type === 'smd') ? [fp.back ? 'B' : 'F'] : ['F', 'B'];
    for (const s of sides) {
      pads.push({ ref: fp.ref, num: p.num, side: s, npth: p.type === 'np_thru_hole',
                  x1: gx - w / 2, x2: gx + w / 2, y1: gy - h / 2, y2: gy + h / 2 });
    }
  }
}

// ---- 丝印元素 ----
const silk = [];   // { tag, side, kind:'line'|'rect'|'text', bbox, seg? }
const sideOf = (l) => (l === 'B.SilkS' ? 'B' : (l === 'F.SilkS' ? 'F' : null));
const textBox = (t) => {
  const { x, y, size: sz, text } = t;
  // 字宽：窄体字(sizeW < 0.62×字高)按 sizeW 计，否则沿用 0.62×字高 的等宽字体估算
  const adv = (t.sizeW && t.sizeW < sz * 0.62) ? t.sizeW : sz * 0.62;
  const half = Math.max(sz * 0.5, String(text).length * adv / 2);
  const a = t.anchor || 'middle';
  const rr = Math.round(((t.rot % 360) + 360) % 360);
  if (rr === 90 || rr === 270) {
    // 竖排：字高沿 x（半高 0.6×字号），长度沿 y。rot 90 = 基线朝下读，rot 270 = 朝上读
    let y0;
    if (rr === 90) y0 = a === 'start' ? y : (a === 'end' ? y - 2 * half : y - half);
    else y0 = a === 'start' ? y - 2 * half : (a === 'end' ? y : y - half);
    return { x1: x - sz * 0.6, x2: x + sz * 0.6, y1: y0, y2: y0 + 2 * half };
  }
  const x1 = (a === 'start') ? x : (a === 'end' ? x - 2 * half : x - half);
  return { x1, x2: x1 + 2 * half, y1: y - sz, y2: y };
};

for (const fp of board.fp) {
  for (const e of fp.gfx) {
    const sd = sideOf(e.layer);
    if (!sd) continue;
    if (e.kind === 'fp_line') {
      const a = tf(fp, e.x1, e.y1), b = tf(fp, e.x2, e.y2);
      silk.push({ tag: `${fp.ref} 线`, owner: fp.ref, side: sd, kind: 'line', seg: { x1: a[0], y1: a[1], x2: b[0], y2: b[1] }, w: 0.15,
                  bbox: { x1: Math.min(a[0], b[0]) - 0.08, x2: Math.max(a[0], b[0]) + 0.08, y1: Math.min(a[1], b[1]) - 0.08, y2: Math.max(a[1], b[1]) + 0.08 } });
    } else if (e.kind === 'fp_circle') {
      const c = tf(fp, e.cx, e.cy);
      silk.push({ tag: `${fp.ref} 圆`, owner: fp.ref, side: sd, kind: 'rect',
                  bbox: { x1: c[0] - e.r - 0.08, x2: c[0] + e.r + 0.08, y1: c[1] - e.r - 0.08, y2: c[1] + e.r + 0.08 } });
    }
  }
  for (const t of fp.texts) {
    const sd = sideOf(t.layer);
    if (!sd) continue;
    const q = tf(fp, t.x, t.y);
    // 背面封装文字的角度：与 render_svg.js 保持一致，直接用文件里的角度
    const box = textBox({ ...t, x: q[0], y: q[1], rot: t.rot });
    silk.push({ tag: `${fp.ref} 文字"${t.text}"`, owner: fp.ref, side: sd, kind: 'text', bbox: box });
  }
}
for (const g of board.grLines) {
  const sd = sideOf(g.layer);
  if (!sd) continue;
  silk.push({ tag: `板级线`, side: sd, kind: 'line', seg: { x1: g.x1, y1: g.y1, x2: g.x2, y2: g.y2 }, w: 0.15,
              bbox: { x1: Math.min(g.x1, g.x2) - 0.08, x2: Math.max(g.x1, g.x2) + 0.08, y1: Math.min(g.y1, g.y2) - 0.08, y2: Math.max(g.y1, g.y2) + 0.08 } });
}
for (const t of board.grTexts) {
  const sd = sideOf(t.layer);
  if (!sd) continue;
  const box = textBox({ x: t.x, y: t.y, size: 1.6, text: t.text, rot: 0 });
  silk.push({ tag: `板级文字"${t.text}"`, side: sd, kind: 'text', bbox: box });
}

// ---- 几何工具 ----
const rectD = (a, b) => {
  const dx = Math.max(Math.max(a.x1 - b.x2, b.x1 - a.x2), 0);
  const dy = Math.max(Math.max(a.y1 - b.y2, b.y1 - a.y2), 0);
  if (dx === 0 && dy === 0) {
    // 相交：返回负的重叠深度（取较大方向的重叠量）
    const ox = Math.min(a.x2 - b.x1, b.x2 - a.x1);
    const oy = Math.min(a.y2 - b.y1, b.y2 - a.y1);
    return -Math.min(ox, oy);
  }
  return Math.hypot(dx, dy);
};
const ptSegD = (px, py, s) => {
  const dx = s.x2 - s.x1, dy = s.y2 - s.y1;
  const l2 = dx * dx + dy * dy;
  if (l2 < 1e-12) return Math.hypot(px - s.x1, py - s.y1);
  let t = ((px - s.x1) * dx + (py - s.y1) * dy) / l2;
  t = Math.max(0, Math.min(1, t));
  return Math.hypot(px - (s.x1 + t * dx), py - (s.y1 + t * dy));
};
const segRectD = (s, r) => {
  if (s.x1 >= r.x1 && s.x1 <= r.x2 && s.y1 >= r.y1 && s.y1 <= r.y2) return 0;
  if (s.x2 >= r.x1 && s.x2 <= r.x2 && s.y2 >= r.y1 && s.y2 <= r.y2) return 0;
  return Math.min(
    ptSegD(r.x1, r.y1, s), ptSegD(r.x2, r.y1, s), ptSegD(r.x2, r.y2, s), ptSegD(r.x1, r.y2, s),
    ptSegD(s.x1, s.y1, { x1: r.x1, y1: r.y1, x2: r.x2, y2: r.y1 }),
    ptSegD(s.x1, s.y1, { x1: r.x2, y1: r.y1, x2: r.x2, y2: r.y2 }),
    ptSegD(s.x1, s.y1, { x1: r.x2, y1: r.y2, x2: r.x1, y2: r.y2 }),
    ptSegD(s.x1, s.y1, { x1: r.x1, y1: r.y2, x2: r.x1, y2: r.y1 }));
};

const errs = [], warns = [];
let minPad = 1e9;
for (const s of silk) {
  for (const p of pads) {
    if (s.side !== p.side) continue;
    // 元素属于该封装自己时的豁免：定位孔的外圈丝印本就绕着孔；本体轮廓/极性标记允许压到自家人焊盘 0.3mm 以内
    const own = s.owner === p.ref;
    if (own && p.npth) continue;
    const d = s.kind === 'line' ? segRectD(s.seg, p) - s.w / 2 : rectD(s.bbox, p);
    if (d < minPad) minPad = d;
    // 通孔焊盘在背面同样有阻焊开窗，丝印压上去会被裁掉 -> 一并报错
    if (d < -0.001 && !(own && s.kind === 'line' && d > -0.3)) errs.push(`${s.tag} 压在焊盘 ${p.ref}.${p.num} 上 (${d.toFixed(2)}mm)`);
    else if (d >= -0.001 && d < 0.12) warns.push(`${s.tag} 距焊盘 ${p.ref}.${p.num} 仅 ${d.toFixed(2)}mm`);
  }
}
// 丝印文字互相重叠
const texts = silk.filter((s) => s.kind === 'text');
for (let i = 0; i < texts.length; i++) {
  for (let j = i + 1; j < texts.length; j++) {
    if (texts[i].side !== texts[j].side) continue;
    const d = rectD(texts[i].bbox, texts[j].bbox);
    if (d < -0.05) errs.push(`${texts[i].tag} 与 ${texts[j].tag} 文字重叠 (${d.toFixed(2)}mm)`);
  }
}

if (warns.length) {
  const uniq = [...new Set(warns)];
  console.log(`提示: ${uniq.length} 处丝印距焊盘 < 0.12mm（不阻断）`);
  uniq.slice(0, 12).forEach((w) => console.log('  ! ' + w));
}
if (errs.length) {
  console.log(`丝印重叠自检: 失败 ${errs.length} 处`);
  errs.forEach((e) => console.log('  ✗ ' + e));
  process.exit(1);
}
console.log(`丝印重叠自检: 通过（丝印-焊盘 最小间距 ${minPad.toFixed(2)}mm，文字互不重叠）`);
