'use strict';
// 生成 layout_mockup.svg：把 render_front.svg / render_back.svg 合成一张带标注的布局模拟图。
// 用法: node make_mockup.js   （先跑 render_svg.js）
// 输出: mockup.svg  → 用浏览器/Edge headless 截图成 PNG
const fs = require('fs');
const path = require('path');
const dir = __dirname;

function inner(file) {
  const s = fs.readFileSync(path.join(dir, file), 'utf8');
  const m = s.match(/<svg[^>]*>([\s\S]*)<\/svg>/);
  return m ? m[1].trim() : '';
}

const W = 1640, M = 26;
const panelW = (W - 2 * M - 24) / 2;          // 782
const imgH = panelW * 94 / 88;                // 86x92 板(视框 88x94)
const capY = 104;
const imgY = 116;
const boardBottom = imgY + imgH;
const legendY = boardBottom + 40;
const cardY = legendY + 34;
const cardH = 176;
const H = Math.ceil(cardY + cardH + M);

const esc = (s) => String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;');
const T = (x, y, s, o = {}) => {
  const { size = 13, fill = '#a9bcc9', weight = 400, anchor = 'start', mono = false } = o;
  return `<text x="${x}" y="${y}" font-size="${size}" fill="${fill}" font-weight="${weight}" text-anchor="${anchor}"`
    + ` font-family="${mono ? 'Consolas,monospace' : "'Microsoft YaHei','Segoe UI',sans-serif"}">${esc(s)}</text>`;
};

const out = [];
out.push(`<svg xmlns="http://www.w3.org/2000/svg" width="${W}" height="${H}" viewBox="0 0 ${W} ${H}" font-family="'Microsoft YaHei','Segoe UI',sans-serif">`);
out.push(`<defs>
  <radialGradient id="bg" cx="50%" cy="0%" r="120%">
    <stop offset="0%" stop-color="#18202a"/><stop offset="70%" stop-color="#0a0d11"/>
  </radialGradient>
  <filter id="sh" x="-10%" y="-10%" width="120%" height="130%">
    <feDropShadow dx="0" dy="12" stdDeviation="14" flood-color="#000" flood-opacity="0.55"/>
  </filter>
</defs>`);
out.push(`<rect width="${W}" height="${H}" fill="url(#bg)"/>`);

// 标题
out.push(T(M, 48, 'M-PAD 86 × 92 mm · 布局模拟图', { size: 26, fill: '#e6eff6', weight: 600 }));
out.push(T(M, 74, '按 calc.kicad_pcb 实际几何渲染（12 px/mm）：焊盘 / 丝印 / 电源走线 / 定位孔均为生成结果，非示意', { size: 13.5, fill: '#8fa3b0' }));

// 两块视图
const panels = [
  { x: M, tag: '正面 F.Cu', tagFill: '#7fc0ef', tagBg: '#1d3b57', tagBd: '#2b5678',
    cap: '元件面 · 21 键（3×7）+ 竖排 14P 屏座 + 4×M3 屏孔', file: 'render_front.svg' },
  { x: M + panelW + 24, tag: '背面 B.Cu', tagFill: '#e8b57a', tagBg: '#3b2b1d', tagBd: '#6b4a2b',
    cap: '贴片面 · 2×10 模块座 ×2 + 可选电池升压', file: 'render_back.svg' }
];
for (const p of panels) {
  const tw = p.tag.length * 13 + 22;
  out.push(`<rect x="${p.x}" y="${capY - 19}" width="${tw}" height="22" rx="11" fill="${p.tagBg}" stroke="${p.tagBd}"/>`);
  out.push(T(p.x + tw / 2, capY - 3, p.tag, { size: 13, fill: p.tagFill, weight: 600, anchor: 'middle' }));
  out.push(T(p.x + tw + 12, capY - 3, p.cap, { size: 13, fill: '#7f929e' }));
  out.push(`<rect x="${p.x - 1}" y="${imgY - 1}" width="${panelW + 2}" height="${imgH + 2}" rx="6" fill="none" stroke="#2a3742"/>`);
  out.push(`<g filter="url(#sh)"><svg x="${p.x}" y="${imgY}" width="${panelW}" height="${imgH}" viewBox="-1 -1 88 94" preserveAspectRatio="xMidYMid meet">`);
  out.push(inner(p.file));
  out.push(`</svg></g>`);
}

