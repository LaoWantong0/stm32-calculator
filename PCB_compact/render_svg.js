// 无依赖 KiCad .kicad_pcb -> SVG 渲染器（仅用于本仓库自检/目视复核，不参与制板）
// 用法: node render_svg.js [calc.kicad_pcb]
// 输出: render_front.svg / render_back.svg （back 视图中“背面元件”按 KiCad 语义镜像展开）
'use strict';
const fs = require('fs');
const path = require('path');

// ---------------------------------------------------------------- S 表达式解析
function parse(text) {
  let i = 0;
  const n = text.length;
  function skip() {
    while (i < n) {
      const c = text[i];
      if (c === ';') { while (i < n && text[i] !== '\n') i++; }
      else if (c === ' ' || c === '\t' || c === '\r' || c === '\n') i++;
      else break;
    }
  }
  function atom() {
    if (text[i] === '"') {
      i++;
      let s = '';
      while (i < n && text[i] !== '"') {
        if (text[i] === '\\') { i++; s += text[i++]; } else s += text[i++];
      }
      i++;
      return s;
    }
    let s = '';
    while (i < n && !' \t\r\n()'.includes(text[i])) s += text[i++];
    return s;
  }
  function node() {
    skip();
    if (text[i] !== '(') return atom();
    i++;
    const list = [];
    for (;;) {
      skip();
      if (i >= n) throw new Error('unexpected EOF');
      if (text[i] === ')') { i++; break; }
      list.push(node());
    }
    return list;
  }
  const out = [];
  for (;;) {
    skip();
    if (i >= n) break;
    out.push(node());
  }
  return out;
}
const isList = (v) => Array.isArray(v);
const head = (v) => (isList(v) && typeof v[0] === 'string' ? v[0] : '');
const kids = (v, name) => v.filter((c) => isList(c) && head(c) === name);
const kid = (v, name) => kids(v, name)[0];
const num = (v) => Number(v);

function firstNumberPair(list) {
  // 取 (at x y [rot])
  if (!list) return null;
  const xs = list.slice(1).filter((v) => !isList(v));
  if (xs.length < 2) return null;
  return [num(xs[0]), num(xs[1]), xs.length > 2 ? num(xs[2]) : 0];
}

