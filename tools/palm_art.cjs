#!/usr/bin/env node
// Check the embedded assets with Node alone. Regeneration takes a *trusted*
// Palm preview dist/ tree (including the original drawing functions).
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const assert = require('node:assert/strict');
const dir = path.join(__dirname, '..', 'assets', 'palm');
const themes = ['art', 'light'];
const MAX_FILE = 150000;
const MAX_TOTAL = 1100000;
const key = 0xf81f;
const packFile = (theme, pack) => theme + '-' + (1 + 16 * pack) + '.bin';

function checkJpeg(buf) {
  assert.equal(buf.readUInt16BE(), 0xffd8);
  assert.equal(buf.readUInt16BE(buf.length - 2), 0xffd9);
  const sof = buf.indexOf(Buffer.from([0xff, 0xc0]));
  assert(sof > 1, 'Requires baseline JPEG (SOF0)');
  assert.equal(buf[sof + 4], 8);
  assert.equal(buf.readUInt16BE(sof + 5), 240);
  assert.equal(buf.readUInt16BE(sof + 7), 135);
}

function check(get) {
  let size = 0;
  const cards = new Set();
  function read(n) {
    const b = get(n);
    assert(b && b.length > 0 && b.length <= MAX_FILE, 'Invalid size for ' + n);
    size += b.length;
    return b;
  }
  for (const theme of themes) {
    for (let p = 0; p < 4; p++) {
      const buf = read(packFile(theme, p));
      assert.equal(buf.readUInt32LE(0), 17 * 4);
      for (let i = 0; i < 16; i++) {
        const offset = buf.readUInt32LE(4 * i);
        const end = buf.readUInt32LE(4 * (i + 1));
        const data = buf.subarray(offset, end);
        checkJpeg(data);
        cards.add(data.toString('base64'));
      }
      assert.equal(buf.readUInt32LE(64), buf.length);
    }
  }
  assert.equal(cards.size, 128, 'Duplicate card images');
  checkJpeg(read('sky.jpg'));
  const sprites = read('sprites.bin');
  let pos = 0;
  for (const h of [52, 52, 86, 86]) {
    const end = pos + h * 52 * 2;
    assert.equal(sprites.readUInt16LE(pos), key);
    if (h === 52) assert.equal(sprites.readUInt16LE(pos + 26 * 53 * 2), key);
    let opaque = 0;
    for (; pos < end; pos += 2) if (sprites.readUInt16LE(pos) !== key) opaque++;
    assert(opaque > 1200 && opaque < h * 52);
  }
  assert.equal(sprites.length, pos);
  assert(size <= MAX_TOTAL, 'Exceeds flash budget');
  console.log('128 cards, one background, four sprites. Total: ' + size + ' bytes.');
}

