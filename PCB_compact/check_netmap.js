'use strict';
// 网表 ↔ PCB 一致性自检
// 用法: node check_netmap.js
// 规则: 网表.csv 每一行 (Net, 元件, 引脚) 必须与 calc.kicad_pcb 里该焊盘的 net 完全一致；
//       PCB 里每个有网络的焊盘也必须能在网表里找到；NC 引脚在 PCB 里必须是 net 0。
const fs = require('fs');
const path = require('path');
const { loadBoard, tf } = require('./render_svg.js');

const dir = __dirname;
const board = loadBoard(path.join(dir, 'calc.kicad_pcb'));

// ---- 解析网表.csv ----
const csv = fs.readFileSync(path.join(dir, '网表.csv'), 'utf8').split(/\r?\n/);
const want = new Map();          // "REF|PIN" -> net
const wantRows = [];
for (const line of csv) {
  if (!line.trim()) continue;
  const c = line.split(',');
  if (c[0] === 'Net') continue;
  if (c.length < 3) continue;
  const net = c[0].trim();
  if (net === 'NC' || net === '未连接' || net === '') continue;   // NC / 未连接 行不参与比对
  const ref = c[1].trim();
  const pin = c[2].trim().replace(/\(.*$/, '').trim();
  if (!ref || !pin) continue;
  want.set(`${ref}|${pin}`, net);
  wantRows.push({ net, ref, pin });
}

// ---- PCB 焊盘网络 ----
const have = new Map();
const otherNets = new Map();
for (const fp of board.fp) {
  for (const p of fp.pads) {
    if (p.num === '' || p.num == null) continue;   // NPTH
    const key = `${fp.ref}|${p.num}`;
    have.set(key, p.net || '');
    if (!otherNets.has(fp.ref)) otherNets.set(fp.ref, new Set());
    otherNets.get(fp.ref).add(p.num);
  }
}

const errs = [];
// 轻触开关 4 脚内部成对：实测 1+2(上排) / 3+4(下排) 常通，按下时上下排导通。
// 配对方式直接读 gen_pcb.ps1 的 $SWPairing，避免两处配置打架。
// 网表只写逻辑脚 1/2，PCB 上属于同一端子的两个焊盘都要挂同一网络。
const genSrc = fs.readFileSync(path.join(dir, 'gen_pcb.ps1'), 'utf8');
const pairSrc = genSrc.match(/\$SWPairing\s*=\s*'(\w+)'/);
if (!pairSrc) throw new Error('gen_pcb.ps1 里找不到 $SWPairing');
const SW_MAP = pairSrc[1] === 'row'
  ? { '1': ['1', '2'], '2': ['3', '4'] }   // 上排 / 下排
  : { '1': ['1', '3'], '2': ['2', '4'] };  // 左列 / 右列
for (const { ref, pin } of wantRows) {                       // 先清掉逻辑脚号（1/2 不是物理焊盘）
  if (/^SW\d+$/.test(ref) && SW_MAP[pin]) want.delete(`${ref}|${pin}`);
}
for (const { ref, pin, net } of wantRows) {                  // 再按端子展开成物理焊盘
  if (!/^SW\d+$/.test(ref)) continue;
  const pads = SW_MAP[pin];
  if (!pads) continue;
  for (const p of pads) want.set(`${ref}|${p}`, net);
}
for (const [key, net] of want) {
  const [ref, pin] = key.split('|');
  const got = have.get(key);
  if (got === undefined) { errs.push(`网表有、PCB 无焊盘: ${net} ${ref}.${pin}`); continue; }
  if (got !== net) errs.push(`网络不一致: ${ref}.${pin} 网表=${net} PCB=${got || '(空)'}`);
}
for (const [key, net] of have) {
  if (!want.has(key) && net !== '') errs.push(`PCB 有网络、网表没有: ${key} = ${net}`);
}

// 每个元件引脚连续性：PCB 焊盘编号必须覆盖网表用到的引脚
for (const [ref] of otherNets) {
  const used = new Set([...want.keys()].filter((k) => k.startsWith(ref + '|')).map((k) => k.split('|')[1]));
  for (const pin of used) {
    if (!have.has(`${ref}|${pin}`)) errs.push(`元件 ${ref} 缺引脚 ${pin}`);
  }
}

// 轻触开关端子自检：同一端子的两个焊盘必须同网络，两端之间必须不同网络
for (const fp of board.fp) {
  if (!/^SW\d+$/.test(fp.ref)) continue;
  const netOf = {};
  for (const p of fp.pads) netOf[p.num] = p.netName || p.net || '';
  const t = (pads) => pads.map((p) => netOf[p]);
  const a = t(SW_MAP['1']), b = t(SW_MAP['2']);
  if (!(a[0] && a[0] === a[1] && b[0] && b[0] === b[1] && a[0] !== b[0])) {
    errs.push(`开关端子异常: ${fp.ref} ${SW_MAP['1'].join('+')}=${a.join('/')} ${SW_MAP['2'].join('+')}=${b.join('/')}`);
  }
}

console.log(`网表连接 ${wantRows.length} 条；PCB 带网络焊盘 ${[...have.values()].filter(Boolean).length} 个`);
if (errs.length) {
  console.log(`网表↔PCB 自检: 失败 ${errs.length} 处`);
  errs.slice(0, 30).forEach((e) => console.log('  ✗ ' + e));
  process.exit(1);
}
console.log('网表↔PCB 自检: 通过');