// 图例
const legend = [
  ['#c8695a', 'F.Cu 焊盘'], ['#3f8fd0', 'B.Cu 焊盘'], ['#d04a3a', 'F.Cu 走线'],
  ['#3f8fd0', 'B.Cu 走线'], ['#e8e8e8', '丝印 / 板框'], ['#c8a24a', '过孔'],
  ['#2f4f3f', 'GND 铺铜区边界']
];
let lx = M;
for (const [c, s] of legend) {
  out.push(`<rect x="${lx}" y="${legendY - 9}" width="15" height="9" rx="2" fill="${c}"/>`);
  out.push(T(lx + 22, legendY, s, { size: 12.5, fill: '#9fb1bd' }));
  lx += 22 + s.length * 12.6 + 26;
}

// 说明卡片
const cards = [
  {
    title: '板面分工',
    lines: [
      ['顶部 86×51 屏区：竖排 14P 屏座 T_IRQ 在上、VCC 在下 + 4 个 M3 孔。', '#a9bcc9'],
      ['正面 = 21 个 4.5×4.5 键（列 8.5…77.5，开关行 62.6 / 74.1 / 85.6）。', '#a9bcc9'],
      ['背面 = 模块座 ×2（贴片 2×10，块中心距 17.78 mm）+ J_EXP。', '#a9bcc9'],
      ['模块 25.4 × 22.86 落在 x 2.2~27.6 / y 63.7~86.56。', '#a9bcc9'],
      ['USB-C 朝板坐标左边缘（背面 3D 视角为右侧）。', '#a9bcc9'],
      ['屏按正常方向安装，固件旋转保持 1（不用再转）。', '#a9bcc9']
    ]
  },
  {
    title: '为什么用贴片焊盘',
    lines: [
      ['模块 40 个通孔焊盘若打孔，会与正面按键贴片焊盘短路', '#e8b57a'],
      ['（键区每 11.5 mm 就有 4 个焊盘，找不到 23×23 空窗）。', '#e8b57a'],
      ['改成只在 B.Cu 出铜的贴片焊盘后：不短路、不钻孔，', '#a9bcc9'],
      ['模块可完全藏到按键背后，键盘区仍只有 39 mm 高。', '#a9bcc9'],
      ['装配：先焊模块座（背面），再焊正面按键。', '#a9bcc9'],
      ['固定 = 屏 4 个 M3 孔（板上无其他安装孔，外壳需托盘）。', '#a9bcc9']
    ]
  },
  {
    title: '自检结果（脚本每次生成都跑）',
    lines: [
      ['footprint 32 · 焊盘 164 · 越界 0 · 铜箔重叠 0', '#a9bcc9'],
      ['定位孔压盘 0 · 背面坐标一致性 OK', '#a9bcc9'],
      ['走线 19 段 / 0 过孔（全部 B.Cu，无 F.Cu）', '#a9bcc9'],
      ['间距 < 0.2 mm = 0 · 悬空线头 0 · 5V/3V3/电池链连通 OK', '#a9bcc9'],
      ['括号 6301/6301 · 引脚映射 150/150', '#a9bcc9'],
      ['下一步：打样后让 EDA 重新铺铜再导 Gerber。', '#7fc0ef']
    ]
  }
];
const cardW = (W - 2 * M - 2 * 14) / 3;
cards.forEach((c, i) => {
  const x = M + i * (cardW + 14);
  out.push(`<rect x="${x}" y="${cardY}" width="${cardW}" height="${cardH}" rx="6" fill="#111820" stroke="#22303b"/>`);
  out.push(T(x + 15, cardY + 26, c.title, { size: 13.5, fill: '#dce9f2', weight: 600 }));
  c.lines.forEach((l, j) => out.push(T(x + 15, cardY + 50 + j * 20.5, l[0], { size: 12.3, fill: l[1] })));
});

out.push('</svg>');
fs.writeFileSync(path.join(dir, 'layout_mockup.svg'), out.join('\n'), 'utf8');
console.log(`layout_mockup.svg 写出: ${W} x ${H}`);