async function generate(src) {
  const sharp = require('sharp');
  const { createCanvas, loadImage, GlobalFonts, Path2D } = require('@napi-rs/canvas');
  const get = name => fs.readFileSync(path.join(src, name), 'utf8');
  const bytes = new Map();
  const hex = get('hex.js');
  const book = JSON.parse(hex.slice(hex.indexOf('window.BOOK = ') + 14, hex.indexOf('];') + 1));
  assert.equal(book.length, 65);
  const bits = { Qian:'111', Dui:'110', Li:'101', Zhen:'100', Xun:'011', Kan:'010', Gen:'001', Kun:'000' };
  const definitions = fs.readFileSync(path.join(__dirname, '..', 'src/data/hexagrams.cpp'), 'utf8');
  const entries = definitions.matchAll(/\{(\d+), "([^"]+)", domain::TrigramId::(\w+), domain::TrigramId::(\w+)\}/g);
  let count = 0;
  for (const [, id, name, upper, lower] of entries) {
    assert.equal(book[id].id, ++count);
    // Keep the Pocket title glyph for King Wen 33 (web uses the alternate character).
    assert.equal(book[id].name.replace("天山遯", "天山遁"), name);
    book[id].name = name;
    assert.equal(book[id].bits, bits[lower] + bits[upper]);
  }
  assert.equal(count, 64);

  // Draw directly from the same paths as the preview. Resize after drawing
  // so that lacquer edges, coin holes and the small canvas glyphs antialias.
  const font = process.env.PALM_SERIF || '/usr/share/fonts/opentype/noto/NotoSerifCJK-Regular.ttc';
  assert(GlobalFonts.registerFromPath(font, 'JG'), 'Missing Noto Serif CJK, set PALM_SERIF');
  const screen = createCanvas(540, 960);
  const g = screen.getContext('2d');
  g.scale(4, 4);
  const env = vm.createContext({
    window: {}, document: { createElement: () => createCanvas(1, 1) },
    Path2D, g, tab:'gallery', collection:[], art: () => env.image,
  });
  const app = get('app.js');
  const part = (start, end) => {
    const a = app.indexOf(start), b = app.indexOf(end, a + 1);
    assert(a >= 0 && b > a, 'Missing preview drawing function: ' + start);
    return app.slice(a, b);
  };
  vm.runInContext([
    part('const numbers=', 'const names='),
    part('function cover(', '// Use the speed'),
    part('const cream=', 'function ritualFrame('),
    part('function card(', 'function details('),
  ].join('\n'), env);
  const ritual = get('ritual.js');
  const stop = ritual.indexOf('function drawTexture(');
  assert(stop > 0);
  vm.runInContext(ritual.slice(0, stop) + 'window.tex=texture;})();', env);
  const jpeg = () => sharp(screen.toBuffer('image/png')).resize(135, 240)
    .sharpen({sigma:.45}).jpeg({ quality:89, progressive:false, chromaSubsampling:'4:2:0' }).toBuffer();
  env.sky = await loadImage(path.join(src, 'sky.webp'));
  env.base(0);
  bytes.set('sky.jpg', await jpeg());
  for (const theme of themes) {
    for (let p = 0; p < 4; p++) {
      const offsets = Buffer.alloc(17 * 4);
      const frames = [offsets];
      let at = offsets.length;
      for (let i = 0; i < 16; i++) {
        const id = 1 + p * 16 + i;
        env.image = await loadImage(path.join(src, theme, id + '.webp'));
        assert(env.image.naturalWidth > 0);
        env.card(book[id]);
        const image = await jpeg();
        offsets.writeUInt32LE(at, i * 4);
        at += image.length;
        frames.push(image);
      }
      offsets.writeUInt32LE(at, 64);
      bytes.set(packFile(theme, p), Buffer.concat(frames));
    }
  }
  const pixels = [];
  for (const block of [false, true]) for (const face of [false, true]) {
    const { img, w, h } = env.window.tex(block, face, 0);
    const c = createCanvas(img.width, img.height).getContext('2d');
    c.drawImage(env.window.tex(block, face, 1).img, block ? 8 : 0, block ? 0 : 8);
    c.drawImage(img, 0, 0);
    const rgba = await sharp(c.canvas.toBuffer('image/png')).resize(w, h).ensureAlpha().raw().toBuffer();
    const buf = Buffer.alloc(w * h * 2);
    for (let i = 0; i < w * h; i++) {
      const j = i * 4;
      const rgb = ((rgba[j] & 248) << 8) | ((rgba[j + 1] & 252) << 3) | (rgba[j + 2] >> 3);
      const value = rgba[j + 3] < 110 ? key : (rgb === key ? key - 1 : rgb);
      buf.writeUInt16LE(value, i * 2);
    }
    pixels.push(buf);
  }
  bytes.set('sprites.bin', Buffer.concat(pixels));
  check(n => bytes.get(n));
  fs.mkdirSync(dir, {recursive:true});
  for (const [name, data] of bytes) fs.writeFileSync(path.join(dir, name), data);
}

if (process.argv[2] === '--generate' && process.argv[3]) {
  generate(path.resolve(process.argv[3])).catch(e => { console.error(e); process.exitCode = 1; });
} else if (process.argv.length === 2) {
  check(n => fs.readFileSync(path.join(dir,n)));
} else {
  throw Error('Usage: node tools/palm_art.cjs [--generate /path/to/trusted/preview/dist]');
}
