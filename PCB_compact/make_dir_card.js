'use strict';
// 生成 J_EXP 丝印方向参考卡：同一组脚名按 4 种角度(0/90/180/270)绘制。
// 角度 = calc.kicad_pcb 里 fp_text 的 rot 原值，画法同 render_svg.js（SVG rotate 原值）。
// 用途：和立创EDA 里的实际显示对照，确定 LCEDA 用的是哪种角度解释。
const fs = require('fs');
const path = require('path');

const kinds = [
  { rot: 0,   tag: '①', note: '0°（横排）', read: '从左往右' },
  { rot: 90,  tag: '②', note: '90°（当前文件）', read: '从上往下读，字头朝右' },
  { rot: 180, tag: '③', note: '180°', read: '倒着的横排' },
  { rot: 270, tag: '④', note: '270°', read: '从下往上读，字头朝左' }
];
const names = ['3V3', 'GND', 'T_CS', 'T_CLK', 'T_SDI', 'PA11'];

const PW = 400, PH = 640, M = 20;
const W = M * 2 + PW * 4, H = PH + 150;
const out = [];
out.push(`<svg xmlns="http://www.w3.org/2000/svg" width="${W}" height="${H}" viewBox="0 0 ${W} ${H}" font-family="'Microsoft YaHei','Segoe UI',sans-serif">`);
out.push(`<rect width="${W}" height="${H}" fill="#0f1319"/>`);
out.push(`<text x="${M}" y="42" fill="#e6eff6" font-size="28" font-weight="600">J_EXP 脚名方向参考卡（1x12 竖排；pin1 在最上，pin12 在最下）</text>`);
out.push(`<text x="${M}" y="76" fill="#8fa3b0" font-size="18">左边是脚名、右边圆点是焊盘。角度值 = calc.kicad_pcb 里 fp_text 的 rot 原值。</text>`);

kinds.forEach((k, i) => {
  const x0 = M + i * PW;
  out.push(`<rect x="${x0}" y="96" width="${PW - 12}" height="${PH}" rx="10" fill="#151b23" stroke="#2a3742"/>`);
  out.push(`<text x="${x0 + 18}" y="134" fill="#e0d24a" font-size="30" font-weight="700">${k.tag}  ${k.rot}°</text>`);
  out.push(`<text x="${x0 + 18}" y="162" fill="#8fa3b0" font-size="17">${k.note}</text>`);
  out.push(`<text x="${x0 + 18}" y="186" fill="#7fe0c0" font-size="17">${k.read}</text>`);
  const px = x0 + 320, tx = x0 + 165;
  const p0 = 240, gap = 76;
  for (let j = 0; j < names.length; j++) {
    const py = p0 + j * gap;
    out.push(`<circle cx="${px}" cy="${py}" r="14" fill="#3f8fd0"/>`);
    out.push(`<text x="${px + 26}" y="${py + 6}" fill="#5d707d" font-size="15">${j * 2 + 1}</text>`);
    const tr = k.rot ? ` transform="rotate(${k.rot} ${tx} ${py})"` : '';
    out.push(`<text x="${tx}" y="${py + 10}" fill="#e0d24a" font-size="32" text-anchor="middle"${tr}>${names[j]}</text>`);
  }
});
out.push(`<text x="${M}" y="${H - 22}" fill="#8fa3b0" font-size="17">读法：② 每个字名都是 3 在上、末位在下；④ 正好反过来。看立创EDA 里 J_EXP 那列像哪一格。</text>`);
out.push(`</svg>`);
fs.writeFileSync(path.join(__dirname, 'jexp_dir_card.svg'), out.join('\n'), 'utf8');
console.log(`jexp_dir_card.svg 写出: ${W} x ${H}`);
