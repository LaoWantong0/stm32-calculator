'use strict';
// 生成 board_final.svg / board_final.png：正面 + 背面（丝印 + 走线 + 焊盘）对照图。
// 用法: node make_final.js   （先跑 render_svg.js），再用 Edge 截图成 png。
const fs = require('fs');
const path = require('path');
const dir = __dirname;

const inner = (f) => {
  const s = fs.readFileSync(path.join(dir, f), 'utf8');
  const m = s.match(/<svg[^>]*>([\s\S]*)<\/svg>/);
  return m ? m[1].trim() : '';
};

const M = 40;                 // 外边距
const PW = 1560;              // 每块板图宽度
const PH = Math.round(PW * 94 / 88); // 86x92 板 + 1mm 视框
const titleH = 128;
const legendH = 64;
const W = M * 2 + PW * 2 + 40;
const H = titleH + PH + legendH + M;

const T = (x, y, s, o = {}) => {
  const { size = 20, fill = '#a9bcc9', weight = 400, anchor = 'start' } = o;
  return `<text x="${x}" y="${y}" font-size="${size}" fill="${fill}" font-weight="${weight}" text-anchor="${anchor}"`
    + ` font-family="'Microsoft YaHei','Segoe UI',sans-serif">${s}</text>`;
};

const out = [];
out.push(`<svg xmlns="http://www.w3.org/2000/svg" width="${W}" height="${H}" viewBox="0 0 ${W} ${H}" font-family="'Microsoft YaHei','Segoe UI',sans-serif">`);
out.push(`<defs>
  <radialGradient id="bg" cx="50%" cy="0%" r="120%">
    <stop offset="0%" stop-color="#161d26"/><stop offset="70%" stop-color="#090c10"/>
  </radialGradient>
</defs>`);
out.push(`<rect width="${W}" height="${H}" fill="url(#bg)"/>`);
out.push(T(M, 58, 'M-PAD 86 × 92 mm · 打样确认图（丝印 + 走线 + 焊盘）', { size: 34, fill: '#e6eff6', weight: 600 }));
out.push(T(M, 86, '按 calc.kicad_pcb 实际几何渲染，比例 12 px/mm；背面图为从背面看的镜像视图', { size: 18, fill: '#8fa3b0' }));

const panels = [
  { x: M, tag: '正面 F.Cu', fill: '#7fc0ef', bg: '#1d3b57', bd: '#2b5678', file: 'render_front.svg',
    note: '21 键 + 竖排屏座 + 4×M3 孔' },
  { x: M + PW + 40, tag: '背面 B.Cu', fill: '#e8b57a', bg: '#3b2b1d', bd: '#6b4a2b', file: 'render_back.svg',
    note: '模块座 ×2（40 脚带标注）+ J_EXP + 电池/升压' }
];
const imgY = titleH;
for (const p of panels) {
  const tw = p.tag.length * 17 + 26;
  out.push(`<rect x="${p.x}" y="${imgY - 30}" width="${tw}" height="26" rx="13" fill="${p.bg}" stroke="${p.bd}"/>`);
  out.push(T(p.x + tw / 2, imgY - 12, p.tag, { size: 16, fill: p.fill, weight: 600, anchor: 'middle' }));
  out.push(T(p.x + tw + 14, imgY - 12, p.note, { size: 16, fill: '#7f929e' }));
  out.push(`<rect x="${p.x - 1}" y="${imgY - 1}" width="${PW + 2}" height="${PH + 2}" rx="8" fill="none" stroke="#2a3742"/>`);
  out.push(`<svg x="${p.x}" y="${imgY}" width="${PW}" height="${PH}" viewBox="-1 -1 88 94" preserveAspectRatio="xMidYMid meet">`);
  out.push(inner(p.file));
  out.push('</svg>');
}

// 图例
const legendY = imgY + PH + 44;
const legend = [
  ['#c8695a', 'F.Cu 焊盘'], ['#3f8fd0', 'B.Cu 焊盘'], ['#d04a3a', 'F.Cu 走线'],
  ['#3f8fd0', 'B.Cu 走线'], ['#e0d24a', '丝印'], ['#e8e8e8', '板框 / 定位孔'], ['#2f4f3f', 'GND 铺铜边界']
];
let lx = M;
for (const [c, s] of legend) {
  out.push(`<rect x="${lx}" y="${legendY - 13}" width="20" height="12" rx="3" fill="${c}"/>`);
  out.push(T(lx + 28, legendY, s, { size: 17, fill: '#9fb1bd' }));
  lx += 28 + s.length * 17 + 34;
}
out.push('</svg>');
fs.writeFileSync(path.join(dir, 'board_final.svg'), out.join('\n'), 'utf8');
console.log(`board_final.svg 写出: ${W} x ${H}`);