// ---------------------------------------------------------------- 提取板数据
function loadBoard(file) {
  const tree = parse(fs.readFileSync(file, 'utf8'));
  const root = tree.find((v) => isList(v) && head(v) === 'kicad_pcb');
  if (!root) throw new Error('不是 kicad_pcb 文件');

  const board = { fp: [], tracks: [], vias: [], grLines: [], grTexts: [], zones: [] };

  for (const item of kids(root, 'gr_line')) {
    const s = firstNumberPair(kid(item, 'start'));
    const e = firstNumberPair(kid(item, 'end'));
    board.grLines.push({ x1: s[0], y1: s[1], x2: e[0], y2: e[1], layer: kid(item, 'layer')[1] });
  }
  for (const item of kids(root, 'gr_text')) {
    const p = firstNumberPair(kid(item, 'at'));
    board.grTexts.push({ text: item[1], x: p[0], y: p[1], layer: kid(item, 'layer')[1] });
  }
  for (const item of kids(root, 'segment')) {
    const s = firstNumberPair(kid(item, 'start'));
    const e = firstNumberPair(kid(item, 'end'));
    board.tracks.push({ x1: s[0], y1: s[1], x2: e[0], y2: e[1], w: num(kid(item, 'width')[1]), layer: kid(item, 'layer')[1] });
  }
  for (const item of kids(root, 'via')) {
    const p = firstNumberPair(kid(item, 'at'));
    board.vias.push({ x: p[0], y: p[1], size: num(kid(item, 'size')[1]), drill: num(kid(item, 'drill')[1]) });
  }
  for (const item of kids(root, 'zone')) {
    const poly = kid(item, 'polygon');
    const pts = kids(kid(poly, 'pts'), 'xy').map((p) => [num(p[1]), num(p[2])]);
    board.zones.push({ layer: kid(item, 'layer')[1], pts });
  }

  for (const fpItem of kids(root, 'footprint')) {
    const at = firstNumberPair(kid(fpItem, 'at'));
    const layer = kid(fpItem, 'layer')[1];
    const back = layer === 'B.Cu';
    const fp = { x: at[0], y: at[1], back, ref: '', pads: [], gfx: [], texts: [] };

    for (const t of kids(fpItem, 'fp_text')) {
      const p = firstNumberPair(kid(t, 'at'));
      const layer2 = kid(t, 'layer')[1];
      const hide = t.some((v) => v === 'hide');
      if (t[1] === 'reference') { fp.ref = t[2]; fp.hasRefText = !hide; fp.refHidden = hide; }
      if (hide) continue;
      // 字号: (effects (font (size h w) (thickness ..)))
      let tsz = 1.0, tw = 1.0;
      const eff = kid(t, 'effects');
      const font = eff && kid(eff, 'font');
      const sz = font && kid(font, 'size');
      if (sz) { tsz = num(sz[1]); tw = num(sz[2]); }
      let anchor = 'middle';
      const jf = eff && kid(eff, 'justify');
      if (jf) {
        const toks = jf.slice(1);
        if (toks.includes('left')) anchor = 'start';
        else if (toks.includes('right')) anchor = 'end';
      }
      fp.texts.push({ text: t[2], x: p[0], y: p[1], rot: p[2] || 0, size: tsz, sizeW: tw, layer: layer2, anchor });
    }
    for (const p of kids(fpItem, 'pad')) {
      const pat = firstNumberPair(kid(p, 'at'));
      const size = kid(p, 'size');
      const drill = kid(p, 'drill');
      const netL = kid(p, 'net');
      fp.pads.push({
        num: p[1], type: p[2], shape: p[3],
        x: pat[0], y: pat[1], rot: pat[2] || 0,
        w: num(size[1]), h: num(size[2]),
        drill: drill ? num(drill[1]) : 0,
        layers: kids(p, 'layers').length ? p.find((v) => isList(v) && head(v) === 'layers').slice(1) : [],
        net: netL ? netL[2] : '',
        // 圆/椭圆引脚用于绘制
        isCircle: p[3] === 'circle'
      });
    }
    for (const kind of ['fp_line', 'fp_circle', 'fp_poly', 'fp_arc', 'fp_rect']) {
      for (const g of kids(fpItem, kind)) {
        const layer2 = kid(g, 'layer');
        if (!layer2) continue;
        const e = { kind, layer: layer2[1] };
        if (kind === 'fp_line') {
          const s = firstNumberPair(kid(g, 'start'));
          const en = firstNumberPair(kid(g, 'end'));
          e.x1 = s[0]; e.y1 = s[1]; e.x2 = en[0]; e.y2 = en[1];
        } else if (kind === 'fp_circle') {
          const c = firstNumberPair(kid(g, 'center'));
          const en = firstNumberPair(kid(g, 'end'));
          e.cx = c[0]; e.cy = c[1];
          e.r = Math.hypot(en[0] - c[0], en[1] - c[1]);
        } else if (kind === 'fp_rect') {
          const s = firstNumberPair(kid(g, 'start'));
          const en = firstNumberPair(kid(g, 'end'));
          e.x1 = s[0]; e.y1 = s[1]; e.x2 = en[0]; e.y2 = en[1];
        } else if (kind === 'fp_poly') {
          e.pts = kids(kid(g, 'pts'), 'xy').map((p) => [num(p[1]), num(p[2])]);
        } else e.skip = true;
        if (e.layer === 'F.SilkS' || e.layer === 'B.SilkS') fp.gfx.push(e);
      }
    }
    board.fp.push(fp);
  }
  return board;
}

// ---------------------------------------------------------------- 坐标变换
// 关键：KiCad 背面 footprint 的文件坐标是“封装局部坐标”，渲染时绕 X 轴翻转：
//   板坐标 = (fp.x + local.x, fp.y - local.y)
// 正面：板坐标 = (fp.x + local.x, fp.y + local.y)
function tf(fp, x, y) {
  // 文件里的封装局部坐标已按面写好：正面原样、背面 x 取反；
  // 两种情况下板坐标都是 fp + local（KiCad 实测：翻面只镜像 X，y 不变）。
  return [fp.x + x, fp.y + y];
}

