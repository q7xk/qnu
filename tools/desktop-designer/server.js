// tools/desktop-designer/server.js
// Dependency-free host-side server for designing the QNU desktop without booting QNU.
// Serves index.html, reads/writes a strict allowlist of GUI source files, and applies
// theme tokens to kernel/gui/gui.c.
'use strict';

const http = require('node:http');
const fs = require('node:fs');
const path = require('node:path');

const ROOT = path.resolve(__dirname, '../..');
const PORT = Number(process.env.PORT || 4173);

const ALLOWED = [
  'kernel/gui/gui.c',
  'kernel/gui/gui_icons.c',
  'kernel/gui/gui_editor.c',
  'kernel/gui/gui_docs.c',
  'kernel/gui/gui_font.c',
  'kernel/include/qnu/gui.h',
  'kernel/include/qnu/gui_editor.h'
];

function json(res, status, obj) {
  const body = JSON.stringify(obj);
  res.writeHead(status, { 'Content-Type': 'application/json; charset=utf-8', 'Cache-Control': 'no-store' });
  res.end(body);
}
function body(req) {
  return new Promise((resolve, reject) => {
    const chunks = [];
    let n = 0;
    req.on('data', c => { n += c.length; if (n > 4 * 1024 * 1024) { reject(new Error('Payload too large')); req.destroy(); } else chunks.push(c); });
    req.on('end', () => resolve(Buffer.concat(chunks).toString('utf8')));
    req.on('error', reject);
  });
}
function safePath(rel) {
  if (typeof rel !== 'string' || !ALLOWED.includes(rel)) return null;
  return path.join(ROOT, rel);
}
function cEsc(s) {
  return String(s ?? '').replace(/\\/g, '\\\\').replace(/"/g, '\\"').replace(/\n/g, ' ');
}
function hexToArgb(hex) {
  const h = String(hex || '').replace('#', '').trim();
  if (!/^([0-9a-fA-F]{3}|[0-9a-fA-F]{6})$/.test(h)) return null;
  const full = h.length === 3 ? h.split('').map(x => x + x).join('') : h;
  return '0xFF' + full.toUpperCase() + 'u';
}
function applyTheme(theme) {
  const p = path.join(ROOT, 'kernel/gui/gui.c');
  let src = fs.readFileSync(p, 'utf8');
  const map = {
    C_BG: hexToArgb(theme.bg),
    C_BG_SEC: hexToArgb(theme.bg2),
    C_ELEV: hexToArgb(theme.elev),
    C_ELEV_HOV: hexToArgb(theme.elevHov || theme.elev),
    C_TEXT: hexToArgb(theme.text),
    C_MUTED: hexToArgb(theme.muted),
    C_ACC_IND: hexToArgb(theme.accent),
    C_ACC_VIO: hexToArgb(theme.vio || theme.accent)
  };
  for (const [key, val] of Object.entries(map)) {
    if (!val) throw new Error('Geçersiz renk: ' + key);
    const re = new RegExp('(^#define\\s+' + key + '\\s+)0x[0-9A-Fa-f]+u', 'm');
    if (!re.test(src)) throw new Error('Sabit bulunamadı: ' + key);
    src = src.replace(re, '$1' + val);
  }
  // Derived accent soft and border highlight
  const accentSrc = String(theme.accent).replace('#', '');
  src = src.replace(/static u32 accent_soft\s+= 0x[0-9A-Fa-f]+u;/, 'static u32 accent_soft  = 0x26' + accentSrc.toUpperCase() + 'u;');
  src = src.replace(/^#define C_BORDER_HI\s+0x[0-9A-Fa-f]+u/m, '#define C_BORDER_HI 0x44' + accentSrc.toUpperCase() + 'u');

  const panelH = Math.max(28, Math.min(56, Number(theme.panelH) || 34));
  src = src.replace(/^static const i32 PANEL_H = \d+;/m, 'static const i32 PANEL_H = ' + panelH + ';');

  const cards = [1, 2, 3, 4].map(i => String(theme['c' + i] || '').split('|'));
  if (cards.every(c => c.length >= 2)) {
    const titles = cards.map(c => '"' + cEsc(c[0]) + '"').join(', ');
    const descs = cards.map(c => '"' + cEsc(c[1]) + '"').join(', ');
    src = src.replace(/^(\s*const char \*titles\[4\] = )\{[^}]*\};/m, '$1{ ' + titles + ' };');
    src = src.replace(/^(\s*const char \*descs\[4\]  = )\{[^}]*\};/m, '$1{ ' + descs + ' };');
  }
  const headline = String(theme.headline || '').trim();
  if (headline) {
    src = src.replace(/(gui_draw_text_center\(cx, top_y \+ 46, )"[^"]*"/, '$1"' + cEsc(headline) + '"');
  }
  fs.writeFileSync(p, src, 'utf8');
  return { ok: true, file: 'kernel/gui/gui.c' };
}

const server = http.createServer(async (req, res) => {
  try {
    const url = new URL(req.url, 'http://localhost');
    if (req.method === 'GET' && (url.pathname === '/' || url.pathname === '/index.html')) {
      const html = fs.readFileSync(path.join(__dirname, 'index.html'));
      res.writeHead(200, { 'Content-Type': 'text/html; charset=utf-8', 'Cache-Control': 'no-store' });
      return res.end(html);
    }
    if (req.method === 'GET' && url.pathname === '/api/files') {
      return json(res, 200, { files: ALLOWED });
    }
    if (req.method === 'GET' && url.pathname === '/api/file') {
      const p = safePath(url.searchParams.get('path'));
      if (!p) return json(res, 400, { error: 'Yol izinli değil' });
      return json(res, 200, { path: url.searchParams.get('path'), text: fs.readFileSync(p, 'utf8') });
    }
    if (req.method === 'PUT' && url.pathname === '/api/file') {
      const data = JSON.parse(await body(req));
      const p = safePath(data.path);
      if (!p) return json(res, 400, { error: 'Yol izinli değil' });
      if (typeof data.text !== 'string') return json(res, 400, { error: 'text gerekli' });
      const tmp = p + '.designer.tmp';
      fs.writeFileSync(tmp, data.text, 'utf8');
      fs.renameSync(tmp, p);
      return json(res, 200, { ok: true, path: data.path, bytes: Buffer.byteLength(data.text) });
    }
    if (req.method === 'POST' && url.pathname === '/api/apply') {
      const data = JSON.parse(await body(req));
      return json(res, 200, applyTheme(data.theme || {}));
    }
    return json(res, 404, { error: 'Bulunamadı' });
  } catch (e) {
    return json(res, 500, { error: e.message });
  }
});

server.on('error', err => {
  if (err.code === 'EADDRINUSE') {
    console.error(`Port ${PORT} zaten kullanılıyor. Muhtemelen tasarımcı çalışıyor: http://127.0.0.1:${PORT}`);
    console.error(`Farklı port için: PORT=4174 node tools/desktop-designer/server.js`);
    process.exit(0);
  }
  console.error(err.message);
  process.exit(1);
});

server.listen(PORT, '127.0.0.1', () => {
  console.log(`QNU Desktop Designer: http://127.0.0.1:${PORT}`);
});
