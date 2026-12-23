// seq.mjs — zero-dependency SVG sequence-diagram renderer for the acquisition diagrams.
export function esc(s){ return String(s).replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;').replace(/"/g,'&quot;'); }

const MONO = "Cascadia Mono, Consolas, Courier New, monospace";

function approxW(str, fs){
  let w = 0;
  for (const ch of str){
    const c = ch.codePointAt(0);
    if (c > 0x2E80) w += fs * 1.0;
    else if (ch === ' ') w += fs * 0.30;
    else if ("ilI.,:;|!'".includes(ch)) w += fs * 0.30;
    else if ('mMW@'.includes(ch)) w += fs * 0.86;
    else if (ch >= 'A' && ch <= 'Z') w += fs * 0.68;
    else w += fs * 0.56;
  }
  return w;
}

function wrapText(str, maxW, fs){
  const NO_START = '，。；：、）】》」』”’！？…·,.;:!?)]%';
  const NO_END = '（【《「『“‘([{';
  const out = [];
  for (const para of String(str).split('\n')){
    if (para === ''){ out.push(''); continue; }
    const tokens = para.match(/[A-Za-z0-9_\-\.\/\\:=\+\*\(\)\[\]<>#@$%^&~'",\?!;]+|\s+|./gu) || [];
    let cur = '', curW = 0;
    for (const tk of tokens){
      const tw = approxW(tk, fs);
      if (curW + tw > maxW && cur.trim() !== '' && !NO_START.includes(tk)){
        let carry = '';
        const last = cur.slice(-1);
        if (NO_END.includes(last)){ carry = last; cur = cur.slice(0, -1); }
        out.push(cur.replace(/\s+$/, ''));
        cur = carry + tk.replace(/^\s+/, '');
        curW = approxW(cur, fs);
      } else { cur += tk; curW += tw; }
    }
    out.push(cur.replace(/\s+$/, ''));
  }
  return out.length ? out : [''];
}

const THEME = {
  ink: '#1e293b', ret: '#5b6b82', lifeline: '#9aa8b8',
  notes: {
    y: {fill:'#fff8e1', stroke:'#e9b949', accent:'#d99a1e'},
    b: {fill:'#eef6ff', stroke:'#93c5fd', accent:'#3b82f6'},
    g: {fill:'#ecfdf3', stroke:'#86efac', accent:'#16a34a'},
    r: {fill:'#fff0f0', stroke:'#fca5a5', accent:'#dc2626'},
    p: {fill:'#f6f0ff', stroke:'#c4b5fd', accent:'#7c3aed'},
  },
  frames: {
    loop: {color:'#7c3aed', fill:'#faf5ff'},
    alt:  {color:'#c2740c', fill:'#fffaf0'},
    opt:  {color:'#0e7490', fill:'#f0fbfd'},
    break:{color:'#b91c1c', fill:'#fff5f5'},
  }
};

export function renderSequence(spec){
  const P = spec.lanes.map(id => spec.library[id]);
  const W = spec.width || 1760;
  const ML = 44, MR = 44;
  const n = P.length;
  const laneStep = (W - ML - MR) / n;
  const cx = i => ML + laneStep * (i + 0.5);
  const idx = id => { const k = spec.lanes.indexOf(id); if (k < 0) throw new Error('unknown lane ' + id); return k; };
  const ops = [];
  const el = s => ops.push(s);

  // ---------- title block ----------
  let head = '';
  head += `<text x="${ML-10}" y="50" font-size="27" font-weight="700" fill="#0f172a">${esc(spec.title)}</text>`;
  if (spec.subtitle) head += `<text x="${ML-10}" y="79" font-size="14.5" fill="#64748b">${esc(spec.subtitle)}</text>`;
  if (spec.badge){
    const bw = approxW(spec.badge, 13) + 26;
    head += `<rect x="${W - MR + 6 - bw}" y="28" width="${bw}" height="26" rx="13" fill="#0f172a"/>`;
    head += `<text x="${W - MR + 6 - bw/2}" y="45.5" font-size="13" font-weight="600" fill="#ffffff" text-anchor="middle">${esc(spec.badge)}</text>`;
  }

  // ---------- participant headers ----------
  const headerTop = 102, headerH = 64;
  for (let i = 0; i < n; i++){
    const p = P[i];
    const bw = Math.min(laneStep - 20, 330);
    const bx = cx(i) - bw/2;
    let fs = 17.5; let wname = approxW(p.name, fs);
    if (wname > bw - 16) fs *= (bw - 16) / wname;
    let sfs = 12.0; let wsub = approxW(p.sub || '', sfs);
    if (wsub > bw - 12) sfs *= (bw - 12) / wsub;
    head += `<rect x="${bx}" y="${headerTop}" width="${bw}" height="${headerH}" rx="11" fill="${p.color}"/>`;
    head += `<text x="${cx(i)}" y="${headerTop + 28}" font-size="${fs.toFixed(1)}" font-weight="700" fill="#ffffff" text-anchor="middle">${esc(p.name)}</text>`;
    if (p.sub) head += `<text x="${cx(i)}" y="${headerTop + 49}" font-size="${sfs.toFixed(1)}" fill="#ffffff" fill-opacity="0.9" text-anchor="middle">${esc(p.sub)}</text>`;
  }

  let y = headerTop + headerH + 36;
  let seqNo = 0;

  // ---------- drawing primitives ----------
  function phase(st){
    y += 16;
    const h = 38;
    el(`<rect x="0" y="${y}" width="${W}" height="${h}" fill="#eef2f7"/>`);
    el(`<rect x="0" y="${y}" width="6" height="${h}" fill="#475569"/>`);
    el(`<text x="20" y="${y + 25.5}" font-size="17" font-weight="700" fill="#0f172a">${esc(st.p)}</text>`);
    if (st.sub) el(`<text x="${W - 18}" y="${y + 25}" font-size="13.2" fill="#64748b" text-anchor="end">${esc(st.sub)}</text>`);
    y += h + 16;
  }

  function msg(st){
    const [a, b] = st.m.split('>');
    const fi = idx(a), ti = idx(b);
    const x1 = cx(fi), x2 = cx(ti);
    seqNo++;
    const fs = 15.5, lh = 21;
    const mid = (x1 + x2) / 2;
    let maxW = Math.min(st.w || 760, W - 170);
    let lines = wrapText(st.text, maxW, fs);
    let lineW = Math.max(...lines.map(l => approxW(l, fs)));
    if (28 + lineW + 12 > W - 16){
      lines = wrapText(st.text, W - 80, fs);
      lineW = Math.max(...lines.map(l => approxW(l, fs)));
    }
    const blockW = 28 + lineW;
    let bx = mid - blockW / 2 - 6;
    bx = Math.max(8, Math.min(W - 8 - (blockW + 12), bx));
    const topY = y;
    const textH = lines.length * lh;
    const arrowY = topY + textH + 12;
    el(`<rect x="${bx}" y="${topY - 4}" width="${blockW + 12}" height="${textH + 8}" rx="5" fill="#ffffff" fill-opacity="0.96"/>`);
    el(`<rect x="${bx + 2}" y="${topY + 2}" width="26" height="18" rx="5" fill="${P[fi].color}"/>`);
    el(`<text x="${bx + 15}" y="${topY + 15.5}" font-size="11.5" font-weight="700" fill="#ffffff" text-anchor="middle">${seqNo}</text>`);
    lines.forEach((ln, i) => el(`<text x="${bx + 36}" y="${topY + 16 + i * lh}" font-size="${fs}" fill="${st.dashed ? THEME.ret : THEME.ink}">${esc(ln)}</text>`));
    const colA = st.dashed ? '#6b7c93' : '#27364a';
    const dash = st.dashed ? ' stroke-dasharray="7 5"' : '';
    const dir = x2 > x1 ? 1 : -1;
    el(`<line x1="${x1}" y1="${arrowY}" x2="${x2 - dir * 12}" y2="${arrowY}" stroke="${colA}" stroke-width="${st.dashed ? 1.9 : 2.1}"${dash}/>`);
    el(`<polygon points="${x2},${arrowY} ${x2 - dir * 12},${arrowY - 6.2} ${x2 - dir * 12},${arrowY + 6.2}" fill="${colA}"/>`);
    el(`<circle cx="${x1}" cy="${arrowY}" r="3.6" fill="${colA}"/>`);
    y = arrowY + 19;
  }

  function selfMsg(st){
    const i = idx(st.self);
    const x = cx(i);
    seqNo++;
    const fs = 15.5, lh = 21;
    const dirRight = (x + 70 + 380 < W - MR - 10);
    const lx = dirRight ? x + 72 : x - 72;
    const avail = dirRight ? (W - MR - 14 - lx) : (lx - (ML - 24));
    const lines = wrapText(st.text, Math.min(st.w || 860, Math.max(avail, 260)), fs);
    const lineW = Math.max(...lines.map(l => approxW(l, fs)));
    const blockW = 28 + lineW;
    const startX = dirRight ? lx : lx - blockW;
    const textH = lines.length * lh;
    const startY = y + 6;
    const endY = startY + Math.max(30, textH + 2);
    if (dirRight){
      el(`<path d="M ${x} ${startY} h 58 v ${endY - startY} h -58" fill="none" stroke="#27364a" stroke-width="2.1"/>`);
      el(`<polygon points="${x},${endY} ${x + 12},${endY - 6.2} ${x + 12},${endY + 6.2}" fill="#27364a"/>`);
    } else {
      el(`<path d="M ${x} ${startY} h -58 v ${endY - startY} h 58" fill="none" stroke="#27364a" stroke-width="2.1"/>`);
      el(`<polygon points="${x},${endY} ${x - 12},${endY - 6.2} ${x - 12},${endY + 6.2}" fill="#27364a"/>`);
    }
    el(`<rect x="${startX + 2}" y="${startY + 2}" width="26" height="18" rx="5" fill="${P[i].color}"/>`);
    el(`<text x="${startX + 15}" y="${startY + 15.5}" font-size="11.5" font-weight="700" fill="#ffffff" text-anchor="middle">${seqNo}</text>`);
    lines.forEach((ln, k) => el(`<text x="${startX + 36}" y="${startY + 16 + k * lh}" font-size="${fs}" fill="${THEME.ink}">${esc(ln)}</text>`));
    y = Math.max(endY, startY + textH + 4) + 16;
  }

  function note(st){
    const span = Array.isArray(st.n) ? st.n : [st.n];
    const i0 = idx(span[0]), i1 = idx(span[span.length - 1]);
    const lo = Math.min(i0, i1), hi = Math.max(i0, i1);
    const center = (cx(lo) + cx(hi)) / 2;
    const spanW = (cx(hi) - cx(lo)) + laneStep - 26;
    let w = Math.max(spanW, st.w || 470);
    w = Math.min(w, W - 24);
    let x0 = center - w / 2;
    x0 = Math.max(12, Math.min(W - 12 - w, x0));
    const k = THEME.notes[st.k || 'y'];
    const fs = 14.3, lh = 21.5;
    const padL = 17, padR = 15, padT = 9, padB = 8;
    const srcLines = Array.isArray(st.text) ? st.text : [st.text];
    const lines = [];
    for (const raw of srcLines){
      if (raw.startsWith('§')) lines.push({mono: true, s: raw.slice(1)});
      else for (const l of wrapText(raw, w - padL - padR, fs)) lines.push({mono: false, s: l});
    }
    const h = padT + lines.length * lh + padB;
    y += 2;
    el(`<rect x="${x0}" y="${y}" width="${w}" height="${h}" rx="7" fill="${k.fill}" stroke="${k.stroke}" stroke-width="1.2"/>`);
    el(`<rect x="${x0 + 1}" y="${y + 1}" width="5" height="${h - 2}" rx="2.5" fill="${k.accent}"/>`);
    lines.forEach((ln, i) => {
      const ty = y + padT + 15.5 + i * lh;
      if (ln.mono) el(`<text x="${x0 + padL}" y="${ty}" font-size="13.2" font-family="${MONO}" fill="#334155">${esc(ln.s)}</text>`);
      else el(`<text x="${x0 + padL}" y="${ty}" font-size="${fs}" fill="#334155">${esc(ln.s)}</text>`);
    });
    y += h + 14;
  }

  function tab(x, top, label, color){
    const w = label.length * 8.8 + 22;
    return `<rect x="${x}" y="${top}" width="${w}" height="24" rx="4" fill="${color}"/>` +
           `<text x="${x + w / 2}" y="${top + 16.5}" font-size="12.2" font-weight="700" fill="#ffffff" text-anchor="middle" letter-spacing="0.6">${label}</text>`;
  }

  function guardText(x, yy, guard, color){
    return `<text x="${x}" y="${yy}" font-size="13.8" font-weight="600" fill="${color}">${esc(guard)}</text>`;
  }

  function frameSimple(f){
    const kind = THEME.frames[f.kind] || THEME.frames.opt;
    const x1 = ML - 20, x2 = W - MR + 20;
    y += 10;
    const top = y;
    const startIdx = ops.length;
    const label = (f.kind || 'opt').toUpperCase();
    const tabW = label.length * 8.8 + 22;
    ops.push(tab(x1, top, label, kind.color));
    if (f.guard) ops.push(guardText(x1 + tabW + 12, top + 17.5, f.guard, kind.color));
    y = top + 34;
    lay(f.steps);
    const bottom = y + 4;
    ops.splice(startIdx, 0, `<rect x="${x1}" y="${top}" width="${x2 - x1}" height="${bottom - top}" rx="9" fill="${kind.fill}" fill-opacity="0.6" stroke="${kind.color}" stroke-width="1.6"/>`);
    y = bottom + 16;
  }

  function altOp(st){
    const branches = st.alt;
    const kind = THEME.frames.alt;
    const x1 = ML - 20, x2 = W - MR + 20;
    y += 10;
    const top = y;
    const startIdx = ops.length;
    const tabW = 3 * 8.8 + 22;
    ops.push(tab(x1, top, 'ALT', kind.color));
    ops.push(guardText(x1 + tabW + 12, top + 17.5, branches[0].guard, kind.color));
    y = top + 34;
    lay(branches[0].steps);
    for (let bi = 1; bi < branches.length; bi++){
      y += 8;
      ops.push(`<line x1="${x1}" y1="${y}" x2="${x2}" y2="${y}" stroke="${kind.color}" stroke-width="1.1" stroke-dasharray="4 4" opacity="0.8"/>`);
      y += 8;
      ops.push(guardText(x1 + 22, y + 14, branches[bi].guard, kind.color));
      y += 22;
      lay(branches[bi].steps);
    }
    const bottom = y + 4;
    ops.splice(startIdx, 0, `<rect x="${x1}" y="${top}" width="${x2 - x1}" height="${bottom - top}" rx="9" fill="${kind.fill}" fill-opacity="0.6" stroke="${kind.color}" stroke-width="1.6"/>`);
    y = bottom + 16;
  }

  function lay(steps){
    for (const st of steps){
      if (st.p !== undefined) phase(st);
      else if (st.m) msg(st);
      else if (st.self) selfMsg(st);
      else if (st.n || st.note) note(st.n ? st : { ...st, n: st.note });
      else if (st.frame) frameSimple(st.frame);
      else if (st.alt) altOp(st);
      else throw new Error('unknown step: ' + JSON.stringify(st));
    }
  }

  lay(spec.steps);

  const H = Math.ceil(y + 44);

  // ---------- assemble ----------
  let svg = `<svg xmlns="http://www.w3.org/2000/svg" width="${W}" height="${H}" viewBox="0 0 ${W} ${H}" font-family="Microsoft YaHei, Segoe UI, Noto Sans SC, sans-serif">`;
  svg += `<rect width="${W}" height="${H}" fill="#ffffff"/>`;
  svg += head;
  // lifelines
  for (let i = 0; i < n; i++){
    svg += `<line x1="${cx(i)}" y1="${headerTop + headerH}" x2="${cx(i)}" y2="${H - 34}" stroke="${THEME.lifeline}" stroke-width="1.5" stroke-dasharray="5 5"/>`;
  }
  svg += ops.join('\n');
  if (spec.footer){
    svg += `<text x="${W - MR + 6}" y="${H - 14}" font-size="12" fill="#94a3b8" text-anchor="end">${esc(spec.footer)}</text>`;
  }
  svg += `</svg>`;
  return {svg, width: W, height: H};
}