// ---------------------------------------------------------------- SVG 输出
function render(board, side, outFile) {
  const W = Math.max(...board.grLines.flatMap((g) => [g.x1, g.x2])) || 100;
  const H = Math.max(...board.grLines.flatMap((g) => [g.y1, g.y2])) || 100;
  const isBack = side === 'B';
  const parts = [];
  const P = (x, y) => `${x.toFixed(3)} ${y.toFixed(3)}`;
  const flipX = isBack; // 背面视图：左右翻转，模拟“翻过来看”
  const X = (x) => (flipX ? W - x : x);

  parts.push(`<rect x="0" y="0" width="${W}" height="${H}" fill="#101418"/>`);

  // 板框
  for (const g of board.grLines) {
    if (g.layer !== 'Edge.Cuts') continue;
    parts.push(`<line x1="${X(g.x1).toFixed(3)}" y1="${g.y1}" x2="${X(g.x2).toFixed(3)}" y2="${g.y2}" stroke="#e8e8e8" stroke-width="0.25"/>`);
  }
  // 板级丝印(gr_line on F/B.SilkS，绝对坐标、不受封装镜像影响)
  for (const g of board.grLines) {
    if (g.layer !== 'F.SilkS' && g.layer !== 'B.SilkS') continue;
    if ((g.layer === 'B.SilkS') !== isBack) continue;
    parts.push(`<line x1="${X(g.x1).toFixed(3)}" y1="${g.y1}" x2="${X(g.x2).toFixed(3)}" y2="${g.y2}" stroke="#e0d24a" stroke-width="0.15"/>`);
  }
  // GND 区(仅边框示意)
  for (const z of board.zones) {
    if ((z.layer === 'F.Cu') !== !isBack) continue;
    const d = z.pts.map((p, i) => `${i ? 'L' : 'M'} ${X(p[0]).toFixed(3)} ${p[1].toFixed(3)}`).join(' ') + ' Z';
    parts.push(`<path d="${d}" fill="none" stroke="#2f4f3f" stroke-width="0.15" stroke-dasharray="1 1"/>`);
  }
  // 走线
  for (const t of board.tracks) {
    const on = isBack ? t.layer === 'B.Cu' : t.layer === 'F.Cu';
    if (!on) continue;
    parts.push(`<line x1="${X(t.x1).toFixed(3)}" y1="${t.y1}" x2="${X(t.x2).toFixed(3)}" y2="${t.y2}" stroke="${isBack ? '#3f8fd0' : '#d04a3a'}" stroke-width="${t.w}" stroke-linecap="round"/>`);
  }
  // 过孔
  for (const v of board.vias) {
    parts.push(`<circle cx="${X(v.x).toFixed(3)}" cy="${v.y}" r="${v.size / 2}" fill="#c8a24a"/>`);
    parts.push(`<circle cx="${X(v.x).toFixed(3)}" cy="${v.y}" r="${v.drill / 2}" fill="#101418"/>`);
  }
  // 焊盘
  for (const fp of board.fp) {
    for (const p of fp.pads) {
      const [gx, gy] = tf(fp, p.x, p.y);
      const onThisSide = p.type === 'thru_hole' || p.type === 'npth' || (fp.back === isBack);
      if (!onThisSide) continue;
      const w = p.w, h = p.h;
      const col = p.type === 'npth' ? '#888888' : (fp.back ? '#3f8fd0' : '#d04a3a');
      if (p.isCircle) {
        parts.push(`<circle cx="${X(gx).toFixed(3)}" cy="${gy.toFixed(3)}" r="${(w / 2).toFixed(3)}" fill="${col}"/>`);
      } else if (p.shape === 'oval') {
        parts.push(`<rect x="${(X(gx) - w / 2).toFixed(3)}" y="${(gy - h / 2).toFixed(3)}" width="${w}" height="${h}" rx="${Math.min(w, h) / 2}" fill="${col}"/>`);
      } else {
        parts.push(`<rect x="${(X(gx) - w / 2).toFixed(3)}" y="${(gy - h / 2).toFixed(3)}" width="${w}" height="${h}" fill="${col}"/>`);
      }
      if (p.drill > 0) {
        parts.push(`<circle cx="${X(gx).toFixed(3)}" cy="${gy.toFixed(3)}" r="${(p.drill / 2).toFixed(3)}" fill="#101418"/>`);
      }
    }
    // 丝印
    const silkOn = isBack ? fp.back : !fp.back;
    if (silkOn) {
      for (const e of fp.gfx) {
        const col = '#e0d24a';
        if (e.kind === 'fp_line') {
          const a = tf(fp, e.x1, e.y1), b = tf(fp, e.x2, e.y2);
          parts.push(`<line x1="${X(a[0]).toFixed(3)}" y1="${a[1].toFixed(3)}" x2="${X(b[0]).toFixed(3)}" y2="${b[1].toFixed(3)}" stroke="${col}" stroke-width="0.15"/>`);
        } else if (e.kind === 'fp_circle') {
          const c = tf(fp, e.cx, e.cy);
          parts.push(`<circle cx="${X(c[0]).toFixed(3)}" cy="${c[1].toFixed(3)}" r="${e.r.toFixed(3)}" fill="none" stroke="${col}" stroke-width="0.15"/>`);
        } else if (e.kind === 'fp_rect') {
          const a = tf(fp, e.x1, e.y1), b = tf(fp, e.x2, e.y2);
          const x0 = Math.min(X(a[0]), X(b[0])), y0 = Math.min(a[1], b[1]);
          parts.push(`<rect x="${x0.toFixed(3)}" y="${y0.toFixed(3)}" width="${Math.abs(a[0] - b[0])}" height="${Math.abs(a[1] - b[1])}" fill="none" stroke="${col}" stroke-width="0.15"/>`);
        } else if (e.kind === 'fp_poly' && e.pts) {
          const d = e.pts.map((p, i) => { const q = tf(fp, p[0], p[1]); return `${i ? 'L' : 'M'} ${X(q[0]).toFixed(3)} ${q[1].toFixed(3)}`; }).join(' ') + ' Z';
          parts.push(`<path d="${d}" fill="${col}" stroke="none"/>`);
        }
      }
      // 文字（按 PCB 里的字号/角度渲染；背面视图只镜像位置，字不镜像以保证可读）
      for (const t of fp.texts) {
        const q = tf(fp, t.x, t.y);
        const tx = X(q[0]).toFixed(3);
        // 角度：立创EDA 对背面(B.SilkS)文字是把文件里的角度原样画出，
        // 所以预览也直接用原值（早先这里取反，导致预览和 LCEDA 差 180°）。
        const rot = t.rot;
        const rr = Math.round(((rot % 360) + 360) % 360);
        const tr = rr ? ` transform="rotate(${rr} ${tx} ${q[1].toFixed(3)})"` : '';
        // 字宽被压窄(sizeW < 字高)时用 textLength 收窄，预览才和 KiCad 的窄体字一致
        const tl = (t.sizeW < t.size * 0.95)
          ? ` textLength="${(String(t.text).length * t.sizeW).toFixed(3)}" lengthAdjust="spacingAndGlyphs"`
          : '';
        parts.push(`<text x="${tx}" y="${q[1].toFixed(3)}" fill="#e0d24a" font-size="${t.size.toFixed(2)}" data-w="${t.sizeW.toFixed(2)}" data-rot="${rr}" data-anchor="${t.anchor || 'middle'}" font-family="Consolas,monospace" text-anchor="${t.anchor || 'middle'}"${tl}${tr}>${String(t.text).replace(/&/g, '&amp;').replace(/</g, '&lt;')}</text>`);
      }
      // 参考号(仅当封装里没有可见的 reference 文字时补画，避免重复)
      if (fp.ref && !fp.hasRefText && !fp.refHidden && !/^(H|LX)\d$/.test(fp.ref)) {
        const r = tf(fp, 0, 0);
        parts.push(`<text x="${X(r[0]).toFixed(3)}" y="${(r[1] + 0.4).toFixed(3)}" fill="#7fe0c0" font-size="1.0" font-family="Consolas,monospace" text-anchor="middle" opacity="0.9">${fp.ref}</text>`);
      }
    }
  }
  // 板名
  for (const t of board.grTexts) {
    if (isBack) continue;
    parts.push(`<text x="${X(t.x).toFixed(3)}" y="${t.y}" fill="#e0d24a" font-size="1.6" font-family="Consolas,monospace" text-anchor="middle">${t.text}</text>`);
  }

  const svg = `<?xml version="1.0" encoding="UTF-8"?>
<svg xmlns="http://www.w3.org/2000/svg" width="${W * 12}" height="${H * 12}" viewBox="-1 -1 ${W + 2} ${H + 2}">
<g stroke-linecap="round" stroke-linejoin="round">
${parts.join('\n')}
</g>
</svg>`;
  fs.writeFileSync(outFile, svg, 'utf8');
  return { W, H };
}

if (require.main === module) {
  const file = process.argv[2] || path.join(__dirname, 'calc.kicad_pcb');
  const board = loadBoard(file);
  const a = render(board, 'F', path.join(__dirname, 'render_front.svg'));
  const b = render(board, 'B', path.join(__dirname, 'render_back.svg'));
  console.log(`板尺寸 ${a.W} x ${a.H} mm; footprint ${board.fp.length}; 走线 ${board.tracks.length}; 过孔 ${board.vias.length}`);
  console.log('输出: render_front.svg / render_back.svg');
  // 背面焊盘坐标清单(板坐标)，供人工核对
  const back = board.fp.filter((f) => f.back);
  for (const f of back) {
    const pads = f.pads.map((p) => { const q = tf(f, p.x, p.y); return `${p.num}@(${q[0].toFixed(3)},${q[1].toFixed(3)})`; });
    console.log(`  ${f.ref.padEnd(6)} at(${f.x},${f.y}) ${pads.join(' ')}`);
  }
}

module.exports = { loadBoard, tf, firstNumberPair };
