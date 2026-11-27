'use strict';
// 丝印越界自检：解析 render_front.svg / render_back.svg（坐标已是板面 mm），
// 检查所有丝印（#e8e8e8 线/圆 + #e0d24a 文字）是否落在板框内并留出边距。
// 用法: node check_silk.js   （先跑 render_svg.js）
// 退出码: 0 = 通过, 1 = 有丝印越界
const fs = require('fs');
const path = require('path');

const dir = __dirname;
const MARGIN = 0.5;          // 硬性要求：丝印距板边至少 0.5mm
const WARN = 1.0;            // 建议：1.0mm

let fail = 0, warn = 0, minMargin = 1e9;

for (const file of ['render_front.svg', 'render_back.svg']) {
  const p = path.join(dir, file);
  if (!fs.existsSync(p)) { console.log(`${file}: 不存在，跳过`); continue; }
  const s = fs.readFileSync(p, 'utf8');
  const mBoard = s.match(/<rect x="0" y="0" width="([\d.]+)" height="([\d.]+)" fill="#101418"/);
  if (!mBoard) { console.log(`${file}: 找不到板框矩形`); fail++; continue; }
  const W = +mBoard[1], H = +mBoard[2];
  const body = s.slice(s.indexOf('>') + 1);
  const bad = [], near = [];
  const note = (tag, x1, y1, x2, y2) => {
    const d = Math.min(x1, y1, W - x2, H - y2);
    if (d < minMargin) minMargin = d;
    if (d < MARGIN) bad.push(`${tag} 边距 ${d.toFixed(2)}mm  @(${x1.toFixed(2)},${y1.toFixed(2)})-(${x2.toFixed(2)},${y2.toFixed(2)})`);
    else if (d < WARN) near.push(`${tag} 边距 ${d.toFixed(2)}mm`);
  };

  // 丝印线（渲染里丝印=#e0d24a；板框=#e8e8e8，不参与检查）
  for (const m of body.matchAll(/<line x1="([-\d.]+)" y1="([-\d.]+)" x2="([-\d.]+)" y2="([-\d.]+)" stroke="#e0d24a"/g)) {
    const [x1, y1, x2, y2] = [+m[1], +m[2], +m[3], +m[4]];
    note('line', Math.min(x1, x2), Math.min(y1, y2), Math.max(x1, x2), Math.max(y1, y2));
  }
  // 丝印圆（定位孔外圈、开关丝印）
  for (const m of body.matchAll(/<circle cx="([-\d.]+)" cy="([-\d.]+)" r="([-\d.]+)"[^>]*stroke="#e0d24a"/g)) {
    const [x, y, r] = [+m[1], +m[2], +m[3]];
    note('circle', x - r, y - r, x + r, y + r);
  }
  // 丝印文字：字宽默认≈0.62×字号；窄体字(data-w < 0.62×字号)按 data-w 计。
  // data-rot=90/270 时文字竖排，长度沿 y：90=基线朝下，270=基线朝上。
  for (const m of body.matchAll(/<text x="([-\d.]+)" y="([-\d.]+)"[^>]*?fill="#e0d24a"[^>]*?font-size="([\d.]+)"[^>]*?data-w="([\d.]+)"[^>]*?data-rot="(\d+)"[^>]*?data-anchor="(\w+)"[^>]*?>([^<]*)<\/text>/g)) {
    const x = +m[1], y = +m[2], sz = +m[3], dw = +m[4], rot = +m[5], anchor = m[6], t = m[7];
    const adv = (dw > 0 && dw < sz * 0.62) ? dw : sz * 0.62;
    const halfLen = Math.max(sz * 0.5, t.length * adv / 2);
    const x0 = anchor === 'start' ? x : (anchor === 'end' ? x - 2 * halfLen : x - halfLen);
    if (rot === 90 || rot === 270) {
      // 竖排：长度沿 y，字高沿 x（半高约 0.6×字号）
      const y0 = (rot === 90)
        ? (anchor === 'start' ? y : (anchor === 'end' ? y - 2 * halfLen : y - halfLen))
        : (anchor === 'start' ? y - 2 * halfLen : (anchor === 'end' ? y : y - halfLen));
      note(`text "${t}"`, x - sz * 0.6, y0, x + sz * 0.6, y0 + 2 * halfLen);
    } else {
      note(`text "${t}"`, x0, y - sz, x0 + 2 * halfLen, y);
    }
  }

  if (bad.length) {
    fail += bad.length;
    console.log(`${file}: 丝印越界/贴边 ${bad.length} 处`);
    bad.forEach((b) => console.log('  ✗ ' + b));
  } else {
    console.log(`${file}: 丝印全部在板内（边距 >= ${MARGIN}mm） ✓`);
  }
  if (near.length) {
    warn += near.length;
    console.log(`  (提示: ${near.length} 处边距 < ${WARN}mm)`);
  }
}

console.log(fail ? `\n丝印自检: 失败 ${fail} 处` : `\n丝印自检: 通过（最小边距 ${minMargin.toFixed(2)} mm）`);
process.exit(fail ? 1 : 0);
