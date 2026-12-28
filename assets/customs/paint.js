// Slim's Customs: paint the Star Explorer's paint jobs, the Aphelion's (Model Swap Framework's) and Ratchet's looks on
// their models, save them, and pack them for Model Swap Framework's Import Looks. Runs as a mod's page in the OpenRAC
// launcher (MODS.md, "A mod's page"), or on its own in a browser with the levels folder picked by hand.
"use strict";

const $ = (id) => document.getElementById(id);
const SHIP = /^(moby_1300|ship_paint_(\d+))\.png$/;          // the ship's picture and its paint jobs
const GAME_PAINTS = ["Blargian Red", "Orxon Green", "Bogon Blue", "Insomniac Special", "Dark Nebula",
  "Drek's Black Heart", "Space Storm", "Lunar Eclipse", "Plaidtastic", "Supernova", "Solar Wind", "Clowner",
  "Silent Strike", "Prepster", "Lombax Orange", "Neutron Star", "Star Traveller", "Paint 17 (unused)"];
const paintFile = (n) => (n === 0 ? "moby_1300.png" : `ship_paint_${String(n).padStart(2, "0")}.png`);
const status = (t) => { $("status").textContent = t; };

// ---- the launcher, or the browser on its own --------------------------------------------------
const host = (() => {
  const inFrame = window.parent !== window;
  let next = 1;
  const waiting = new Map();
  if (inFrame) {
    window.addEventListener("message", (e) => {
      const m = e.data;
      if (!m || m.openrac !== 1 || !waiting.has(m.id)) return;
      const [ok, no] = waiting.get(m.id);
      waiting.delete(m.id);
      m.ok ? ok(m.value) : no(new Error(m.error));
    });
  }
  const call = (name, args = {}, transfer = []) => new Promise((ok, no) => {
    const id = next++;
    waiting.set(id, [ok, no]);
    window.parent.postMessage({ openrac: 1, id, call: name, args }, "*", transfer);
  });
  const files = new Map();                                      // standalone: path -> File
  return {
    inFrame,
    files,
    info: () => (inFrame ? call("info") : Promise.resolve({ game: "rac2", version: "", system: "desktop" })),
    list: async () => (inFrame ? call("list", { root: "levels" })
      : [...files].map(([path, f]) => ({ path, size: f.size }))),
    read: async (path, start, length) => {
      if (inFrame) {
        const args = { root: "levels", path };
        if (start !== undefined) Object.assign(args, { start, length });
        return call("read", args);
      }
      const f = files.get(path);
      if (!f) throw new Error(`${path} is not there`);
      return (start === undefined ? f : f.slice(start, start + length)).arrayBuffer();
    },
    get: async (key) => {
      if (inFrame) return call("storeGet", { key });
      const v = localStorage.getItem("sxps-" + key);
      return v === null ? null : JSON.parse(v);
    },
    set: async (key, value) => {
      if (inFrame) return call("storeSet", { key, value });
      if (value === null) localStorage.removeItem("sxps-" + key);
      else localStorage.setItem("sxps-" + key, JSON.stringify(value));
      return null;
    },
    save: async (name, bytes) => {
      if (!inFrame) {
        const a = document.createElement("a");
        a.href = URL.createObjectURL(new Blob([bytes], { type: "application/zip" }));
        a.download = name + ".zip";
        a.click();
        setTimeout(() => URL.revokeObjectURL(a.href), 4000);
        return name + ".zip";
      }
      const token = await call("saveStart", { name, extension: "zip" });
      if (!token) return "";
      const PART = 4 << 20;
      for (let at = 0; at < bytes.length; at += PART) {
        const part = bytes.slice(at, at + PART).buffer;
        await call("saveWrite", { token, bytes: part }, [part]);
      }
      return call("saveEnd", { token, keep: true });
    },
  };
})();

// ---- small helpers: CRC-32, PNG, zip --------------------------------------------------
const CRC = (() => { const t = new Uint32Array(256);
  for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; t[n] = c >>> 0; }
  return t; })();
function crc32(bytes, crc = 0) {
  crc = ~crc >>> 0;
  for (let i = 0; i < bytes.length; i++) crc = CRC[(crc ^ bytes[i]) & 255] ^ (crc >>> 8);
  return ~crc >>> 0;
}
const u32be = (v) => [v >>> 24, (v >>> 16) & 255, (v >>> 8) & 255, v & 255];
function chunk(type, data) {
  const t = new TextEncoder().encode(type);
  const out = new Uint8Array(12 + data.length);
  out.set(u32be(data.length), 0); out.set(t, 4); out.set(data, 8);
  out.set(u32be(crc32(out.subarray(4, 8 + data.length))), 8 + data.length);
  return out;
}
async function zlib(raw) {
  if (typeof CompressionStream === "function") {
    const s = new Blob([raw]).stream().pipeThrough(new CompressionStream("deflate"));
    return new Uint8Array(await new Response(s).arrayBuffer());
  }
  // No compressor: stored deflate blocks (a valid, larger PNG).
  const blocks = Math.ceil(raw.length / 65535) || 1, out = new Uint8Array(2 + raw.length + blocks * 5 + 4);
  let o = 0, a = 1, b = 0; out[o++] = 0x78; out[o++] = 1;
  for (let i = 0; i < blocks; i++) {
    const part = raw.subarray(i * 65535, (i + 1) * 65535), n = part.length;
    out[o++] = i === blocks - 1 ? 1 : 0; out[o++] = n & 255; out[o++] = n >> 8; out[o++] = ~n & 255; out[o++] = (~n >> 8) & 255;
    out.set(part, o); o += n;
  }
  for (let i = 0; i < raw.length; i++) { a = (a + raw[i]) % 65521; b = (b + a) % 65521; }
  out.set(u32be(((b << 16) | a) >>> 0), o);
  return out;
}
// An 8-bit RGBA PNG (colour type 6, as Showroom Silver's), rows top first, no text or time chunks.
async function encodePNG(w, h, rgba) {
  const stride = w * 4, raw = new Uint8Array((stride + 1) * h);
  for (let y = 0; y < h; y++) {           // each row with the filter that leaves the smallest sum
    const row = rgba.subarray(y * stride, (y + 1) * stride), up = y ? rgba.subarray((y - 1) * stride, y * stride) : null;
    let best = null, bestSum = Infinity;
    for (let f = 0; f < 5; f++) {
      const line = new Uint8Array(stride); let sum = 0;
      for (let i = 0; i < stride; i++) {
        const a = i >= 4 ? row[i - 4] : 0, b = up ? up[i] : 0, c = up && i >= 4 ? up[i - 4] : 0;
        let p;
        if (f === 0) p = 0; else if (f === 1) p = a; else if (f === 2) p = b; else if (f === 3) p = (a + b) >> 1;
        else { const pa = Math.abs(b - c), pb = Math.abs(a - c), pc = Math.abs(a + b - 2 * c); p = pa <= pb && pa <= pc ? a : pb <= pc ? b : c; }
        const v = (row[i] - p) & 255; line[i] = v; sum += v < 128 ? v : 256 - v;
      }
      if (sum < bestSum) { bestSum = sum; best = [f, line]; }
    }
    raw[y * (stride + 1)] = best[0]; raw.set(best[1], y * (stride + 1) + 1);
  }
  const ihdr = new Uint8Array([...u32be(w), ...u32be(h), 8, 6, 0, 0, 0]);
  const parts = [new Uint8Array([137, 80, 78, 71, 13, 10, 26, 10]), chunk("IHDR", ihdr), chunk("IDAT", await zlib(raw)), chunk("IEND", new Uint8Array(0))];
  const out = new Uint8Array(parts.reduce((n, p) => n + p.length, 0));
  let o = 0; for (const p of parts) { out.set(p, o); o += p.length; }
  return out;
}
// A store-only zip, every date 1 Jan 1980 and no extra fields, so it says nothing of the machine.
function makeZip(entries) {
  const enc = new TextEncoder(), local = [], central = [];
  let offset = 0;
  for (const [name, data] of entries) {
    const n = enc.encode(name), crc = crc32(data);
    const head = new Uint8Array(30 + n.length), dv = new DataView(head.buffer);
    dv.setUint32(0, 0x04034b50, true); dv.setUint16(4, 20, true); dv.setUint16(6, 0x800, true);
    dv.setUint16(12, 0x21, true); dv.setUint32(14, crc, true);
    dv.setUint32(18, data.length, true); dv.setUint32(22, data.length, true); dv.setUint16(26, n.length, true);
    head.set(n, 30);
    const cen = new Uint8Array(46 + n.length), cv = new DataView(cen.buffer);
    cv.setUint32(0, 0x02014b50, true); cv.setUint16(4, 20, true); cv.setUint16(6, 20, true); cv.setUint16(8, 0x800, true);
    cv.setUint16(14, 0x21, true); cv.setUint32(16, crc, true); cv.setUint32(20, data.length, true);
    cv.setUint32(24, data.length, true); cv.setUint16(28, n.length, true); cv.setUint32(42, offset, true);
    cen.set(n, 46);
    local.push(head, data); central.push(cen);
    offset += head.length + data.length;
  }
  const size = central.reduce((s, c) => s + c.length, 0), end = new Uint8Array(22), ev = new DataView(end.buffer);
  ev.setUint32(0, 0x06054b50, true); ev.setUint16(8, entries.length, true); ev.setUint16(10, entries.length, true);
  ev.setUint32(12, size, true); ev.setUint32(16, offset, true);
  const all = [...local, ...central, end], out = new Uint8Array(all.reduce((s, p) => s + p.length, 0));
  let o = 0; for (const p of all) { out.set(p, o); o += p.length; }
  return out;
}
const b64 = { to: (u8) => { let s = ""; for (let i = 0; i < u8.length; i += 0x8000) s += String.fromCharCode.apply(null, u8.subarray(i, i + 0x8000)); return btoa(s); },
  from: (s) => Uint8Array.from(atob(s), (c) => c.charCodeAt(0)) };

// ---- maths -----------------------------------------------------------------------------------
const M = {
  id: () => [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1],
  mul(a, b) { const o = new Array(16); for (let c = 0; c < 4; c++) for (let r = 0; r < 4; r++) {
    let s = 0; for (let k = 0; k < 4; k++) s += a[k * 4 + r] * b[c * 4 + k]; o[c * 4 + r] = s; } return o; },
  trs(t = [0, 0, 0], q = [0, 0, 0, 1], s = [1, 1, 1]) { const [x, y, z, w] = q;
    return [(1 - 2 * (y * y + z * z)) * s[0], 2 * (x * y + z * w) * s[0], 2 * (x * z - y * w) * s[0], 0,
      2 * (x * y - z * w) * s[1], (1 - 2 * (x * x + z * z)) * s[1], 2 * (y * z + x * w) * s[1], 0,
      2 * (x * z + y * w) * s[2], 2 * (y * z - x * w) * s[2], (1 - 2 * (x * x + y * y)) * s[2], 0, t[0], t[1], t[2], 1]; },
  pt: (m, x, y, z) => [m[0] * x + m[4] * y + m[8] * z + m[12], m[1] * x + m[5] * y + m[9] * z + m[13], m[2] * x + m[6] * y + m[10] * z + m[14]],
  dir: (m, x, y, z) => [m[0] * x + m[4] * y + m[8] * z, m[1] * x + m[5] * y + m[9] * z, m[2] * x + m[6] * y + m[10] * z],
  persp(fov, asp, n, f) { const t = 1 / Math.tan(fov / 2); return [t / asp, 0, 0, 0, 0, t, 0, 0, 0, 0, (f + n) / (n - f), -1, 0, 0, 2 * f * n / (n - f), 0]; },
  look(e, c, up) { const z = norm(sub(e, c)), x = norm(cross(up, z)), y = cross(z, x);
    return [x[0], y[0], z[0], 0, x[1], y[1], z[1], 0, x[2], y[2], z[2], 0, -dot(x, e), -dot(y, e), -dot(z, e), 1]; },
  inv(m) { const inv = new Array(16), [a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15] = m;
    inv[0] = a5 * a10 * a15 - a5 * a11 * a14 - a9 * a6 * a15 + a9 * a7 * a14 + a13 * a6 * a11 - a13 * a7 * a10;
    inv[4] = -a4 * a10 * a15 + a4 * a11 * a14 + a8 * a6 * a15 - a8 * a7 * a14 - a12 * a6 * a11 + a12 * a7 * a10;
    inv[8] = a4 * a9 * a15 - a4 * a11 * a13 - a8 * a5 * a15 + a8 * a7 * a13 + a12 * a5 * a11 - a12 * a7 * a9;
    inv[12] = -a4 * a9 * a14 + a4 * a10 * a13 + a8 * a5 * a14 - a8 * a6 * a13 - a12 * a5 * a10 + a12 * a6 * a9;
    inv[1] = -a1 * a10 * a15 + a1 * a11 * a14 + a9 * a2 * a15 - a9 * a3 * a14 - a13 * a2 * a11 + a13 * a3 * a10;
    inv[5] = a0 * a10 * a15 - a0 * a11 * a14 - a8 * a2 * a15 + a8 * a3 * a14 + a12 * a2 * a11 - a12 * a3 * a10;
    inv[9] = -a0 * a9 * a15 + a0 * a11 * a13 + a8 * a1 * a15 - a8 * a3 * a13 - a12 * a1 * a11 + a12 * a3 * a9;
    inv[13] = a0 * a9 * a14 - a0 * a10 * a13 - a8 * a1 * a14 + a8 * a2 * a13 + a12 * a1 * a10 - a12 * a2 * a9;
    inv[2] = a1 * a6 * a15 - a1 * a7 * a14 - a5 * a2 * a15 + a5 * a3 * a14 + a13 * a2 * a7 - a13 * a3 * a6;
    inv[6] = -a0 * a6 * a15 + a0 * a7 * a14 + a4 * a2 * a15 - a4 * a3 * a14 - a12 * a2 * a7 + a12 * a3 * a6;
    inv[10] = a0 * a5 * a15 - a0 * a7 * a13 - a4 * a1 * a15 + a4 * a3 * a13 + a12 * a1 * a7 - a12 * a3 * a5;
    inv[14] = -a0 * a5 * a14 + a0 * a6 * a13 + a4 * a1 * a14 - a4 * a2 * a13 - a12 * a1 * a6 + a12 * a2 * a5;
    inv[3] = -a1 * a6 * a11 + a1 * a7 * a10 + a5 * a2 * a11 - a5 * a3 * a10 - a9 * a2 * a7 + a9 * a3 * a6;
    inv[7] = a0 * a6 * a11 - a0 * a7 * a10 - a4 * a2 * a11 + a4 * a3 * a10 + a8 * a2 * a7 - a8 * a3 * a6;
    inv[11] = -a0 * a5 * a11 + a0 * a7 * a9 + a4 * a1 * a11 - a4 * a3 * a9 - a8 * a1 * a7 + a8 * a3 * a5;
    inv[15] = a0 * a5 * a10 - a0 * a6 * a9 - a4 * a1 * a10 + a4 * a2 * a9 + a8 * a1 * a6 - a8 * a2 * a5;
    const d = a0 * inv[0] + a1 * inv[4] + a2 * inv[8] + a3 * inv[12];
    return inv.map((v) => v / d); },
};
const sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
const add = (a, b) => [a[0] + b[0], a[1] + b[1], a[2] + b[2]];
const scale = (a, s) => [a[0] * s, a[1] * s, a[2] * s];
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const norm = (a) => { const l = Math.hypot(a[0], a[1], a[2]) || 1; return [a[0] / l, a[1] / l, a[2] / l]; };

// ---- glTF binary: the model in its bind pose ------------------------------------------------------
const COMP = { 5120: Int8Array, 5121: Uint8Array, 5122: Int16Array, 5123: Uint16Array, 5125: Uint32Array, 5126: Float32Array };
const SIZE = { SCALAR: 1, VEC2: 2, VEC3: 3, VEC4: 4, MAT4: 16 };
function glbParts(buf) {
  const dv = new DataView(buf);
  if (dv.getUint32(0, true) !== 0x46546c67) throw new Error("not a .glb file");
  const jsonLen = dv.getUint32(12, true);
  const doc = JSON.parse(new TextDecoder().decode(new Uint8Array(buf, 20, jsonLen)));
  let bin = null;
  const at = 20 + jsonLen;
  if (at + 8 <= buf.byteLength && dv.getUint32(at + 4, true) === 0x004e4942) bin = new Uint8Array(buf, at + 8, dv.getUint32(at, true));
  return [doc, bin];
}
function imageOf(doc, material) {
  const tex = doc.materials?.[material]?.pbrMetallicRoughness?.baseColorTexture;
  if (!tex) return null;
  const uri = doc.images?.[doc.textures?.[tex.index]?.source]?.uri;
  return uri ? uri.split("/").pop() : null;
}
function accessor(doc, bin, i) {
  const a = doc.accessors[i], n = SIZE[a.type], T = COMP[a.componentType], out = new Float32Array(a.count * n);
  if (a.bufferView === undefined) return out;
  const v = doc.bufferViews[a.bufferView], stride = v.byteStride || n * T.BYTES_PER_ELEMENT;
  const base = bin.byteOffset + (v.byteOffset || 0) + (a.byteOffset || 0), dv = new DataView(bin.buffer);
  const read = { 5120: (o) => dv.getInt8(o), 5121: (o) => dv.getUint8(o), 5122: (o) => dv.getInt16(o, true),
    5123: (o) => dv.getUint16(o, true), 5125: (o) => dv.getUint32(o, true), 5126: (o) => dv.getFloat32(o, true) }[a.componentType];
  const div = a.normalized ? { 5120: 127, 5121: 255, 5122: 32767, 5123: 65535 }[a.componentType] || 1 : 1;
  for (let k = 0; k < a.count; k++) for (let c = 0; c < n; c++) {
    const v2 = read(base + k * stride + c * T.BYTES_PER_ELEMENT);
    out[k * n + c] = div === 1 ? v2 : Math.max(v2 / div, -1);
  }
  return out;
}
// ext: the bytes of its buffer when that is a file of its own (the Aphelion's, shared by her models).
function loadGLB(buf, name, ext = null) {
  const [doc, own] = glbParts(buf), bin = own || ext;
  const world = new Array(doc.nodes?.length || 0);
  const walk = (i, parent) => {
    const nd = doc.nodes[i];
    const local = nd.matrix ? nd.matrix.slice() : M.trs(nd.translation, nd.rotation, nd.scale);
    world[i] = M.mul(parent, local);
    for (const c of nd.children || []) walk(c, world[i]);
  };
  const roots = doc.scenes?.[doc.scene || 0]?.nodes || doc.nodes.map((_, i) => i);
  for (const r of roots) walk(r, M.id());
  doc.nodes.forEach((_, i) => { if (!world[i]) walk(i, M.id()); });
  const prims = [];
  doc.nodes.forEach((nd, ni) => {
    // A part's chrome is a second mesh over the same triangles: left out, so the paint shows.
    if (nd.mesh === undefined || /_metal$/.test(nd.name || "")) return;
    let joints = null;
    if (nd.skin !== undefined) {
      const sk = doc.skins[nd.skin], ibm = sk.inverseBindMatrices !== undefined ? accessor(doc, bin, sk.inverseBindMatrices) : null;
      joints = sk.joints.map((j, k) => M.mul(world[j], ibm ? Array.from(ibm.subarray(k * 16, k * 16 + 16)) : M.id()));
    }
    for (const p of doc.meshes[nd.mesh].primitives) {
      if ((p.mode ?? 4) !== 4 || p.attributes.POSITION === undefined) continue;
      const pos = accessor(doc, bin, p.attributes.POSITION), count = pos.length / 3;
      const nrm = p.attributes.NORMAL !== undefined ? accessor(doc, bin, p.attributes.NORMAL) : new Float32Array(count * 3);
      const uv = p.attributes.TEXCOORD_0 !== undefined ? accessor(doc, bin, p.attributes.TEXCOORD_0) : new Float32Array(count * 2);
      const J = joints && p.attributes.JOINTS_0 !== undefined ? accessor(doc, bin, p.attributes.JOINTS_0) : null;
      const W = J && p.attributes.WEIGHTS_0 !== undefined ? accessor(doc, bin, p.attributes.WEIGHTS_0) : null;
      const P = new Float32Array(count * 3), N = new Float32Array(count * 3);
      for (let v = 0; v < count; v++) {
        let m = world[ni];
        if (J && W) {
          m = new Array(16).fill(0);
          for (let k = 0; k < 4; k++) { const w = W[v * 4 + k]; if (!w) continue; const jm = joints[J[v * 4 + k]] || M.id(); for (let e = 0; e < 16; e++) m[e] += jm[e] * w; }
        }
        const q = M.pt(m, pos[v * 3], pos[v * 3 + 1], pos[v * 3 + 2]), d = norm(M.dir(m, nrm[v * 3], nrm[v * 3 + 1], nrm[v * 3 + 2]));
        P.set(q, v * 3); N.set(d, v * 3);
      }
      let idx;
      if (p.indices !== undefined) idx = Uint32Array.from(accessor(doc, bin, p.indices)); else idx = Uint32Array.from({ length: count }, (_, i) => i);
      const image = imageOf(doc, p.material), mat = doc.materials?.[p.material] || {};
      const ship = !!(image && SHIP.test(image));
      prims.push({ P, N, uv, idx, image, surf: ship ? "ship" : null, cutout: mat.alphaMode === "MASK", blend: mat.alphaMode === "BLEND" });
    }
  });
  return { name, prims };
}

// ---- WebGL -----------------------------------------------------------------------------------
const canvas = $("gl"), over = $("over"), octx = over.getContext("2d");
const gl = canvas.getContext("webgl2", { antialias: true, alpha: true, premultipliedAlpha: true, preserveDrawingBuffer: false });
if (!gl) { status("This device's browser has no WebGL 2, which the painter needs."); throw new Error("no WebGL 2"); }
gl.pixelStorei(gl.UNPACK_COLORSPACE_CONVERSION_WEBGL, gl.NONE);
gl.pixelStorei(gl.UNPACK_PREMULTIPLY_ALPHA_WEBGL, false);
gl.pixelStorei(gl.UNPACK_FLIP_Y_WEBGL, false);
function program(vs, fs) {
  const p = gl.createProgram();
  for (const [type, src] of [[gl.VERTEX_SHADER, vs], [gl.FRAGMENT_SHADER, fs]]) {
    const s = gl.createShader(type); gl.shaderSource(s, "#version 300 es\nprecision highp float;\n" + src); gl.compileShader(s);
    if (!gl.getShaderParameter(s, gl.COMPILE_STATUS)) throw new Error(gl.getShaderInfoLog(s));
    gl.attachShader(p, s);
  }
  gl.bindAttribLocation(p, 0, "aP"); gl.bindAttribLocation(p, 1, "aN"); gl.bindAttribLocation(p, 2, "aT");
  gl.linkProgram(p);
  if (!gl.getProgramParameter(p, gl.LINK_STATUS)) throw new Error(gl.getProgramInfoLog(p));
  const u = {}; const n = gl.getProgramParameter(p, gl.ACTIVE_UNIFORMS);
  for (let i = 0; i < n; i++) { const name = gl.getActiveUniform(p, i).name; u[name] = gl.getUniformLocation(p, name); }
  return { p, u };
}
const VS_IN = "in vec3 aP; in vec3 aN; in vec2 aT;";
const drawProg = program(`${VS_IN} uniform mat4 uVP; out vec3 vN; out vec2 vT;
  void main(){ vN=aN; vT=aT; gl_Position=uVP*vec4(aP,1.0); }`,
`in vec3 vN; in vec2 vT; uniform sampler2D uBase, uPaint, uDecal, uMarks; uniform int uShip, uCut, uMarkOn, uGlass; uniform vec3 uL; out vec4 o;
  void main(){ vec4 b=texture(uBase,vT); if(uCut==1 && b.a<0.5) discard;
    vec3 c=b.rgb; if(uShip==1){ vec4 d=texture(uDecal,vT); c=c*(1.0-d.a)+d.rgb; vec4 p=texture(uPaint,vT); c=c*(1.0-p.a)+p.rgb; }
    float l=0.42+0.58*abs(dot(normalize(vN),uL)); c*=l;
    if(uShip==1&&uMarkOn==1){ vec4 m=texture(uMarks,vT); float st=step(0.5,fract((gl_FragCoord.x+gl_FragCoord.y)/10.0));
      c=mix(c,vec3(1.0,0.15,0.85),m.r*0.6*st); c=mix(c,vec3(0.2,0.8,1.0),m.g*0.45*(1.0-st)); }
    o=vec4(c,uGlass==1?b.a:1.0); }`);
const depthProg = program(`${VS_IN} uniform mat4 uVP; void main(){ gl_Position=uVP*vec4(aP,1.0); }`, "out vec4 o; void main(){ o=vec4(1.0); }");
const brushProg = program(`${VS_IN} uniform mat4 uVP; out vec3 vW; out vec3 vN; out vec4 vC;
  void main(){ vW=aP; vN=aN; vC=uVP*vec4(aP,1.0); gl_Position=vec4(aT*2.0-1.0,0.0,1.0); }`,
`in vec3 vW; in vec3 vN; in vec4 vC; uniform vec3 uC, uHN, uC2, uHN2, uCol; uniform float uR, uHard, uFlow, uNear, uFar;
  uniform int uOcc, uTwo; uniform sampler2D uDepth, uMarks; uniform float uRes; out vec4 o;
  float dab(vec3 c, vec3 hn, bool occ){ float d=length(vW-c)/uR; if(d>1.0||dot(normalize(vN),hn)<0.15) return 0.0;
    if(occ){ vec3 n=vC.xyz/vC.w; vec2 s=n.xy*0.5+0.5;
      if(s.x>0.0&&s.x<1.0&&s.y>0.0&&s.y<1.0&&vC.w>0.0){
        float z=texture(uDepth,s).r*2.0-1.0, eye=2.0*uNear*uFar/(uFar+uNear-z*(uFar-uNear));
        if(vC.w>eye+uR*0.35) return 0.0; } }
    return 1.0-smoothstep(uHard,1.0,d); }
  void main(){ float a=dab(uC,uHN,uOcc==1); if(uTwo==1) a=max(a,dab(uC2,uHN2,false));
    a*=1.0-texture(uMarks,gl_FragCoord.xy/uRes).g;
    if(a<=0.0) discard; a*=uFlow; o=vec4(uCol*a,a); }`);
const quadProg = program("in vec3 aP; out vec2 vT; void main(){ vT=aP.xy*0.5+0.5; gl_Position=vec4(aP.xy,0.0,1.0); }",
`in vec2 vT; uniform sampler2D uBase, uPaint, uDecal; uniform int uMode; uniform vec4 uCol; out vec4 o;
  uniform sampler2D uMarks;
  void main(){ if(uMode==1){ o=texture(uPaint,vT); return; } if(uMode==2){ o=uCol; return; }
    if(uMode==3){ float k=1.0-texture(uMarks,vT).g; o=vec4(uCol.rgb*k,k); return; }
    vec4 b=texture(uBase,vT), d=texture(uDecal,vT), p=texture(uPaint,vT);
    vec3 c=b.rgb*(1.0-d.a)+d.rgb; o=vec4(c*(1.0-p.a)+p.rgb,b.a); }`);
// Empties texels: a part's reset.
const clearProg = program(`${VS_IN} void main(){ gl_Position=vec4(aT*2.0-1.0,0.0,1.0); }`, "out vec4 o; void main(){ o=vec4(0.0); }");
// An imported image projected onto the ship: orthographic, along its direction, onto the surfaces
// that face it and that nothing nearer hides (its own depth map). Hue turned, opacity scaled.
const decalProg = program(`${VS_IN} out vec3 vW; out vec3 vN; void main(){ vW=aP; vN=aN; gl_Position=vec4(aT*2.0-1.0,0.0,1.0); }`,
`in vec3 vW; in vec3 vN; uniform vec3 uC, uR, uU, uD; uniform vec2 uHalf; uniform float uNear, uFar, uOpacity, uHue;
  uniform mat4 uPVP; uniform sampler2D uImg, uDepth, uMarks; uniform float uRes; out vec4 o;
  void main(){ vec3 q=vW-uC; float x=dot(q,uR)/uHalf.x, y=dot(q,uU)/uHalf.y;
    if(abs(x)>1.0||abs(y)>1.0||dot(normalize(vN),-uD)<0.05) discard;
    vec4 pc=uPVP*vec4(vW,1.0); vec2 s=pc.xy*0.5+0.5; float z=pc.z*0.5+0.5;
    if(z>texture(uDepth,s).r+0.004) discard;
    vec4 t=texture(uImg,vec2(x*0.5+0.5,0.5-y*0.5));
    float h=uHue, Y=dot(t.rgb,vec3(0.299,0.587,0.114)), I=dot(t.rgb,vec3(0.596,-0.274,-0.322)), Q=dot(t.rgb,vec3(0.211,-0.523,0.312));
    float I2=I*cos(h)-Q*sin(h), Q2=I*sin(h)+Q*cos(h);
    vec3 c=clamp(vec3(Y+0.956*I2+0.621*Q2, Y-0.272*I2-0.647*Q2, Y-1.106*I2+1.703*Q2),0.0,1.0);
    float a=t.a*uOpacity*(1.0-texture(uMarks,gl_FragCoord.xy/uRes).g); o=vec4(c*a,a); }`);
const quad = gl.createVertexArray(); gl.bindVertexArray(quad);
const qb = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, qb);
gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([-1, -1, 0, 1, -1, 0, -1, 1, 0, 1, 1, 0]), gl.STATIC_DRAW);
gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 0, 0);
gl.bindVertexArray(null);

function texture(w, h, pixels = null, nearest = false) {
  const t = gl.createTexture(); gl.bindTexture(gl.TEXTURE_2D, t);
  gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, w, h, 0, gl.RGBA, gl.UNSIGNED_BYTE, pixels);
  const f = nearest ? gl.NEAREST : gl.LINEAR;
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, f); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, f);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.REPEAT); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.REPEAT);
  return t;
}
async function imageTexture(buf) {
  const bmp = await createImageBitmap(new Blob([buf], { type: "image/png" }), { premultiplyAlpha: "none", colorSpaceConversion: "none" });
  const t = gl.createTexture(); gl.bindTexture(gl.TEXTURE_2D, t);
  gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, gl.RGBA, gl.UNSIGNED_BYTE, bmp);
  for (const [k, v] of [[gl.TEXTURE_MIN_FILTER, gl.LINEAR], [gl.TEXTURE_MAG_FILTER, gl.LINEAR], [gl.TEXTURE_WRAP_S, gl.REPEAT], [gl.TEXTURE_WRAP_T, gl.REPEAT]]) gl.texParameteri(gl.TEXTURE_2D, k, v);
  const out = { tex: t, w: bmp.width, h: bmp.height }; bmp.close?.(); return out;
}
const fbo = gl.createFramebuffer();
function target(tex) { gl.bindFramebuffer(gl.FRAMEBUFFER, fbo); gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, tex, 0); }
function readTex(tex, w, h) { target(tex); const px = new Uint8Array(w * h * 4); gl.readPixels(0, 0, w, h, gl.RGBA, gl.UNSIGNED_BYTE, px); gl.bindFramebuffer(gl.FRAMEBUFFER, null); return px; }
const grey = texture(1, 1, new Uint8Array([190, 194, 200, 255]));

// ---- state -----------------------------------------------------------------------------------
const S = {
  levels: [],                 // level folder names, "level_24"...
  files: new Set(),           // every path in the levels
  bases: new Map(),           // key -> {label, tex, w, h}
  baseKey: "blank",
  other: new Map(),           // other textures by file name
  res: 256, layer: null,      // the strokes: premultiplied RGBA, res x res
  tool: "paint", painting: true,
  undo: [], redo: [],
  cam: { yaw: 0.75, pitch: 0.35, dist: 10, target: [0, 0, 0] },
  bounds: null, info: {}, bg: true,
  library: [],                // {id, name, slot, res}
};
function newLayer(res, from = null) {
  const t = texture(res, res);
  if (from) { target(t); gl.viewport(0, 0, res, res); gl.useProgram(quadProg.p); gl.disable(gl.BLEND);
    gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, grey); gl.uniform1i(quadProg.u.uBase, 0);
    gl.activeTexture(gl.TEXTURE3); gl.bindTexture(gl.TEXTURE_2D, grey); gl.uniform1i(quadProg.u.uDecal, 3);
    gl.activeTexture(gl.TEXTURE1); gl.bindTexture(gl.TEXTURE_2D, from); gl.uniform1i(quadProg.u.uPaint, 1); gl.uniform1i(quadProg.u.uMode, 1);
    gl.bindVertexArray(quad); gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4); gl.bindFramebuffer(gl.FRAMEBUFFER, null); }
  return t;
}
S.layer = newLayer(S.res);
S.decals = []; S.decalTex = texture(S.res, S.res); S.active = null;
S.marks = texture(S.res, S.res, null, true); S.lock = null; S.sel = null;

// Surfaces: each texture that can be painted (the Star Explorer's paint job, each texture of each of
// Ratchet's looks) keeps its own strokes, images, locks, selection and undo. The one being painted
// lives in S; the rest wait in S.surfs. Prims name theirs (p.surf).
const SURF = ["res", "layer", "decalTex", "decals", "active", "marks", "lock", "sel", "undo", "redo"];
S.surfs = new Map([["ship", { key: "ship", label: "Star Explorer" }]]); S.cur = "ship";
function stash() { const s = S.surfs.get(S.cur); if (s) for (const f of SURF) s[f] = S[f]; }
function newSurface(key, label, base, res = 256) {
  const s = { key, label, base, orig: base, res, layer: newLayer(res), decalTex: texture(res, res), decals: [], active: null,
    marks: texture(res, res, null, true), lock: null, sel: null, undo: [], redo: [] };
  S.surfs.set(key, s); return s;
}
function useSurface(key) {
  if (key === S.cur || !S.surfs.has(key)) return;
  stash(); const s = S.surfs.get(key); for (const f of SURF) S[f] = s[f]; S.cur = key;
  $("res").value = String(S.res); if (S.tool === "move" && !S.decals.length) S.tool = "paint";
  undoButtons(); decalList(); selUI(); surfaceUI(); setTool(S.tool);
}
// The base under a surface's strokes: the Star Explorer's chosen in Base Texture, a look's its own.
function baseOf(key) { return key === "ship" ? S.bases.get(S.baseKey) : S.surfs.get(key)?.base; }
// Runs fn with another surface in S, quietly, and puts the one being painted back.
function withSurface(key, fn) {
  if (key === S.cur) return fn();
  stash(); const was = S.cur, s = S.surfs.get(key); for (const f of SURF) S[f] = s[f]; S.cur = key;
  try { return fn(); } finally { stash(); const w = S.surfs.get(was); for (const f of SURF) S[f] = w[f]; S.cur = was; }
}

function upload(part) {
  part.bufs = part.prims.map((p) => {
    const vao = gl.createVertexArray(); gl.bindVertexArray(vao);
    for (const [loc, data, n] of [[0, p.P, 3], [1, p.N, 3], [2, p.uv, 2]]) {
      const b = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, b); gl.bufferData(gl.ARRAY_BUFFER, data, gl.STATIC_DRAW);
      gl.enableVertexAttribArray(loc); gl.vertexAttribPointer(loc, n, gl.FLOAT, false, 0, 0);
    }
    const ib = gl.createBuffer(); gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ib); gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, p.idx, gl.STATIC_DRAW);
    // Each triangle's edges as lines too: the brush then reaches the texels on the islands' borders.
    const lines = new Uint32Array(p.idx.length * 2);
    for (let i = 0; i < p.idx.length; i += 3) { const [a, b, c] = [p.idx[i], p.idx[i + 1], p.idx[i + 2]]; lines.set([a, b, b, c, c, a], i * 2); }
    const lvao = gl.createVertexArray(); gl.bindVertexArray(lvao);
    for (const [loc, data, n] of [[0, p.P, 3], [1, p.N, 3], [2, p.uv, 2]]) {
      const b = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, b); gl.bufferData(gl.ARRAY_BUFFER, data, gl.STATIC_DRAW);
      gl.enableVertexAttribArray(loc); gl.vertexAttribPointer(loc, n, gl.FLOAT, false, 0, 0);
    }
    const lb = gl.createBuffer(); gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, lb); gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, lines, gl.STATIC_DRAW);
    gl.bindVertexArray(null);
    return { vao, n: p.idx.length, lvao, ln: lines.length };
  });
}

// ---- camera ------------------------------------------------------------------------------------
function camera() {
  const W = canvas.width, H = canvas.height, c = S.cam;
  const eye = add(c.target, scale([Math.cos(c.pitch) * Math.cos(c.yaw), Math.cos(c.pitch) * Math.sin(c.yaw), Math.sin(c.pitch)], c.dist));
  const view = M.look(eye, c.target, [0, 0, 1]);
  const near = c.dist * 0.02, far = c.dist * 20, proj = M.persp(0.75, W / Math.max(H, 1), near, far);
  return { eye, vp: M.mul(proj, view), W, H, near, far };
}
function homeView() {
  const b = S.bounds; if (!b) return;
  S.cam.target = scale(add(b[0], b[1]), 0.5);
  S.cam.dist = Math.max(Math.hypot(...sub(b[1], b[0])) * 1.25 / Math.min(1, canvas.width / Math.max(canvas.height, 1)), 0.01);
  S.cam.yaw = 0.75; S.cam.pitch = 0.35;
  draw();
}
function ray(x, y) {
  const { vp, eye, W, H } = camera(), inv = M.inv(vp);
  const nx = (x / W) * 2 - 1, ny = 1 - (y / H) * 2;
  const far = (() => { const v = [inv[0] * nx + inv[4] * ny + inv[8] + inv[12], inv[1] * nx + inv[5] * ny + inv[9] + inv[13], inv[2] * nx + inv[6] * ny + inv[10] + inv[14]]; const w = inv[3] * nx + inv[7] * ny + inv[11] + inv[15]; return scale(v, 1 / w); })();
  return { o: eye, d: norm(sub(far, eye)) };
}
// The nearest triangle of a shown part under (x, y): the point, its normal, its UV and whether it
// wears the paint job.
function pick(x, y) {
  const { o, d } = ray(x, y);
  let best = null;
  for (const part of S.shown) {
    for (const p of part.prims) {
      if (p.glass) continue;
      const P = p.P, I = p.idx;
      for (let i = 0; i < I.length; i += 3) {
        const a = I[i] * 3, b = I[i + 1] * 3, c = I[i + 2] * 3;
        const e1x = P[b] - P[a], e1y = P[b + 1] - P[a + 1], e1z = P[b + 2] - P[a + 2];
        const e2x = P[c] - P[a], e2y = P[c + 1] - P[a + 1], e2z = P[c + 2] - P[a + 2];
        const px = d[1] * e2z - d[2] * e2y, py = d[2] * e2x - d[0] * e2z, pz = d[0] * e2y - d[1] * e2x;
        const det = e1x * px + e1y * py + e1z * pz;
        if (Math.abs(det) < 1e-12) continue;
        const inv = 1 / det, tx = o[0] - P[a], ty = o[1] - P[a + 1], tz = o[2] - P[a + 2];
        const u = (tx * px + ty * py + tz * pz) * inv; if (u < 0 || u > 1) continue;
        const qx = ty * e1z - tz * e1y, qy = tz * e1x - tx * e1z, qz = tx * e1y - ty * e1x;
        const v = (d[0] * qx + d[1] * qy + d[2] * qz) * inv; if (v < 0 || u + v > 1) continue;
        const t = (e2x * qx + e2y * qy + e2z * qz) * inv;
        if (t <= 0 || (best && t >= best.t)) continue;
        best = { t, p, i, u, v };
      }
    }
  }
  if (!best) return null;
  const { p, i, u, v, t } = best, w = 1 - u - v, ia = p.idx[i], ib = p.idx[i + 1], ic = p.idx[i + 2];
  const lerp = (A, n) => Array.from({ length: n }, (_, k) => A[ia * n + k] * w + A[ib * n + k] * u + A[ic * n + k] * v);
  return { point: add(o, scale(d, t)), normal: norm(lerp(p.N, 3)), uv: lerp(p.uv, 2), surf: p.surf, ship: !!p.surf && p.surf === S.cur };
}

// ---- drawing -----------------------------------------------------------------------------------
let queued = false;
function draw() { if (!queued) { queued = true; requestAnimationFrame(() => { queued = false; render(); }); } }
function render() {
  const { vp, W, H } = camera();
  gl.bindFramebuffer(gl.FRAMEBUFFER, null); gl.viewport(0, 0, W, H);
  if (S.bg) gl.clearColor(0, 0, 0, 0); else gl.clearColor(0.08, 0.09, 0.11, 1);
  gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
  gl.enable(gl.DEPTH_TEST); gl.disable(gl.BLEND); gl.disable(gl.CULL_FACE);
  gl.useProgram(drawProg.p);
  gl.uniformMatrix4fv(drawProg.u.uVP, false, vp);
  const L = norm(sub(camera().eye, S.cam.target)); gl.uniform3fv(drawProg.u.uL, norm(add(L, [0, 0, 0.6])));
  gl.uniform1i(drawProg.u.uBase, 0); gl.uniform1i(drawProg.u.uPaint, 1); gl.uniform1i(drawProg.u.uDecal, 3);
  gl.activeTexture(gl.TEXTURE6); gl.bindTexture(gl.TEXTURE_2D, S.marks); gl.uniform1i(drawProg.u.uMarks, 6);
  const marking = S.sel || (S.lock && S.tool === "select") ? 1 : 0;
  // Glass (the Aphelion's canopy): see-through, over the rest; the brush and the clicks go through it.
  gl.uniform1i(drawProg.u.uGlass, 0);
  for (const glass of [false, true]) for (const part of S.shown) {
    if (glass) { gl.enable(gl.BLEND); gl.blendFuncSeparate(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA, gl.ONE, gl.ONE_MINUS_SRC_ALPHA); gl.depthMask(false); gl.uniform1i(drawProg.u.uGlass, 1); }
    part.prims.forEach((p, k) => {
      if (!!p.glass !== glass) return;
      // A painted texture: the one being painted from S, any other from its surface.
      const s = !p.surf ? null : p.surf === S.cur ? S : S.surfs.get(p.surf), base = s && baseOf(p.surf);
      gl.activeTexture(gl.TEXTURE0);
      gl.bindTexture(gl.TEXTURE_2D, s ? (base ? base.tex : grey) : (S.other.get(p.image)?.tex || grey));
      if (s) { gl.activeTexture(gl.TEXTURE1); gl.bindTexture(gl.TEXTURE_2D, s.layer); gl.activeTexture(gl.TEXTURE3); gl.bindTexture(gl.TEXTURE_2D, s.decalTex); }
      gl.uniform1i(drawProg.u.uShip, s ? 1 : 0); gl.uniform1i(drawProg.u.uMarkOn, s === S ? marking : 0);
      gl.uniform1i(drawProg.u.uCut, p.cutout || p.blend ? 1 : 0);
      gl.bindVertexArray(part.bufs[k].vao); gl.drawElements(gl.TRIANGLES, part.bufs[k].n, gl.UNSIGNED_INT, 0);
    });
  }
  gl.bindVertexArray(null); gl.disable(gl.BLEND); gl.depthMask(true);
}

// The camera's depth, for the brush to leave alone what is hidden behind.
let depthTex = null, depthFbo = null, depthSize = [0, 0];
function renderDepth() {
  const { vp, W, H } = camera();
  if (!depthTex || depthSize[0] !== W || depthSize[1] !== H) {
    depthTex = gl.createTexture(); gl.bindTexture(gl.TEXTURE_2D, depthTex);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.DEPTH_COMPONENT24, W, H, 0, gl.DEPTH_COMPONENT, gl.UNSIGNED_INT, null);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
    const c = texture(W, H);
    depthFbo = gl.createFramebuffer(); gl.bindFramebuffer(gl.FRAMEBUFFER, depthFbo);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, c, 0);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.TEXTURE_2D, depthTex, 0);
    depthSize = [W, H];
  }
  gl.bindFramebuffer(gl.FRAMEBUFFER, depthFbo); gl.viewport(0, 0, W, H);
  gl.clearDepth(1); gl.clear(gl.DEPTH_BUFFER_BIT | gl.COLOR_BUFFER_BIT); gl.enable(gl.DEPTH_TEST); gl.disable(gl.BLEND);
  gl.useProgram(depthProg.p); gl.uniformMatrix4fv(depthProg.u.uVP, false, vp);
  for (const part of S.shown) part.bufs.forEach((b, k) => { if (part.prims[k].glass) return; gl.bindVertexArray(b.vao); gl.drawElements(gl.TRIANGLES, b.n, gl.UNSIGNED_INT, 0); });
  gl.bindVertexArray(null); gl.bindFramebuffer(gl.FRAMEBUFFER, null);
}

// ---- the brush ---------------------------------------------------------------------------------
const hexRGB = (h) => [1, 3, 5].map((i) => parseInt(h.substr(i, 2), 16) / 255);
function brushRadius() { const b = S.bounds; const diag = b ? Math.hypot(...sub(b[1], b[0])) : 1; return diag * (0.004 + 0.0016 * +$("size").value); }
function mirrorOf(v, axis, isNormal) {
  const m = v.slice(), c = S.bounds ? (S.bounds[0][axis] + S.bounds[1][axis]) / 2 : 0;
  m[axis] = isNormal ? -v[axis] : 2 * c - v[axis]; return m;
}
// Dabs at points on the model (and their mirrors) into the strokes. Each dab draws the triangles,
// then their edges as lines where the triangles left a texel (the stencil): the texels on the UV
// islands' borders, which no triangle covers, are reached, and none is painted twice.
let stencil = null, stencilRes = 0;
function stamp(points) {
  if (!points.length) return;
  const { vp, near, far } = camera(), u = brushProg.u;
  target(S.layer); gl.viewport(0, 0, S.res, S.res);
  if (stencilRes !== S.res) {
    stencil ||= gl.createRenderbuffer(); gl.bindRenderbuffer(gl.RENDERBUFFER, stencil);
    gl.renderbufferStorage(gl.RENDERBUFFER, gl.DEPTH24_STENCIL8, S.res, S.res); stencilRes = S.res;
  }
  gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.DEPTH_STENCIL_ATTACHMENT, gl.RENDERBUFFER, stencil);
  gl.disable(gl.DEPTH_TEST); gl.enable(gl.BLEND); gl.enable(gl.STENCIL_TEST);
  gl.stencilOp(gl.KEEP, gl.KEEP, gl.REPLACE); gl.stencilMask(0xff);
  if (S.tool === "erase") gl.blendFuncSeparate(gl.ZERO, gl.ONE_MINUS_SRC_ALPHA, gl.ZERO, gl.ONE_MINUS_SRC_ALPHA);
  else gl.blendFuncSeparate(gl.ONE, gl.ONE_MINUS_SRC_ALPHA, gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
  gl.useProgram(brushProg.p);
  gl.uniformMatrix4fv(u.uVP, false, vp); gl.uniform1f(u.uNear, near); gl.uniform1f(u.uFar, far);
  gl.uniform1f(u.uR, brushRadius()); gl.uniform1f(u.uHard, Math.min(+$("hard").value / 100, 0.99));
  gl.uniform1f(u.uFlow, Math.pow(+$("flow").value / 100, 1.6));
  gl.uniform3fv(u.uCol, hexRGB($("colour").value));
  gl.activeTexture(gl.TEXTURE2); gl.bindTexture(gl.TEXTURE_2D, depthTex); gl.uniform1i(u.uDepth, 2);
  gl.activeTexture(gl.TEXTURE6); gl.bindTexture(gl.TEXTURE_2D, S.marks); gl.uniform1i(u.uMarks, 6); gl.uniform1f(u.uRes, S.res);
  const axis = +$("mirror").value, through = $("through").checked || !depthTex;
  gl.uniform1i(u.uOcc, through ? 0 : 1); gl.uniform1i(u.uTwo, axis >= 0 ? 1 : 0);
  // Each texel once a dab: a part and its mirrored twin share their texels, and so may a mirror.
  gl.stencilFunc(gl.NOTEQUAL, 1, 0xff);
  for (const { point, normal } of points) {
    gl.uniform3fv(u.uC, point); gl.uniform3fv(u.uHN, normal);
    if (axis >= 0) { gl.uniform3fv(u.uC2, mirrorOf(point, axis, false)); gl.uniform3fv(u.uHN2, mirrorOf(normal, axis, true)); }
    gl.clearStencil(0); gl.clear(gl.STENCIL_BUFFER_BIT);
    for (const lines of [false, true]) for (const part of S.shown) part.prims.forEach((p, k) => {
      if (p.surf !== S.cur) return;
      const b = part.bufs[k];
      if (lines) { gl.bindVertexArray(b.lvao); gl.drawElements(gl.LINES, b.ln, gl.UNSIGNED_INT, 0); }
      else { gl.bindVertexArray(b.vao); gl.drawElements(gl.TRIANGLES, b.n, gl.UNSIGNED_INT, 0); }
    });
  }
  gl.bindVertexArray(null); gl.disable(gl.BLEND); gl.disable(gl.STENCIL_TEST);
  gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.DEPTH_STENCIL_ATTACHMENT, gl.RENDERBUFFER, null);
  gl.bindFramebuffer(gl.FRAMEBUFFER, null);
}

// ---- undo --------------------------------------------------------------------------------------
const UNDO_BYTES = 96 << 20;
function remember() {
  if (S.sel) S.sel.fresh = false;
  S.undo.push({ res: S.res, px: readTex(S.layer, S.res, S.res) }); S.redo = [];
  let bytes = S.undo.reduce((n, u) => n + u.px.length, 0);
  while (bytes > UNDO_BYTES && S.undo.length > 1) bytes -= S.undo.shift().px.length;
  undoButtons();
}
function restore(from, to) {
  if (!from.length) return;
  to.push({ res: S.res, px: readTex(S.layer, S.res, S.res) });
  const u = from.pop();
  if (u.res !== S.res) { S.res = u.res; $("res").value = String(u.res); }
  S.layer = texture(S.res, S.res, u.px);
  if (S.sel) { S.sel.fresh = false; S.sel.changed = false; }
  undoButtons(); draw();
}
function undoButtons() { $("undo").disabled = !S.undo.length; $("redo").disabled = !S.redo.length; }

// ---- pointer -----------------------------------------------------------------------------------
const pointers = new Map();
let stroke = null, drag = null, hover = null;
function canvasXY(e) { const r = canvas.getBoundingClientRect(), k = canvas.width / r.width; return [(e.clientX - r.left) * k, (e.clientY - r.top) * k]; }
canvas.addEventListener("contextmenu", (e) => e.preventDefault());
canvas.addEventListener("pointerdown", (e) => {
  canvas.setPointerCapture(e.pointerId);
  pointers.set(e.pointerId, canvasXY(e));
  if (pointers.size > 1) { if (stroke) endStroke(); drag = { pinch: pinchOf() }; return; }
  const [x, y] = canvasXY(e);
  const orbit = !S.painting || e.button === 1 || e.button === 2 || e.altKey;
  if (!orbit && S.shown.length) {
    const hit = pick(x, y);
    // Ratchet: a click on another of the look's textures goes on painting that one.
    if (hit && hit.surf && !hit.ship && S.tool !== "move") { useSurface(hit.surf); hit.ship = true; }
    if (S.tool === "pick") { if (hit && hit.ship) pickColour(hit.uv); return; }
    if (S.tool === "select") { if (hit && hit.ship) selectAt(hit.uv); return; }
    if (S.tool === "move") { if (hit && S.active) { moveDecal(x, y); stroke = { move: true }; return; } }
    if (hit && hit.ship) { renderDepth(); remember(); stroke = { last: hit }; stamp([hit]); draw(); return; }
  }
  drag = { x, y, pan: e.shiftKey || e.button === 1 };
});
function pinchOf() { const [a, b] = [...pointers.values()]; return { d: Math.hypot(a[0] - b[0], a[1] - b[1]), c: [(a[0] + b[0]) / 2, (a[1] + b[1]) / 2] }; }
canvas.addEventListener("pointermove", (e) => {
  const [x, y] = canvasXY(e);
  if (pointers.has(e.pointerId)) pointers.set(e.pointerId, [x, y]);
  if (stroke && stroke.move) moveDecal(x, y);
  else if (stroke) {
    const hit = pick(x, y);
    if (hit && hit.ship) {
      const step = brushRadius() * 0.3, from = stroke.last.point, gap = Math.hypot(...sub(hit.point, from));
      const pts = [];
      for (let s = step; s < gap; s += step) pts.push({ point: add(from, scale(sub(hit.point, from), s / gap)), normal: hit.normal });
      pts.push(hit); stamp(pts); stroke.last = hit; draw();
    }
  } else if (drag && drag.pinch && pointers.size > 1) {
    const now = pinchOf();
    S.cam.dist *= drag.pinch.d / Math.max(now.d, 1);
    S.cam.yaw -= (now.c[0] - drag.pinch.c[0]) * 0.006; S.cam.pitch = Math.max(-1.5, Math.min(1.5, S.cam.pitch + (now.c[1] - drag.pinch.c[1]) * 0.006));
    drag.pinch = now; draw();
  } else if (drag && !drag.pinch) {
    const dx = x - drag.x, dy = y - drag.y; drag.x = x; drag.y = y;
    if (drag.pan) {
      const { eye } = camera(), f = norm(sub(S.cam.target, eye)), r = norm(cross(f, [0, 0, 1])), up = cross(r, f), k = S.cam.dist * 0.0015;
      S.cam.target = add(S.cam.target, add(scale(r, -dx * k), scale(up, dy * k)));
    } else { S.cam.yaw -= dx * 0.008; S.cam.pitch = Math.max(-1.5, Math.min(1.5, S.cam.pitch + dy * 0.008)); }
    draw();
  }
  hover = S.painting && e.pointerType !== "touch" ? [x, y] : null; cursor();
});
function endStroke() { if (stroke) { stroke = null; draw(); } }
for (const ev of ["pointerup", "pointercancel"]) canvas.addEventListener(ev, (e) => {
  pointers.delete(e.pointerId); endStroke(); if (!pointers.size) drag = null; else if (pointers.size === 1) drag = null;
});
canvas.addEventListener("pointerleave", () => { hover = null; cursor(); });
canvas.addEventListener("wheel", (e) => { e.preventDefault(); S.cam.dist *= Math.exp(e.deltaY * 0.001); draw(); }, { passive: false });
// The brush's ring where the pointer is.
function cursor() {
  octx.clearRect(0, 0, over.width, over.height);
  if (!hover || S.tool === "pick" || S.tool === "move" || S.tool === "select" || !S.shown.length) return;
  const hit = pick(...hover); if (!hit) return;
  const { vp, W, H } = camera(), { eye } = camera();
  const proj = (p) => { const x = vp[0] * p[0] + vp[4] * p[1] + vp[8] * p[2] + vp[12], y = vp[1] * p[0] + vp[5] * p[1] + vp[9] * p[2] + vp[13], w = vp[3] * p[0] + vp[7] * p[1] + vp[11] * p[2] + vp[15]; return [(x / w * 0.5 + 0.5) * W, (0.5 - y / w * 0.5) * H]; };
  const side = norm(cross(sub(hit.point, eye), [0, 0, 1])), c = proj(hit.point), e = proj(add(hit.point, scale(side, brushRadius())));
  octx.strokeStyle = hit.surf ? "rgba(255,255,255,.85)" : "rgba(255,120,90,.8)"; octx.lineWidth = 1.5;
  octx.beginPath(); octx.arc(c[0], c[1], Math.max(2, Math.hypot(e[0] - c[0], e[1] - c[1])), 0, 7); octx.stroke();
}

// ---- base textures, composite, colour pick -----------------------------------------------------
// The paint job as the game will see it: the base (scaled to the size chosen, pixel for pixel) with
// the strokes over it, its alpha the base's. Rows top first, as a PNG's.
function composite() {
  const out = texture(S.res, S.res);
  target(out); gl.viewport(0, 0, S.res, S.res); gl.disable(gl.BLEND); gl.disable(gl.DEPTH_TEST);
  gl.useProgram(quadProg.p); gl.uniform1i(quadProg.u.uMode, 0);
  const base = baseOf(S.cur);
  gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, base ? base.tex : grey);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
  gl.activeTexture(gl.TEXTURE1); gl.bindTexture(gl.TEXTURE_2D, S.layer);
  gl.activeTexture(gl.TEXTURE3); gl.bindTexture(gl.TEXTURE_2D, S.decalTex);
  gl.uniform1i(quadProg.u.uBase, 0); gl.uniform1i(quadProg.u.uPaint, 1); gl.uniform1i(quadProg.u.uDecal, 3);
  gl.bindVertexArray(quad); gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4); gl.bindVertexArray(null);
  const px = new Uint8Array(S.res * S.res * 4); gl.readPixels(0, 0, S.res, S.res, gl.RGBA, gl.UNSIGNED_BYTE, px);
  gl.bindFramebuffer(gl.FRAMEBUFFER, null);
  gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, base ? base.tex : grey);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
  gl.deleteTexture(out);
  return px;
}
function pickColour(uv) {
  const px = composite(), x = Math.min(S.res - 1, Math.max(0, Math.floor((uv[0] - Math.floor(uv[0])) * S.res)));
  const y = Math.min(S.res - 1, Math.max(0, Math.floor((uv[1] - Math.floor(uv[1])) * S.res))), i = (y * S.res + x) * 4;
  $("colour").value = "#" + [px[i], px[i + 1], px[i + 2]].map((v) => v.toString(16).padStart(2, "0")).join("");
  $("hex").textContent = $("colour").value; setTool("paint");
}
function fillLayer(rgba) {
  target(S.layer); gl.viewport(0, 0, S.res, S.res); gl.disable(gl.BLEND);
  gl.clearColor(rgba[0] * rgba[3], rgba[1] * rgba[3], rgba[2] * rgba[3], rgba[3]); gl.clear(gl.COLOR_BUFFER_BIT);
  gl.bindFramebuffer(gl.FRAMEBUFFER, null); draw();
}
function baseOptions() {
  const sel = $("base"), keep = S.baseKey; sel.innerHTML = "";
  const opt = (v, t) => { const o = document.createElement("option"); o.value = v; o.textContent = t; sel.append(o); };
  opt("blank", "Blank (untextured)");
  const game = document.createElement("optgroup"); game.label = "The game's paint jobs";
  const mine = document.createElement("optgroup"); mine.label = "My paint jobs";
  const imp = document.createElement("optgroup"); imp.label = "Imported";
  const temp = document.createElement("optgroup"); temp.label = "Temp saves";
  for (const [k, b] of S.bases) { if (k === "blank") continue; const o = document.createElement("option"); o.value = k; o.textContent = b.label; ({ g: game, m: mine, i: imp, t: temp })[k[0]].append(o); }
  for (const g of [game, mine, imp, temp]) if (g.children.length) sel.append(g);
  sel.value = S.bases.has(keep) || keep === "blank" ? keep : "blank"; S.baseKey = sel.value;
}

// ---- the ship ----------------------------------------------------------------------------------
// The Ship Shack builds the ship from these classes, one per slot, chosen by the ship word's bits
// (src/game/002F9BC0-preview-g8.c; the tables at 0x1A8C20 of the boot program). Every part shares
// one transform; a paired part is drawn again mirrored across the ship's Y axis (the 0x8000 flag).
// The level's other models wearing the paint (3412, 4312 and the port's 6031/6032) are copies on
// the same texture, so painting these covers them too.
const SLOTS = [   // section: the heading it is listed under; each slot holds one part at most
  { name: "Hull", parts: [[4305, "Standard Nose"], [4306, "Split Nose"], [4307, "Scoop Nose"]] },
  { name: "Wings", pair: true, parts: [[4308, "Standard Wings"], [4309, "Hi-Lift Wings"], [4310, "Heavy Ordnance Wings"]] },
  { name: "Lasers", pair: true, parts: [[4314, "Standard Lasers"], [4315, "Fusion Laser Cannons"]] },
  { name: "Missiles", pair: true, parts: [[4318, "Standard Missiles"], [4319, "Fast-lock Missiles"]] },
  { name: "Torpedoes", pair: true, parts: [[4325, "No Torpedoes"], [4320, "Torpedo Launcher"], [4321, "Multi-Torpedo Launcher"]] },
  { name: "Mines", pair: true, empty: true, parts: [[4316, "Electro Mine Launcher"], [4317, "Mega-Mine Launcher"]] },
  { name: "Shields", parts: [[4742, "Standard Shielding System"], [4743, "Advanced Shielding System"], [4744, "Ultra-Charge Shielding System"]] },
  { name: "Underside", empty: true, parts: [[4322, "Nuclear Detonation Device"]] },
  { name: "Rear", parts: [[4311, "Standard Engine"], [4313, "Triple Boost Acceleration Engine"]] },
  { section: "Rear", empty: true, parts: [[4324, "Hyperspace Warp System"]] },
];
const UNPAINTED = [4323];                     // always on the ship, wears no paint: drawn, not painted
S.fit = SLOTS.map((sl) => (sl.empty ? -1 : 0));      // the assembled ship: a part per slot (-1 none)
S.loose = new Set();                          // laid out: the parts shown
S.assembled = true;
S.byClass = new Map();                        // class -> loaded model
S.shown = [];                                 // what is drawn: {prims, bufs}

async function readLevels() {
  const list = await host.list();
  S.files = new Set(list.map((f) => f.path));
  S.levels = [...new Set(list.map((f) => f.path.match(/^(level_\d+)\//)?.[1]).filter(Boolean))].sort();
  findLooks();
  const lv = S.levels.includes("level_24") ? "level_24" : null;
  if (!lv) { $("srcnote").textContent = "The Ship Shack (level_24) is not in these levels."; return; }
  S.shipLevel = lv;
  // Its manifest: each class's scale, which the game draws a part's model units at.
  let classes = {};
  try {
    const man = JSON.parse(new TextDecoder().decode(await host.read(`${lv}/manifest.json`)));
    classes = man.classes?.moby || {};
  } catch { /* scale 1 */ }
  for (const cls of [...SLOTS.flatMap((sl) => sl.parts.map(([c]) => c)), ...UNPAINTED]) {
    const path = `${lv}/mobys/moby_${cls}.glb`;
    if (!S.files.has(path)) continue;
    const model = loadGLB(await host.read(path), String(cls)), k = +classes[cls]?.scale || 1;
    for (const p of model.prims) for (let i = 0; i < p.P.length; i++) p.P[i] *= k;
    model.cls = cls; S.byClass.set(cls, model);
    for (const p of model.prims) if (!p.surf && p.image && !S.other.has(p.image) && S.files.has(`${lv}/textures/${p.image}`)) {
      try { S.other.set(p.image, await imageTexture(await host.read(`${lv}/textures/${p.image}`))); } catch { /* grey */ }
    }
  }
  for (const sl of SLOTS) for (const [c] of sl.parts) if (S.byClass.has(c)) S.loose.add(c);
  for (let n = 0; n < 18; n++) {
    const path = `${lv}/textures/${paintFile(n)}`;
    if (!S.files.has(path)) continue;
    S.bases.set(`g${n}`, { label: `${n}: ${GAME_PAINTS[n]}`, ...(await imageTexture(await host.read(path))) });
  }
  $("source").hidden = true;
  baseOptions();
  if (S.bases.has("g0") && S.baseKey === "blank") { S.baseKey = "g0"; $("base").value = "g0"; }
  partsList(); layout(); homeView();
  if (!$("pricerows").hidden) iconSwatches();
  status("Left click to paint, right click to orbit, middle click and drag to move camera, scroll or pinch to zoom.");
}
// A part's triangles moved (and mirrored across Y), as a new thing to draw.
function placed(model, offset, mirror) {
  const prims = model.prims.map((p) => {
    const P = new Float32Array(p.P.length), N = new Float32Array(p.N.length);
    for (let i = 0; i < P.length; i += 3) {
      P[i] = p.P[i] + offset[0]; P[i + 1] = (mirror ? -p.P[i + 1] : p.P[i + 1]) + offset[1]; P[i + 2] = p.P[i + 2] + offset[2];
      N[i] = p.N[i]; N[i + 1] = mirror ? -p.N[i + 1] : p.N[i + 1]; N[i + 2] = p.N[i + 2];
    }
    return { ...p, P, N };
  });
  const inst = { prims, cls: model.cls }; upload(inst); return inst;
}
function boxOf(model) {
  const lo = [Infinity, Infinity, Infinity], hi = [-Infinity, -Infinity, -Infinity];
  for (const p of model.prims) for (let i = 0; i < p.P.length; i += 3) for (let k = 0; k < 3; k++) { lo[k] = Math.min(lo[k], p.P[i + k]); hi[k] = Math.max(hi[k], p.P[i + k]); }
  return [lo, hi];
}
// Assembled: the fitted part of each slot where the Ship Shack puts it, a pair's twin mirrored.
// Laid out: each part shown on its own, in a grid with room between them.
function layout() {
  for (const inst of S.shown) for (const b of inst.bufs) { gl.deleteVertexArray(b.vao); gl.deleteVertexArray(b.lvao); }
  S.shown = [];
  if (S.assembled) {
    SLOTS.forEach((sl, i) => {
      const m = S.fit[i] >= 0 && S.byClass.get(sl.parts[S.fit[i]][0]);
      if (!m) return;
      S.shown.push(placed(m, [0, 0, 0], false));
      if (sl.pair) S.shown.push(placed(m, [0, 0, 0], true));
    });
    for (const c of UNPAINTED) if (S.byClass.has(c)) S.shown.push(placed(S.byClass.get(c), [0, 0, 0], false));
  } else {
    // A row a slot, each part as wide as it is, front to the right as on the ship.
    let y = 0;
    for (const sl of SLOTS) {
      const models = sl.parts.map(([c]) => c).filter((c) => S.loose.has(c) && S.byClass.has(c)).map((c) => S.byClass.get(c));
      if (!models.length) continue;
      const boxes = models.map(boxOf), deep = Math.max(...boxes.map(([lo, hi]) => hi[1] - lo[1]));
      const gap = Math.max(0.6, deep * 0.35);
      let x = 0;
      models.forEach((m, i) => {
        const [lo, hi] = boxes[i];
        S.shown.push(placed(m, [x - lo[0], y - (lo[1] + hi[1]) / 2, -lo[2]], false));
        x += hi[0] - lo[0] + gap;
      });
      y -= deep + gap;
    }
  }
  bounds(); draw();
}
function bounds() {
  let lo = [Infinity, Infinity, Infinity], hi = [-Infinity, -Infinity, -Infinity];
  for (const inst of S.shown) for (const p of inst.prims) for (let i = 0; i < p.P.length; i += 3) for (let k = 0; k < 3; k++) {
    lo[k] = Math.min(lo[k], p.P[i + k]); hi[k] = Math.max(hi[k], p.P[i + k]); }
  S.bounds = lo[0] <= hi[0] ? [lo, hi] : null;
}
// Ship Parts: every part can be shown or hidden; assembled, a slot holds one part at most. Each
// part's Reset (clicked twice) wipes the strokes and imported images on its texels.
function partsList() {
  const box = $("partlist"); box.innerHTML = "";
  let section = "";
  SLOTS.forEach((sl, i) => {
    const name = sl.section || sl.name;
    if (!sl.parts.some(([c]) => S.byClass.has(c))) return;
    if (name !== section) { const h = document.createElement("div"); h.className = "slot"; h.textContent = name; box.append(h); section = name; }
    sl.parts.forEach(([c, label], k) => {
      if (!S.byClass.has(c)) return;
      const row = document.createElement("div"), l = document.createElement("label"), inp = document.createElement("input");
      row.className = "part"; inp.type = "checkbox";
      inp.checked = S.assembled ? S.fit[i] === k : S.loose.has(c);
      inp.onchange = () => {
        if (S.assembled) { S.fit[i] = inp.checked ? k : -1; partsList(); layout(); }
        else { inp.checked ? S.loose.add(c) : S.loose.delete(c); layout(); homeView(); }
      };
      const reset = document.createElement("button"); reset.textContent = "Reset"; reset.className = "reset";
      reset.onclick = () => {
        if (reset.dataset.armed) { clearTimeout(+reset.dataset.armed); resetPart(c); reset.textContent = "Reset"; delete reset.dataset.armed; return; }
        reset.textContent = "Are you sure?"; reset.classList.add("armed");
        reset.dataset.armed = String(setTimeout(() => { reset.textContent = "Reset"; reset.classList.remove("armed"); delete reset.dataset.armed; }, 4000));
      };
      l.append(inp, document.createTextNode(" " + label)); row.append(l, reset); box.append(row);
    });
  });
}
// A part's texels (its triangles and their edges, at their UVs) emptied in the strokes, and left
// out of every imported image's projection.
function resetPart(cls) {
  const model = S.byClass.get(cls); if (!model) return;
  remember();
  const inst = placed(model, [0, 0, 0], false);
  target(S.layer); gl.viewport(0, 0, S.res, S.res); gl.disable(gl.BLEND); gl.disable(gl.DEPTH_TEST);
  gl.useProgram(clearProg.p);
  for (const t of [S.layer, ...S.decals.map((d) => d.tex).filter(Boolean)]) {
    target(t); gl.viewport(0, 0, S.res, S.res);
    inst.prims.forEach((p, k) => {
      if (p.surf !== S.cur) return;
      gl.bindVertexArray(inst.bufs[k].vao); gl.drawElements(gl.TRIANGLES, inst.bufs[k].n, gl.UNSIGNED_INT, 0);
      gl.bindVertexArray(inst.bufs[k].lvao); gl.drawElements(gl.LINES, inst.bufs[k].ln, gl.UNSIGNED_INT, 0);
    });
  }
  gl.bindVertexArray(null); gl.bindFramebuffer(gl.FRAMEBUFFER, null);
  for (const b of inst.bufs) { gl.deleteVertexArray(b.vao); gl.deleteVertexArray(b.lvao); }
  for (const d of S.decals) d.skip.add(cls);
  composeDecals();
  status(`${(SLOTS.flatMap((sl) => sl.parts).find(([c]) => c === cls) || [0, "Part"])[1]} reset.`);
}

// ---- Ratchet's looks -----------------------------------------------------------------------------
// The game draws Ratchet as class 6000 + look (look 0 is class 0), from every level's folder; each
// look's textures are its own (1000 + 16 x look onwards). The keys are Model Swap Framework's
// (imports/catalogue.txt "look" lines), so a pack names the looks as MSF does.
const GC_LOOKS = [["gc0", "Commando Suit", 0], ["gc1", "Tetrafiber Armor", 6001], ["gc2", "Duraplate Armor", 6002],
  ["gc3", "Electrosteel Armor", 6003], ["gc4", "Carbonox Armor", 6004]];
S.mode = "ship"; S.looks = new Map(); S.lookModels = new Map(); S.look = null; S.cams = {};
S.msf = new Map();                            // MSF's folder, picked: path from its catalogue's folder -> File
const unpaintable = (img) => !img || img === "metal_chrome.png" || /untextured/.test(img);
// A look's file: MSF's picked folder first, then the game's level folder.
async function lookFile(look, path) {
  if (look.src === "msf" && S.msf.has(path)) return S.msf.get(path).arrayBuffer();
  if (path.startsWith("textures/") && S.lookLevel && S.files.has(`${S.lookLevel}/${path}`)) return host.read(`${S.lookLevel}/${path}`);
  if (look.src === "game") return host.read(`${S.lookLevel}/${path}`);
  throw new Error(`${path.split("/").pop()} is not there`);
}
function findLooks() {
  // The level folder holding the most of the five armors (a played level holds them all).
  const has = (lv) => GC_LOOKS.filter(([, , c]) => S.files.has(`${lv}/mobys/moby_${c}.glb`)).length;
  S.lookLevel = S.levels.reduce((best, lv) => (has(lv) > (best ? has(best) : 0) ? lv : best), null);
  if (S.lookLevel) for (const [key, name, cls] of GC_LOOKS) if (S.files.has(`${S.lookLevel}/mobys/moby_${cls}.glb`)) S.looks.set(key, { key, name, cls, src: "game" });
  lookOptions();
}
function lookOptions() {
  const sel = $("look"), keep = S.look; sel.innerHTML = "";
  const groups = { game: "The game's armors", msf: "From Model Swap Framework" };
  for (const [src, label] of Object.entries(groups)) {
    const g = document.createElement("optgroup"); g.label = label;
    for (const l of S.looks.values()) if (l.src === src) { const o = document.createElement("option"); o.value = l.key; o.textContent = l.name; g.append(o); }
    if (g.children.length) sel.append(g);
  }
  if (keep) sel.value = keep;
  replaceOptions(); libraryList();
}
async function showLook(key) {
  const look = S.looks.get(key); if (!look) return;
  status(`Loading ${look.name}…`);
  let model = S.lookModels.get(key);
  if (!model) {
    model = loadGLB(await lookFile(look, `mobys/moby_${look.cls}.glb`), key);
    model.prims = model.prims.map(unwrapped); // 3.0.1: textures past 0 to 1 (Carbonox, Magnaplate, Adamantine...) paint too
    for (const p of model.prims) {      // drawn in its model units: only the camera cares
      p.surf = unpaintable(p.image) ? null : `${key}|${p.image}`;
      if (p.surf && !S.surfs.has(p.surf)) {
        let base = null;
        try { base = await imageTexture(await lookFile(look, `textures/${p.image}`)); } catch { /* grey */ }
        newSurface(p.surf, p.image, base).size = base ? base.w : 0;
      }
    }
    model.cls = key; S.lookModels.set(key, model);
  }
  S.look = key; $("look").value = key;
  if (S.mode !== "ratchet") return;
  for (const inst of S.shown) for (const b of inst.bufs) { gl.deleteVertexArray(b.vao); gl.deleteVertexArray(b.lvao); }
  S.shown = [placed(model, [0, 0, 0], false)]; bounds();
  if (!S.cams[key]) { S.cam = { ...S.cam, target: [0, 0, 0] }; homeView(); } else { S.cam = S.cams[key]; draw(); }
  S.cams[key] = S.cam;
  // The biggest texture first: the body.
  const surfs = lookSurfaces(key);
  if (surfs.length) useSurface(surfs[0].key); else surfaceUI();
  replaceOptions();
  status("Left click to paint, right click to orbit, middle click and drag to move camera, scroll or pinch to zoom.");
}
function lookSurfaces(key) { return [...S.surfs.values()].filter((s) => s.key.startsWith(key + "|")).sort((a, b) => (b.size || 0) - (a.size || 0)); }
// The texture being painted, and a list to choose another (a click on the model chooses it too).
function surfaceUI() {
  const sel = $("surface"); sel.innerHTML = "";
  if (S.mode === "aph") {
    const a = $("aphsurf"); a.innerHTML = "";
    for (const [t, label] of APH_PICS) { const o = document.createElement("option"); o.value = `aph|${t}`; o.textContent = label; a.append(o); }
    a.value = S.cur; return;
  }
  if (S.mode !== "ratchet" || !S.look) return;
  lookSurfaces(S.look).forEach((s, i) => {
    const o = document.createElement("option"); o.value = s.key;
    o.textContent = `Texture ${i + 1}${s.size ? ` (${s.size} × ${s.size})` : ""}`; sel.append(o);
  });
  sel.value = S.cur;
}
function replaceOptions() {
  const sel = $("replaces"), keep = sel.value; sel.innerHTML = "";
  for (const l of S.looks.values()) { const o = document.createElement("option"); o.value = l.key; o.textContent = `Replace ${l.name}`; sel.append(o); }
  const o = document.createElement("option"); o.value = "new"; o.textContent = "A new look"; sel.append(o);
  sel.value = keep && [...sel.options].some((x) => x.value === keep) ? keep : (S.look || "new");
  armorUI();
}
// Model Swap Framework's imports folder, picked by the player: its catalogue's looks join the list.
async function takeMSF(list) {
  const cat = list.find((f) => /(^|\/)catalogue\.txt$/.test((f.webkitRelativePath || f.name).replace(/\\/g, "/")));
  if (!cat) { status("No catalogue.txt there: choose Model Swap Framework's imports folder (run Import Looks first)."); return; }
  const root = (cat.webkitRelativePath || cat.name).replace(/\\/g, "/").replace(/catalogue\.txt$/, "");
  S.msf.clear();
  for (const f of list) { const rel = (f.webkitRelativePath || f.name).replace(/\\/g, "/"); if (rel.startsWith(root)) S.msf.set(rel.slice(root.length), f); }
  let n = 0;
  const text = await cat.text();
  S.msfLayers = new Map(list.filter((f) => /(^|\/)layers\/aphelion_[^/]+\.png$/.test((f.webkitRelativePath || f.name).replace(/\\/g, "/"))).map((f) => [f.name, f]));
  const aph = !S.aph && aphFound(text, "msf");
  for (const line of text.split(/\r?\n/)) {
    const f = line.split("|");               // look|key|n|helmet|suffix|name
    if (f[0] !== "look" || !f[1] || /^(gc|pk)\d/.test(f[1])) continue; // the game's own come from the levels; a pack's
                                             // new look (pk) is edited from My looks, not painted on (its number is this install's)
    const cls = 6000 + +f[2];
    if (!S.msf.has(`mobys/moby_${cls}.glb`)) continue;
    S.looks.set(f[1], { key: f[1], name: f[5] || f[1], cls, src: "msf" }); n++;
  }
  lookOptions();
  status((n ? `${n} looks from Model Swap Framework added to the Look list.` : "No looks in that catalogue.") + (aph ? " The Aphelion's tab is open." : ""));
}
function setMode(m) {
  if (m === S.mode) return;
  stash(); S.cams[S.mode === "ship" || S.mode === "aph" ? S.mode : S.look] = S.cam; S.mode = m;
  document.body.classList.toggle("ratchet", m === "ratchet"); document.body.classList.toggle("aph", m === "aph");
  $("tab-ship").classList.toggle("on", m === "ship"); $("tab-ratchet").classList.toggle("on", m === "ratchet"); $("tab-aph").classList.toggle("on", m === "aph");
  if (m === "ship") {
    S.cam = S.cams.ship || S.cam; useSurface("ship"); layout(); surfaceUI();
  } else if (m === "aph") {
    S.aphShown = showAphelion().catch((e) => status(`Could not load the Aphelion: ${e.message}`));
  } else if (S.noLooks) {
    S.shown = []; draw(); status(S.noLooks);
  } else {
    if (!S.look && S.looks.size) S.look = S.looks.keys().next().value;
    if (S.look) showLook(S.look).catch((e) => status(`Could not load the look: ${e.message}`));
    else { S.shown = []; draw(); status("Ratchet's looks are not in these levels."); }
  }
}

// ---- the Aphelion --------------------------------------------------------------------------------
// Model Swap Framework's Aphelion, built by its Import Looks from the player's own Tools of Destruction. Her files are
// MSF's (imports/), and so are the layers of the paints MSF draws anew on her (assets/Import Looks/layers): the page,
// served from MSF's folder, reads them itself; in a browser on its own, from MSF's folder picked (Ratchet's Looks'
// button). Her tab stays greyed until the catalogue has her (ship|6|aphelion). A paint job of hers is three layers,
// one a texture she is painted on (APH_RES square, twice her pictures): what is painted over her own colours, in
// straight RGBA, as MSF's own layers are. Import Looks lays them over each player's own pictures, so a pack never
// carries hers.
const APH_PICS = [["t4bfe0", "Hull"], ["t4c100", "Wings and engines"], ["t4c160", "Cockpit"]];
const APH_RES = 1024;
S.aph = null; S.msfLayers = new Map();
async function ownFile(path) {               // a file of MSF's folder, beside the page's
  const r = await fetch(new URL(path, location.href));
  if (!r.ok) throw new Error(`${path.split("/").pop()} is not there`);
  return r.arrayBuffer();
}
async function aphFile(path) {               // a file of MSF's imports folder
  if (S.aph?.src === "msf") { const f = S.msf.get(path); if (!f) throw new Error(`${path.split("/").pop()} is not there`); return f.arrayBuffer(); }
  return ownFile("../../imports/" + path);
}
async function layerFile(tag, t) {           // a layer of a paint MSF draws anew on her
  const name = `aphelion_${tag}_${t}.png`;
  if (S.aph?.src === "msf") { const f = S.msfLayers.get(name); if (!f) throw new Error(`${name} is not there`); return f.arrayBuffer(); }
  return ownFile("../Import%20Looks/layers/" + name);
}
// Her lines of MSF's catalogue: her class in her Original Colors, and the paints Import Looks built from MSF's own
// layers (slayer|6|<paint>|<its layers' name>: only ever for the picture each was drawn for, whatever its name).
function aphFound(text, src) {
  const names = new Map(), red = []; let ship = false, cls = 0;
  for (const line of text.split(/\r?\n/)) {
    const f = line.split("|");
    if (f[0] === "ship" && f[2] === "aphelion") ship = true;
    else if (f[0] === "sclass" && f[1] === "6" && f[2] === "o") cls = +f[3];
    else if (f[0] === "slayer" && f[1] === "6" && f[2] && f[3]) red.push({ key: f[2], tag: f[3] });
    else if (f[0] === "paint" && f[1] && f[6]) names.set("m" + f[1], f[6]);
  }
  if (!ship || !cls) return false;
  for (const r of red) { const v = /^g(\d+)$/.exec(r.key); r.name = v ? (+v[1] === 17 ? "Showroom Silver" : GAME_PAINTS[+v[1]]) : names.get(r.key) || r.tag; }
  S.aph = { cls, src, redrawn: red, models: {}, baseKey: "o", ready: false };
  $("tab-aph").disabled = false; $("tab-aph").title = "";
  return true;
}
function aphBaseOptions() {
  const sel = $("aphbase"); sel.innerHTML = "";
  const opt = (to, v, t) => { const o = document.createElement("option"); o.value = v; o.textContent = t; to.append(o); };
  opt(sel, "o", "Original Colors");
  const msf = document.createElement("optgroup"); msf.label = "Drawn anew by Model Swap Framework";
  for (const c of S.aph?.redrawn || []) opt(msf, "l:" + c.key, c.name);
  const mine = document.createElement("optgroup"); mine.label = "My Aphelion paint jobs";
  for (const i of S.library) if (i.kind === "aph") opt(mine, "j:" + i.id, i.name);
  for (const g of [msf, mine]) if (g.children.length) sel.append(g);
  sel.value = S.aph && [...sel.options].some((o) => o.value === S.aph.baseKey) ? S.aph.baseKey : "o";
}
// mode 0: a surface's layer as a pack carries it (the strokes and images over the layer under them, straight RGBA);
// mode 1: her colours with a layer over them, the base the strokes are painted on.
const layerProg = program("in vec3 aP; out vec2 vT; void main(){ vT=aP.xy*0.5+0.5; gl_Position=vec4(aP.xy,0.0,1.0); }",
`in vec2 vT; uniform sampler2D uUnder, uPaint, uDecal, uBase; uniform int uMode; out vec4 o;
  void main(){ vec4 u=texture(uUnder,vT);
    if(uMode==1){ vec4 b=texture(uBase,vT); o=vec4(mix(b.rgb,u.rgb,u.a),b.a); return; }
    vec4 d=texture(uDecal,vT), p=texture(uPaint,vT), c=vec4(u.rgb*u.a,u.a);
    c=d+c*(1.0-d.a); c=p+c*(1.0-p.a); o=c.a>0.0?vec4(c.rgb/c.a,c.a):vec4(0.0); }`);
const clearTex = texture(1, 1, new Uint8Array(4));
function layerPass(mode, out, under, base) {
  target(out); gl.viewport(0, 0, APH_RES, APH_RES); gl.disable(gl.BLEND); gl.disable(gl.DEPTH_TEST);
  gl.useProgram(layerProg.p); gl.uniform1i(layerProg.u.uMode, mode);
  const bind = (unit, tex, name) => { gl.activeTexture(gl.TEXTURE0 + unit); gl.bindTexture(gl.TEXTURE_2D, tex); gl.uniform1i(layerProg.u[name], unit); };
  bind(0, under || clearTex, "uUnder"); bind(1, mode ? clearTex : S.layer, "uPaint"); bind(3, mode ? clearTex : S.decalTex, "uDecal"); bind(4, base || clearTex, "uBase");
  gl.bindVertexArray(quad); gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4); gl.bindVertexArray(null);
}
function aphLayerPixels(s) {                 // with s the surface in S
  const out = texture(APH_RES, APH_RES); layerPass(0, out, s.under, null);
  const px = new Uint8Array(APH_RES * APH_RES * 4); gl.readPixels(0, 0, APH_RES, APH_RES, gl.RGBA, gl.UNSIGNED_BYTE, px);
  gl.bindFramebuffer(gl.FRAMEBUFFER, null); gl.deleteTexture(out); return px;
}
function aphShown(s) {                       // her colours with the layer under the strokes, painted on
  if (s.base && s.base !== s.own) gl.deleteTexture(s.base.tex);
  if (!s.under) { s.base = s.orig = s.own; return; }
  const out = texture(APH_RES, APH_RES); layerPass(1, out, s.under, s.own.tex); gl.bindFramebuffer(gl.FRAMEBUFFER, null);
  s.base = s.orig = { tex: out, w: APH_RES, h: APH_RES };
}
const aphPNG = (item, n) => loadPNG({ id: `${item.id}-t${n}`, parts: item.layers[n].parts });
// Texture coordinates can run past 0 to 1: the game wraps them (the Aphelion's two halves share texels; many of
// Ratchet's looks, the game's own among them, sit a whole texture or more over). The brush, the images and the
// selections draw into a texture by its coordinates, so each triangle is moved back into 0 to 1 by whole textures, a
// vertex copied where triangles in different wraps share it; one still past an edge is drawn once more from the other
// side, onto the texels it wraps onto. It looks the same.
function unwrapped(p) {
  const uv = [], P = [], N = [], idx = [], at = new Map();
  const vertex = (v, cu, cv) => {
    const key = `${v},${cu},${cv}`;
    if (!at.has(key)) { at.set(key, uv.length / 2); uv.push(p.uv[v * 2] - cu, p.uv[v * 2 + 1] - cv); P.push(p.P[v * 3], p.P[v * 3 + 1], p.P[v * 3 + 2]); N.push(p.N[v * 3], p.N[v * 3 + 1], p.N[v * 3 + 2]); }
    return at.get(key);
  };
  for (let i = 0; i < p.idx.length; i += 3) {
    const t = [p.idx[i], p.idx[i + 1], p.idx[i + 2]], us = t.map((v) => p.uv[v * 2]), vs = t.map((v) => p.uv[v * 2 + 1]);
    const cu = Math.floor((us[0] + us[1] + us[2]) / 3), cv = Math.floor((vs[0] + vs[1] + vs[2]) / 3);
    const du = [0, ...(Math.min(...us) < cu ? [-1] : []), ...(Math.max(...us) > cu + 1 ? [1] : [])];
    const dv = [0, ...(Math.min(...vs) < cv ? [-1] : []), ...(Math.max(...vs) > cv + 1 ? [1] : [])];
    for (const a of du) for (const b of dv) for (const v of t) idx.push(vertex(v, cu + a, cv + b));
  }
  return { ...p, P: new Float32Array(P), N: new Float32Array(N), uv: new Float32Array(uv), idx: new Uint32Array(idx) };
}
// The paint under her strokes: "o" her Original Colors, "l:<key>" a paint MSF draws anew, "j:<id>" a paint job of hers.
async function aphBase(key) {
  const a = S.aph, red = key.startsWith("l:") && a.redrawn.find((c) => c.key === key.slice(2));
  const job = key.startsWith("j:") && S.library.find((i) => i.kind === "aph" && i.id === key.slice(2));
  if (key !== "o" && !red && !job) key = "o";
  status("Loading the paint under her…");
  for (const [t] of APH_PICS) {
    const s = S.surfs.get(`aph|${t}`);
    s.own ||= await imageTexture(await aphFile(`textures/ship_aphelion_o_${t}.png`));
    let under = null;
    if (red) under = (await imageTexture(await layerFile(red.tag, t))).tex;
    else if (job) { const n = job.layers.findIndex((l) => l.file === t); if (n >= 0) under = (await imageTexture(await aphPNG(job, n))).tex; }
    if (s.under) gl.deleteTexture(s.under);
    s.under = under; aphShown(s);
  }
  a.baseKey = key; $("aphbase").value = key; draw();
  status(key === "o" ? "Painting over her Original Colors." : `Painting over ${red ? red.name : job.name}.`);
}
async function showAphelion() {
  const a = S.aph; if (!a) return;
  status("Loading the Aphelion…");
  if (!S.surfs.has(`aph|${APH_PICS[0][0]}`)) for (const [t, label] of APH_PICS) newSurface(`aph|${t}`, label, null, APH_RES);
  if (!a.ready) { aphBaseOptions(); await aphBase(a.baseKey); a.ready = true; }
  const open = $("aphopen").checked, which = open ? "open" : "shut";
  let model = a.models[which];
  if (!model) {
    let buf;
    try { buf = await aphFile(`mobys/moby_${a.cls}${open ? "_open" : ""}.glb`); }
    catch (e) { if (!open) throw e; $("aphopen").checked = false; $("aphopen").disabled = true; return showAphelion(); }
    const uri = glbParts(buf)[0].buffers?.[0]?.uri;          // her models share one buffer file, beside them
    if (uri && !a.bin) a.bin = new Uint8Array(await aphFile(`mobys/${uri.split("/").pop()}`));
    model = loadGLB(buf, "aphelion", a.bin); model.prims = model.prims.map(unwrapped);
    for (const p of model.prims) {
      const m = /^ship_aphelion_[^_]+_(t4bfe0|t4c100|t4c160)\.png$/.exec(p.image || "");
      p.surf = m ? `aph|${m[1]}` : null; p.glass = /^ship_aphelion_[^_]+_t4c220\.png$/.test(p.image || "");
      if (!p.surf && p.image && !S.other.has(p.image)) {
        try { S.other.set(p.image, await imageTexture(await aphFile(`textures/${p.image}`))); } catch { /* grey */ }
      }
    }
    model.cls = "aphelion"; a.models[which] = model;
  }
  if (S.mode !== "aph") return;
  for (const inst of S.shown) for (const b of inst.bufs) { gl.deleteVertexArray(b.vao); gl.deleteVertexArray(b.lvao); }
  S.shown = [placed(model, [0, 0, 0], false)]; bounds();
  if (!S.cams.aph) { S.cam = { ...S.cam, target: [0, 0, 0] }; homeView(); } else { S.cam = S.cams.aph; draw(); }
  S.cams.aph = S.cam;
  if (!S.cur.startsWith("aph|")) useSurface(`aph|${APH_PICS[0][0]}`); else surfaceUI();
  status("Left click to paint, right click to orbit, middle click and drag to move camera, scroll or pinch to zoom.");
}

// ---- imported images ---------------------------------------------------------------------------
// A Star Explorer texture (square, its panel lines where the game's paints have theirs) becomes a
// base texture, mapped as the game maps it. Any other picture becomes an image projected onto the
// ship from the view: moved by dragging it on the ship, sized, turned, faded, hue turned, copied.
const SHAPE = 64;
function shape(rgba, w, h) {       // the picture's edges at SHAPE x SHAPE, mean 0, deviation 1
  const g = new Float32Array(SHAPE * SHAPE);
  for (let y = 0; y < SHAPE; y++) for (let x = 0; x < SHAPE; x++) {
    let sum = 0, n = 0;
    for (let yy = Math.floor(y * h / SHAPE); yy < Math.max(Math.floor((y + 1) * h / SHAPE), Math.floor(y * h / SHAPE) + 1); yy++)
      for (let xx = Math.floor(x * w / SHAPE); xx < Math.max(Math.floor((x + 1) * w / SHAPE), Math.floor(x * w / SHAPE) + 1); xx++) {
        const i = (yy * w + xx) * 4; sum += 0.299 * rgba[i] + 0.587 * rgba[i + 1] + 0.114 * rgba[i + 2]; n++; }
    g[y * SHAPE + x] = sum / n;
  }
  const m = new Float32Array((SHAPE - 1) * (SHAPE - 1));
  for (let y = 0; y < SHAPE - 1; y++) for (let x = 0; x < SHAPE - 1; x++)
    m[y * (SHAPE - 1) + x] = Math.abs(g[y * SHAPE + x + 1] - g[y * SHAPE + x]) + Math.abs(g[(y + 1) * SHAPE + x] - g[y * SHAPE + x]);
  let mean = 0; for (const v of m) mean += v; mean /= m.length;
  let dev = 0; for (const v of m) dev += (v - mean) ** 2; dev = Math.sqrt(dev / m.length) || 1;
  return m.map((v) => (v - mean) / dev);
}
let gameShapes = null;
function isShipTexture(rgba, w, h) {
  if (w !== h) return false;
  gameShapes ||= [...S.bases].filter(([k]) => k[0] === "g").map(([, b]) => shape(readTex(b.tex, b.w, b.h), b.w, b.h));
  const mine = shape(rgba, w, h);
  let best = 0;
  for (const g of gameShapes) { let c = 0; for (let i = 0; i < g.length; i++) c += g[i] * mine[i]; best = Math.max(best, c / g.length); }
  return best > 0.25;
}
async function importImage(bytes, name) {
  let t;
  try { t = await imageTexture(bytes); } catch { status(`${name} is not a picture this device can read.`); return; }
  const rgba = readTex(t.tex, t.w, t.h);
  if (S.mode === "ship" && isShipTexture(rgba, t.w, t.h)) {
    const key = "i" + Date.now().toString(36);
    S.bases.set(key, { label: name, ...t }); S.baseKey = key; baseOptions(); draw();
    status(`${name} is a Star Explorer texture: it is now the Base Texture.`);
    return;
  }
  // Square on the ship where the view points, facing the view, a third of the ship across.
  const hit = pick(canvas.width / 2, canvas.height / 2);
  const { eye } = camera(), at = hit ? hit.point : S.cam.target;
  const diag = S.bounds ? Math.hypot(...sub(S.bounds[1], S.bounds[0])) : 1;
  addDecal({ name, img: t.tex, w: t.w, h: t.h, center: at, dir: norm(sub(at, eye)), size: diag * 0.3, turn: 0, opacity: 1, hue: 0, skip: new Set() });
  status(`${name} is projected onto ${S.mode === "ship" ? "the ship" : S.mode === "aph" ? "the Aphelion" : "Ratchet"}: choose Move image and drag it where you want it.`);
}
function addDecal(d) { d.tex = null; S.decals.push(d); S.active = d; decalList(); bakeDecals(d); setTool("move"); }
function frameOf(d) {             // the projector's axes: right and up across the picture, dir into it
  const up0 = Math.abs(d.dir[2]) > 0.95 ? [1, 0, 0] : [0, 0, 1];
  const r0 = norm(cross(d.dir, up0)), u0 = cross(r0, d.dir), c = Math.cos(d.turn), s2 = Math.sin(d.turn);
  return { r: add(scale(r0, c), scale(u0, s2)), u: add(scale(u0, c), scale(r0, -s2)) };
}
let projDepth = null, projFbo = null;
const PROJ = 1024;
// Each image is projected into its own layer when it is placed or changed, onto the parts shown
// then; showing or hiding parts later leaves it as it is. The decal layer is them all, in order.
function bakeDecal(d) {
  if (!d.tex || d.res !== S.res) { if (d.tex) gl.deleteTexture(d.tex); d.tex = texture(S.res, S.res); d.res = S.res; }
  target(d.tex); gl.viewport(0, 0, S.res, S.res); gl.clearColor(0, 0, 0, 0); gl.clear(gl.COLOR_BUFFER_BIT);
  gl.bindFramebuffer(gl.FRAMEBUFFER, null);
  if (!S.bounds) return;
  if (!projDepth) {
    projDepth = gl.createTexture(); gl.bindTexture(gl.TEXTURE_2D, projDepth);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.DEPTH_COMPONENT24, PROJ, PROJ, 0, gl.DEPTH_COMPONENT, gl.UNSIGNED_INT, null);
    for (const [k, v] of [[gl.TEXTURE_MIN_FILTER, gl.NEAREST], [gl.TEXTURE_MAG_FILTER, gl.NEAREST], [gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE], [gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE]]) gl.texParameteri(gl.TEXTURE_2D, k, v);
    projFbo = gl.createFramebuffer(); gl.bindFramebuffer(gl.FRAMEBUFFER, projFbo);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, texture(PROJ, PROJ), 0);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.TEXTURE_2D, projDepth, 0);
  }
  const reach = Math.hypot(...sub(S.bounds[1], S.bounds[0]));
  {
    const { r, u } = frameOf(d), half = [d.size / 2, d.size / 2 * d.h / d.w];
    // Orthographic from behind the picture along its direction: its depth map, of every part shown.
    const eye = sub(d.center, scale(d.dir, reach)), view = M.look(eye, d.center, u);
    const near = 0, far = reach * 2, ortho = [1 / half[0], 0, 0, 0, 0, 1 / half[1], 0, 0, 0, 0, -2 / (far - near), 0, 0, 0, -(far + near) / (far - near), 1];
    const pvp = M.mul(ortho, view);
    gl.bindFramebuffer(gl.FRAMEBUFFER, projFbo); gl.viewport(0, 0, PROJ, PROJ);
    gl.clearDepth(1); gl.clear(gl.DEPTH_BUFFER_BIT | gl.COLOR_BUFFER_BIT); gl.enable(gl.DEPTH_TEST); gl.disable(gl.BLEND);
    gl.useProgram(depthProg.p); gl.uniformMatrix4fv(depthProg.u.uVP, false, pvp);
    for (const inst of S.shown) inst.bufs.forEach((b, k) => { if (inst.prims[k].glass) return; gl.bindVertexArray(b.vao); gl.drawElements(gl.TRIANGLES, b.n, gl.UNSIGNED_INT, 0); });
    // The picture into the decal layer, each texel once (the stencil), the triangles' edges too.
    target(d.tex); gl.viewport(0, 0, S.res, S.res);
    if (stencilRes !== S.res) {
      stencil ||= gl.createRenderbuffer(); gl.bindRenderbuffer(gl.RENDERBUFFER, stencil);
      gl.renderbufferStorage(gl.RENDERBUFFER, gl.DEPTH24_STENCIL8, S.res, S.res); stencilRes = S.res;
    }
    gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.DEPTH_STENCIL_ATTACHMENT, gl.RENDERBUFFER, stencil);
    gl.clearStencil(0); gl.clear(gl.STENCIL_BUFFER_BIT);
    gl.disable(gl.DEPTH_TEST); gl.enable(gl.BLEND); gl.blendFuncSeparate(gl.ONE, gl.ONE_MINUS_SRC_ALPHA, gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
    gl.enable(gl.STENCIL_TEST); gl.stencilFunc(gl.NOTEQUAL, 1, 0xff); gl.stencilOp(gl.KEEP, gl.KEEP, gl.REPLACE);
    gl.useProgram(decalProg.p); const U = decalProg.u;
    gl.uniform3fv(U.uC, d.center); gl.uniform3fv(U.uR, r); gl.uniform3fv(U.uU, u); gl.uniform3fv(U.uD, d.dir);
    gl.uniform2fv(U.uHalf, half); gl.uniform1f(U.uOpacity, d.opacity); gl.uniform1f(U.uHue, d.hue);
    gl.uniformMatrix4fv(U.uPVP, false, pvp);
    gl.activeTexture(gl.TEXTURE4); gl.bindTexture(gl.TEXTURE_2D, d.img); gl.uniform1i(U.uImg, 4);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
    gl.activeTexture(gl.TEXTURE5); gl.bindTexture(gl.TEXTURE_2D, projDepth); gl.uniform1i(U.uDepth, 5);
    gl.activeTexture(gl.TEXTURE6); gl.bindTexture(gl.TEXTURE_2D, S.marks); gl.uniform1i(U.uMarks, 6); gl.uniform1f(U.uRes, S.res);
    for (const lines of [false, true]) for (const inst of S.shown) {
      if (d.skip.has(inst.cls)) continue;
      inst.prims.forEach((p, k) => {
        if (p.surf !== S.cur) return;
        const b = inst.bufs[k];
        if (lines) { gl.bindVertexArray(b.lvao); gl.drawElements(gl.LINES, b.ln, gl.UNSIGNED_INT, 0); }
        else { gl.bindVertexArray(b.vao); gl.drawElements(gl.TRIANGLES, b.n, gl.UNSIGNED_INT, 0); }
      });
    }
    gl.disable(gl.STENCIL_TEST); gl.disable(gl.BLEND);
    gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.DEPTH_STENCIL_ATTACHMENT, gl.RENDERBUFFER, null);
  }
  gl.bindVertexArray(null); gl.bindFramebuffer(gl.FRAMEBUFFER, null);
}
function composeDecals() {
  target(S.decalTex); gl.viewport(0, 0, S.res, S.res); gl.clearColor(0, 0, 0, 0); gl.clear(gl.COLOR_BUFFER_BIT);
  gl.disable(gl.DEPTH_TEST); gl.enable(gl.BLEND); gl.blendFuncSeparate(gl.ONE, gl.ONE_MINUS_SRC_ALPHA, gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
  gl.useProgram(quadProg.p); gl.uniform1i(quadProg.u.uMode, 1); gl.uniform1i(quadProg.u.uPaint, 1);
  gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, grey); gl.uniform1i(quadProg.u.uBase, 0);
  gl.activeTexture(gl.TEXTURE3); gl.bindTexture(gl.TEXTURE_2D, grey); gl.uniform1i(quadProg.u.uDecal, 3);
  gl.bindVertexArray(quad);
  for (const d of S.decals) { if (!d.tex) continue; gl.activeTexture(gl.TEXTURE1); gl.bindTexture(gl.TEXTURE_2D, d.tex); gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4); }
  gl.bindVertexArray(null); gl.disable(gl.BLEND); gl.bindFramebuffer(gl.FRAMEBUFFER, null); draw();
}
// d: the one image changed (projected again); none: all of them (a new resolution).
function bakeDecals(d) {
  for (const x of d ? [d] : S.decals) bakeDecal(x);
  composeDecals();
}
let bakeQueued = false;
function rebake() { if (!bakeQueued) { bakeQueued = true; requestAnimationFrame(() => { bakeQueued = false; if (S.active) bakeDecals(S.active); }); } }
// The list of imported images and the chosen one's controls.
function decalList() {
  const box = $("decals"); box.innerHTML = "";
  $("decalctl").hidden = !S.active; $("t-move").hidden = !S.decals.length;
  S.decals.forEach((d) => {
    const row = document.createElement("div"); row.className = "item";
    const nm = document.createElement("span"); nm.className = "nm"; nm.textContent = d.name;
    const pickBtn = document.createElement("button"); pickBtn.textContent = d === S.active ? "Chosen" : "Choose";
    pickBtn.className = d === S.active ? "on" : ""; pickBtn.onclick = () => { S.active = d; decalList(); setTool("move"); };
    const dup = document.createElement("button"); dup.textContent = "Duplicate";
    dup.onclick = () => addDecal({ ...d, tex: null, name: d.name + " copy", center: add(d.center, scale(frameOf(d).r, d.size * 0.25)), skip: new Set(d.skip) });
    const del = document.createElement("button"); del.textContent = "✕"; del.title = "Remove";
    del.onclick = () => { S.decals = S.decals.filter((x) => x !== d); if (S.active === d) S.active = S.decals.at(-1) || null;
      if (!S.decals.some((x) => x.img === d.img)) gl.deleteTexture(d.img); if (d.tex) gl.deleteTexture(d.tex);
      decalList(); composeDecals(); if (!S.decals.length && S.tool === "move") setTool("paint"); };
    row.append(nm, pickBtn, dup, del); box.append(row);
  });
  const d = S.active; if (!d) return;
  const diag = S.bounds ? Math.hypot(...sub(S.bounds[1], S.bounds[0])) : 1;
  $("d-size").value = Math.round(100 * Math.sqrt(d.size / (diag * 1.5)));
  $("d-turn").value = Math.round(d.turn * 180 / Math.PI); $("d-opacity").value = Math.round(d.opacity * 100);
  $("d-hue").value = Math.round(d.hue * 180 / Math.PI);
}
function decalInput() {
  const d = S.active; if (!d) return;
  const diag = S.bounds ? Math.hypot(...sub(S.bounds[1], S.bounds[0])) : 1;
  d.size = diag * 1.5 * (+$("d-size").value / 100) ** 2;
  d.turn = +$("d-turn").value * Math.PI / 180; d.opacity = +$("d-opacity").value / 100; d.hue = +$("d-hue").value * Math.PI / 180;
  rebake();
}
// Moving the chosen image: it lands where the pointer is on the ship, facing the view.
function moveDecal(x, y) {
  const d = S.active, hit = pick(x, y); if (!d || !hit) return;
  d.center = hit.point; d.dir = norm(sub(hit.point, camera().eye)); rebake();
}
// The system's file picker (the launcher's own open call takes .json only): it opens in the
// launcher's page on Windows, Linux, macOS and Android alike.
function chooseImage() { $("imgin").click(); }

// ---- colour select ------------------------------------------------------------------------------
// Click a colour on the ship: every texel of the paint job near it (OKLab: hue and saturation,
// lightness counting little for a coloured pick and much for a grey one) is selected, softly at the
// edge of the range. The selection can be turned to another colour, keeping its shading, or locked
// so the brush, Fill all and imported images leave it alone.
const toLin = (v) => (v <= 0.04045 ? v / 12.92 : ((v + 0.055) / 1.055) ** 2.4);
const toSrgb = (v) => (v <= 0.0031308 ? 12.92 * v : 1.055 * v ** (1 / 2.4) - 0.055);
function oklch(r, g, b) {
  r = toLin(r / 255); g = toLin(g / 255); b = toLin(b / 255);
  const l = Math.cbrt(0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b), m = Math.cbrt(0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b),
    s2 = Math.cbrt(0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b);
  const L = 0.2104542553 * l + 0.793617785 * m - 0.0040720468 * s2, A = 1.9779984951 * l - 2.428592205 * m + 0.4505937099 * s2,
    B = 0.0259040371 * l + 0.7827717662 * m - 0.808675766 * s2;
  return [L, Math.hypot(A, B), Math.atan2(B, A)];
}
function srgbOf(L, C, h) {
  const A = C * Math.cos(h), B = C * Math.sin(h);
  const l = (L + 0.3963377774 * A + 0.2158037573 * B) ** 3, m = (L - 0.1055613458 * A - 0.0638541728 * B) ** 3, s2 = (L - 0.0894841775 * A - 1.291485548 * B) ** 3;
  return [4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s2, -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s2, -0.0041960863 * l - 0.7034186147 * m + 1.707614701 * s2]
    .map((v) => Math.round(255 * Math.min(1, Math.max(0, toSrgb(Math.max(0, v))))));
}
// A selection: the paint job as it was when picked (and the strokes then), each texel's L/C/h.
function snapshot(sel) {
  sel.px = composite(); sel.strokes = readTex(S.layer, S.res, S.res); sel.res = S.res;
  const n = S.res * S.res; sel.lch = new Float32Array(n * 3);
  for (let i = 0; i < n; i++) sel.lch.set(oklch(sel.px[i * 4], sel.px[i * 4 + 1], sel.px[i * 4 + 2]), i * 3);
  sel.fresh = true;
}
function selectAt(uv) {
  const sel = { seed: null, changed: false };
  snapshot(sel);
  const x = Math.min(S.res - 1, Math.floor((uv[0] - Math.floor(uv[0])) * S.res)), y = Math.min(S.res - 1, Math.floor((uv[1] - Math.floor(uv[1])) * S.res));
  const i = y * S.res + x; sel.seed = [...sel.lch.subarray(i * 3, i * 3 + 3)];
  sel.rgb = [sel.px[i * 4], sel.px[i * 4 + 1], sel.px[i * 4 + 2]];
  S.sel = sel; selMask(); selUI();
  $("newcolour").value = "#" + sel.rgb.map((v) => v.toString(16).padStart(2, "0")).join("");
}
// The selection: for a coloured pick, every texel whose hue is within Range of it (0-90 degrees),
// however light, dark or faint (a texel with little colour is shifted only by what it has, so the
// edges fade); for a grey or silver pick, the texels of little colour within Range of its lightness.
const smooth = (e0, e1, x) => { const t = Math.min(1, Math.max(0, (x - e0) / (e1 - e0))); return t * t * (3 - 2 * t); };
function selMask() {
  const sel = S.sel; if (!sel) return;
  const [L0, C0, h0] = sel.seed, r = Math.max(1, +$("range").value) / 100, n = sel.res * sel.res, m = (sel.mask = new Float32Array(n));
  sel.grey = C0 < 0.03;
  const th = r * Math.PI / 2, tl = r * 0.5;
  for (let i = 0; i < n; i++) {
    const L = sel.lch[i * 3], C = sel.lch[i * 3 + 1], h = sel.lch[i * 3 + 2];
    if (sel.grey) m[i] = (1 - smooth(tl * 0.6, tl, Math.abs(L - L0))) * (1 - smooth(0.03, 0.08, C));
    else m[i] = (1 - smooth(th * 0.7, th, Math.abs(Math.atan2(Math.sin(h - h0), Math.cos(h - h0))))) * smooth(0.004, 0.02, C);
  }
  marks();
  if (sel.changed) recolour();
}
// The selection (red) and the locks (green) as one texture, for the stripes, the brush and the rest.
function marks() {
  const n = S.res * S.res, px = new Uint8Array(n * 4), sel = S.sel && S.sel.res === S.res ? S.sel.mask : null;
  for (let i = 0; i < n; i++) { px[i * 4] = sel ? sel[i] * 255 : 0; px[i * 4 + 1] = S.lock ? S.lock[i] : 0; }
  gl.deleteTexture(S.marks); S.marks = texture(S.res, S.res, px, true); draw();
}
// The selection turned to the new colour: its lightness and saturation scaled as the new colour
// differs from the picked one, its hues turned by as much, so the shading stays. Written into the
// strokes over what they held then: strokes = old (1 - m) + new m.
function recolour() {
  const sel = S.sel; if (!sel) return;
  // Changed since (a stroke, an undo): the same pick and range over the paint job as it is now.
  if (!sel.fresh) { snapshot(sel); sel.changed = false; selMask(); }
  if (!sel.changed) { remember(); sel.fresh = true; sel.changed = true; }
  const hex = $("newcolour").value, [Lt, Ct, ht] = oklch(...[1, 3, 5].map((k) => parseInt(hex.substr(k, 2), 16)));
  const [L0, C0, h0] = sel.seed, n = sel.res * sel.res, out = new Uint8Array(sel.strokes);
  for (let i = 0; i < n; i++) {
    const m = sel.mask[i]; if (!m) continue;
    const L = sel.lch[i * 3], C = sel.lch[i * 3 + 1], h = sel.lch[i * 3 + 2];
    let L2, C2, h2;
    if (sel.grey) { L2 = L0 > 0.05 ? L * Lt / L0 : L + (Lt - L0); C2 = Ct * Math.min(1.5, L / Math.max(L0, 0.05)); h2 = ht; }
    else {        // hue turned and colour scaled as the pick's; lightness as much as the texel has colour
      const w = Math.min(1, C / C0);
      L2 = L + w * ((L0 > 0.05 ? L * Lt / L0 : L + (Lt - L0)) - L); C2 = C * Ct / C0; h2 = h + (ht - h0);
    }
    const [r, g, b] = srgbOf(Math.min(1, Math.max(0, L2)), Math.max(0, C2), h2), k = 1 - m;
    out[i * 4] = sel.strokes[i * 4] * k + r * m; out[i * 4 + 1] = sel.strokes[i * 4 + 1] * k + g * m;
    out[i * 4 + 2] = sel.strokes[i * 4 + 2] * k + b * m; out[i * 4 + 3] = sel.strokes[i * 4 + 3] * k + 255 * m;
  }
  gl.bindTexture(gl.TEXTURE_2D, S.layer); gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, sel.res, sel.res, gl.RGBA, gl.UNSIGNED_BYTE, out);
  draw();
}
let recolourQueued = false;
function recolourSoon() { if (!recolourQueued) { recolourQueued = true; requestAnimationFrame(() => { recolourQueued = false; recolour(); }); } }
function selUI() {
  const on = !!S.sel;
  $("selctl").hidden = !on; $("unlock").disabled = !S.lock;
  if (on) $("selswatch").style.background = `rgb(${S.sel.rgb.join(",")})`;
}
function lockSelection() {
  if (!S.sel || S.sel.res !== S.res) return;
  const n = S.res * S.res; S.lock ||= new Uint8Array(n);
  for (let i = 0; i < n; i++) S.lock[i] = Math.max(S.lock[i], Math.round(S.sel.mask[i] * 255));
  S.sel = null; marks(); selUI(); status("Locked: the brush, Fill all and imported images leave that colour alone.");
}

// ---- my paint jobs and looks: saved in the mod's store -----------------------------------------
const PART_CHARS = 900000;              // under the store's 1 MB a value
async function loadLibrary() { S.library = (await host.get("index")) || []; libraryList(); }
async function storePNG(id, png) {
  const text = b64.to(png), parts = Math.ceil(text.length / PART_CHARS);
  for (let i = 0; i < parts; i++) await host.set(`p-${id}-${i}`, text.slice(i * PART_CHARS, (i + 1) * PART_CHARS));
  return parts;
}
async function loadPNG(item) {
  let text = ""; for (let i = 0; i < item.parts; i++) text += (await host.get(`p-${item.id}-${i}`)) || "";
  return b64.from(text);
}
// The paint's main colours: colour families (hue bins of the opaque, coloured texels; greys by lightness),
// each averaged, the most common first.
function mainColours(px, n = 5) {
  const bins = new Map();
  for (let i = 0; i < px.length; i += 16) {
    if (px[i + 3] < 128) continue;
    const r = px[i], g = px[i + 1], b = px[i + 2], mx = Math.max(r, g, b), mn = Math.min(r, g, b);
    let key;
    if (mx - mn < 24) key = "g" + (mx >> 6);
    else { const h = mx === r ? (g - b) / (mx - mn) : mx === g ? 2 + (b - r) / (mx - mn) : 4 + (r - g) / (mx - mn); key = "h" + Math.floor(((h + 6) % 6) * 2); }
    const s = bins.get(key) || [0, 0, 0, 0]; s[0] += r; s[1] += g; s[2] += b; s[3]++; bins.set(key, s);
  }
  return [...bins.values()].sort((a, b) => b[3] - a[3]).slice(0, n)
    .map((s) => "#" + s.slice(0, 3).map((v) => Math.round(v / s[3]).toString(16).padStart(2, "0")).join(""));
}
// The icon's colour is drawn as it is (the Ship Shack's own paints' icons show their table's colours).
const iconOfShown = (hex) => hex;
const shownOfIcon = (hex) => hexRGB(hex).map((v) => Math.round(v * 255));
S.icon = null;               // the icon colour chosen ("#rrggbb"), null: the first main colour
// The Ship Shack list's icon, as the game draws it: an oval in the colour, a light ring, the ship mark
// (40 x 37 texels, its rows 4-31 below, bit 39 the left).
const ICON_SHIP = ["0000000000", "00001c0000", "00001c0000", "00001c0000", "00001c0000", "00001c0000", "00003e0000",
  "00003e0000", "00003e0000", "00003e0000", "00003e0000", "00007f0000", "00007f0000", "0000f78000", "0000e38000",
  "0000c18000", "01c6c1b1c0", "01cffff9c0", "01dffffdc0", "01ffffffc0", "01ffffffc0", "00ffffff80", "007fffff00",
  "003e7f3e00", "001c7f1c00", "00003e0000", "00001c0000", "0000000000"];
const LIGHT = "#94d6d8";
function iconPreview() {
  const small = document.createElement("canvas"); small.width = 40; small.height = 37;
  const s = small.getContext("2d"), [r, g, b] = shownOfIcon(S.icon || "#808080");
  s.fillStyle = `rgb(${r},${g},${b})`; s.beginPath(); s.ellipse(20, 18.5, 18.6, 17.2, 0, 0, 7); s.fill();
  s.strokeStyle = LIGHT; s.lineWidth = 1.3; s.stroke();
  s.fillStyle = LIGHT;
  ICON_SHIP.forEach((row, y) => { const bits = BigInt("0x" + row); for (let x = 0; x < 40; x++) if ((bits >> BigInt(39 - x)) & 1n) s.fillRect(x, y + 4, 1, 1); });
  const c = $("iconprev").getContext("2d");
  c.clearRect(0, 0, 64, 59); c.imageSmoothingEnabled = true; c.drawImage(small, 0, 0, 64, 59);
}
// The five main colours of the paint job as it is now, to pick from.
// The colours of the paint job being saved: the Star Explorer's, or the Aphelion's hull.
const paintPixels = () => (S.mode === "aph" ? withSurface(`aph|${APH_PICS[0][0]}`, composite) : composite());
function iconSwatches() {
  const box = $("iconswatches"); box.innerHTML = "";
  const list = mainColours(paintPixels());
  if (!S.icon || S.iconAuto) { S.icon = list[0] || "#808080"; S.iconAuto = true; }
  for (const hex of list) {
    const b = document.createElement("button"); b.style.background = hex; b.title = hex;
    b.classList.toggle("on", hex === S.icon);
    b.onclick = (e) => { e.preventDefault(); S.icon = hex; S.iconAuto = false; $("iconcustom").value = hex; iconSwatches(); };
    box.append(b);
  }
  iconPreview();
}
const newId = () => Date.now().toString(36) + Math.floor(Math.random() * 1296).toString(36);
// A look's saved textures are stored as "<id>-t<n>".
const lookPNG = (item, n) => loadPNG({ id: `${item.id}-t${n}`, parts: item.textures[n].parts });
async function savePaint() {
  if (S.mode === "aph") return saveAphelion();
  const name = $("name").value.trim();
  if (!name) { status("Give the paint job a name first."); $("name").focus(); return; }
  const slot = $("slot").value === "new" ? +$("newslot").value : +$("slot").value;
  if (!(slot >= 0 && slot <= 255)) { status("A new paint slot is 18 to 255."); return; }
  const clamp = (v, hi) => Math.max(0, Math.min(hi, Math.round(+v) || 0));
  const price = slot >= 18 ? clamp($("price").value, 100) : 0, skill = slot >= 18 ? clamp($("skill").value, 29) : 0;
  const px = composite(), png = await encodePNG(S.res, S.res, px);
  const id = newId();
  try {
    const parts = await storePNG(id, png);
    const item = { id, name, slot, res: S.res, parts, price, skill, icon: S.iconAuto || !S.icon ? mainColours(px)[0] || "#808080" : S.icon, made: new Date().toISOString().slice(0, 10), pack: true };
    S.library.push(item); await host.set("index", S.library);
    S.bases.set(`m${id}`, { label: name, ...(await imageTexture(png)) });
    baseOptions(); libraryList();
    status(`Saved "${name}" (${S.res} × ${S.res}, ${(png.length / 1024).toFixed(0)} KB).`);
  } catch (e) { status(`Could not save: ${e.message}`); }
}
// An Aphelion paint job: its name, slot, price, skill points and icon as a Star Explorer one's, and her three layers.
async function saveAphelion() {
  const name = $("name").value.trim();
  if (!name) { status("Give the paint job a name first."); $("name").focus(); return; }
  if (!S.surfs.has(`aph|${APH_PICS[0][0]}`)) return;
  const slot = $("slot").value === "new" ? +$("newslot").value : +$("slot").value;
  if (!(slot >= 0 && slot <= 255)) { status("A new paint slot is 18 to 255."); return; }
  const clamp = (v, hi) => Math.max(0, Math.min(hi, Math.round(+v) || 0));
  const price = slot >= 18 ? clamp($("price").value, 100) : 0, skill = slot >= 18 ? clamp($("skill").value, 29) : 0;
  const icon = S.iconAuto || !S.icon ? mainColours(paintPixels())[0] || "#808080" : S.icon;
  const id = newId(), layers = [];
  status("Saving…");
  try {
    for (const [n, [t]] of APH_PICS.entries()) {
      const sf = S.surfs.get(`aph|${t}`), px = withSurface(sf.key, () => aphLayerPixels(sf));
      layers.push({ file: t, res: APH_RES, parts: await storePNG(`${id}-t${n}`, await encodePNG(APH_RES, APH_RES, px)) });
    }
    const item = { id, kind: "aph", name, slot, price, skill, icon, base: S.aph.baseKey, layers, made: new Date().toISOString().slice(0, 10), pack: true };
    S.library.push(item); await host.set("index", S.library); libraryList(); aphBaseOptions();
    status(`Saved "${name}" for the Aphelion.`);
  } catch (e) { status(`Could not save: ${e.message}`); }
}
// Back to a saved Aphelion paint job: it becomes the paint under her strokes, which start empty; its name, slot,
// price, skill points and icon return.
async function editAphelion(item) {
  if (!S.aph) { status(`"${item.name}" is for the Aphelion: build her with Model Swap Framework's Import Looks first.`); return; }
  if (S.mode !== "aph") $("tab-aph").click();
  await S.aphShown;
  if (!S.surfs.has(`aph|${APH_PICS[0][0]}`)) return;
  for (const [t] of APH_PICS) withSurface(`aph|${t}`, () => { remember(); fillLayer([0, 0, 0, 0]); S.decals = []; S.active = null; composeDecals(); });
  decalList(); undoButtons(); aphBaseOptions();
  await aphBase("j:" + item.id);
  S.icon = item.icon || null; S.iconAuto = !item.icon;
  $("name").value = item.name; setSlot(item.slot); $("price").value = item.price || 0; $("skill").value = item.skill || 0;
  status(`Editing "${item.name}".`);
}
// ---- a look as armor (MSF 2.13.34) -----------------------------------------------------------------
// Sold at every armor vendor from the one chosen on (Maktar's and Joba's: their arenas', from landing there), in that
// playthrough or later; it joins Armor Progression by its protection. A look in place of one of the armors takes that
// armor's place: its settings start as that armor's (Rebalanced Progression's). The Commando Suit is worn from the
// start and Deadlocked's armors keep their own unlocks: those can't be sold.
const ARMOR_VENDORS = { oozla: "Oozla's armor vendor", maktar: "Maktar Arena", dobbo: "Dobbo's armor vendor", joba: "Joba Arena",
  boldan: "Boldan's armor vendor", snivelak: "Snivelak's armor vendor", grelbin: "Grelbin's armor vendor" };
const ARMOR_OWN = { uya0: ["maktar", 0, 10, 15000], gc1: ["dobbo", 0, 20, 30000], uya1: ["joba", 0, 30, 55000],
  gc2: ["boldan", 0, 40, 80000], uya2: ["snivelak", 0, 50, 150000], gc3: ["maktar", 1, 60, 300000],
  uya3: ["joba", 1, 70, 500000], uya4: ["boldan", 2, 85, 1000000], gc4: ["grelbin", 2, 95, 5000000] };
const playName = (n) => (n ? `Challenge Mode ${n}` : "First playthrough");
S.armorEdited = false;
for (let n = 0; n <= 10; n++) { const o = document.createElement("option"); o.value = n; o.textContent = playName(n); $("armorplay").append(o); }
function armorFill(target) {               // the form's armor settings: the armor replaced's own, else a new one's
  const [vendor, play, pct, price] = ARMOR_OWN[target] || ["oozla", 0, 50, 100000];
  $("armorvendor").value = vendor; $("armorplay").value = play; $("armorpct").value = pct; $("armorprice").value = price;
}
function armorUI() {
  const target = $("replaces").value, never = target === "gc0" || /^dl\d/.test(target);
  $("lookarmor").disabled = never;
  if (never) $("lookarmor").checked = false;
  $("armorwarn").hidden = !never;
  $("armorwarn").textContent = target === "gc0" ? "The Commando Suit is worn from the start: it can't be sold as armor."
    : "Deadlocked's armors keep Deadlocked's own unlocks: they can't be sold as armor.";
  $("armorrows").hidden = !$("lookarmor").checked;
}
function armorForm() {                    // the armor settings typed, checked; null for none, a string for a fault
  if (!$("lookarmor").checked || $("lookarmor").disabled) return null;
  const pct = Number($("armorpct").value), price = Number($("armorprice").value);
  if (!Number.isInteger(pct) || pct < 1 || pct > 99) return "Protection is a whole number from 1 to 99.";
  if (!Number.isInteger(price) || price < 1 || price > 9999999) return "Price is a whole number of bolts from 1 to 9,999,999.";
  return { vendor: $("armorvendor").value, playthrough: Number($("armorplay").value), protection: pct, price,
    description: $("armorabout").value.replace(/\s+/g, " ").trim().slice(0, 300) };
}
const armorLine = (a) => `${a.protection}% armor, ${a.price.toLocaleString("en")} bolts, ${ARMOR_VENDORS[a.vendor]}${a.playthrough ? `, ${playName(a.playthrough)} on` : ""}`;
$("lookarmor").onchange = () => { if ($("lookarmor").checked && !S.armorEdited) armorFill($("replaces").value); armorUI(); };
for (const id of ["armorvendor", "armorplay", "armorpct", "armorprice"]) $(id).addEventListener("input", () => { S.armorEdited = true; });
$("replaces").addEventListener("change", () => { if (!S.armorEdited) armorFill($("replaces").value); armorUI(); });

// A look: its name, the look it replaces (or none: a new look) and the textures painted on, as the
// game draws them. A look renamed and not painted keeps the textures of the look it replaces.
async function saveLook() {
  const look = S.looks.get(S.look); if (!look) return;
  const name = $("lookname").value.trim();
  if (!name) { status("Give the look a name first."); $("lookname").focus(); return; }
  const replaces = $("replaces").value === "new" ? null : $("replaces").value;
  const armor = armorForm();
  if (typeof armor === "string") { status(armor); return; }
  const shots = [];
  for (const s of lookSurfaces(look.key)) {
    const px = withSurface(s.key, () => {
      const strokes = readTex(S.layer, S.res, S.res);
      let used = !!S.decals.length || !!s.temp;
      for (let i = 3; !used && i < strokes.length; i += 4) used = strokes[i] > 0;
      return used ? { res: S.res, px: composite() } : null;
    });
    if (px) shots.push({ file: s.label, ...px });
  }
  const id = newId(), textures = [];
  try {
    for (const [n, t] of shots.entries()) {
      const png = await encodePNG(t.res, t.res, t.px);
      textures.push({ file: t.file, res: t.res, parts: await storePNG(`${id}-t${n}`, png) });
    }
    const item = { id, kind: "look", name, base: look.key, baseName: look.name, replaces, textures, ...(armor ? { armor } : {}),
      made: new Date().toISOString().slice(0, 10), pack: true };
    S.library.push(item); await host.set("index", S.library); libraryList();
    status(`Saved "${name}" (${textures.length ? `${textures.length} painted texture${textures.length > 1 ? "s" : ""}` : "renamed only"}${armor ? `; ${armorLine(armor)}` : ""}).`);
  } catch (e) { status(`Could not save: ${e.message}`); }
}
function libraryList() {
  for (const [box, mine] of [[$("library"), (i) => i.kind !== "look"], [$("looklib"), (i) => i.kind === "look"]]) {
    box.innerHTML = "";
    const items = S.library.filter(mine);
    if (!items.length) { box.className = "note"; box.textContent = "None saved yet."; continue; }
    box.className = "lib";
    for (const item of items) {
      const look = item.kind === "look", aph = item.kind === "aph";
      const row = document.createElement("div"); row.className = "item";
      const tick = document.createElement("input"); tick.type = "checkbox"; tick.checked = item.pack !== false; tick.title = "In the pack";
      tick.onchange = async () => { item.pack = tick.checked; await host.set("index", S.library); };
      const sw = document.createElement("div"); sw.className = "sw"; if (aph) sw.style.backgroundColor = item.icon || "#808080";
      const nm = document.createElement("span"); nm.className = "nm";
      nm.textContent = look ? `${item.name} → ${item.replaces ? `replaces ${S.looks.get(item.replaces)?.name || item.replaces}` : "new look"}${item.armor ? `, ${item.armor.protection}% armor` : ""}`
        : `${aph ? "Aphelion: " : ""}${item.name} → ${item.slot < 18 ? `replaces ${item.slot}: ${GAME_PAINTS[item.slot]}` : `new, ${item.price || 0} raritanium${item.skill ? `, ${item.skill} skill points` : ""}`}`;
      nm.title = nm.textContent + (look ? ` (painted on ${item.baseName}${item.armor ? `; ${armorLine(item.armor)}` : ""})` : aph ? "" : ` (${item.res} × ${item.res})`);
      const edit = document.createElement("button"); edit.textContent = "Edit";
      edit.onclick = () => (look ? editLook(item) : aph ? editAphelion(item) : editPaint(item));
      const del = document.createElement("button"); del.textContent = "✕"; del.title = "Delete";
      del.onclick = async () => {
        if (!confirm(`Delete "${item.name}"?`)) return;
        if (look || aph) { for (const [n, t] of (look ? item.textures : item.layers).entries()) for (let i = 0; i < t.parts; i++) await host.set(`p-${item.id}-t${n}-${i}`, null); }
        else { for (let i = 0; i < item.parts; i++) await host.set(`p-${item.id}-${i}`, null); S.bases.delete(`m${item.id}`); baseOptions(); }
        S.library = S.library.filter((x) => x !== item); await host.set("index", S.library);
        libraryList(); if (aph && S.aph) aphBaseOptions(); draw();
      };
      row.append(tick, sw, nm, edit, del); box.append(row);
      const first = look ? (item.textures.length ? lookPNG(item, 0) : null) : aph ? aphPNG(item, 0) : loadPNG(item);
      first?.then((png) => { sw.style.backgroundImage = `url(${URL.createObjectURL(new Blob([png], { type: "image/png" }))})`; }).catch(() => {});
    }
  }
}
async function ensureBase(item) {
  if (item.kind === "look" || item.kind === "aph") return;
  if (!S.bases.has(`m${item.id}`)) S.bases.set(`m${item.id}`, { label: item.name, ...(await imageTexture(await loadPNG(item))) });
}
// Back to a saved paint job: it becomes the base, the strokes start empty, its name and slot return.
async function editPaint(item) {
  if (S.mode !== "ship") $("tab-ship").click();
  await ensureBase(item); baseOptions();
  remember(); S.baseKey = `m${item.id}`; $("base").value = S.baseKey;
  setRes(item.res); fillLayer([0, 0, 0, 0]);
  S.icon = item.icon || null; S.iconAuto = !item.icon;
  $("name").value = item.name; setSlot(item.slot); $("price").value = item.price || 0; $("skill").value = item.skill || 0;
  status(`Editing "${item.name}".`);
}
// Back to a saved look: the look it was painted on, its saved textures as the bases (the others the
// look's own), every texture's strokes and images empty, its name and what it replaces back.
async function editLook(item) {
  if (!S.looks.has(item.base)) { status(`Open Model Swap Framework's folder first: "${item.name}" is painted on ${item.baseName}.`); return; }
  if (S.mode !== "ratchet") $("tab-ratchet").click();
  await showLook(item.base);
  const saved = new Map(item.textures.map((t, n) => [t.file, n]));
  for (const s of lookSurfaces(item.base)) {
    s.base = s.orig; s.temp = false;
    if (saved.has(s.label)) { s.base = await imageTexture(await lookPNG(item, saved.get(s.label))); s.temp = true; }
    withSurface(s.key, () => { remember(); fillLayer([0, 0, 0, 0]); S.decals = []; S.active = null; composeDecals(); });
  }
  decalList(); undoButtons();
  $("lookname").value = item.name; $("replaces").value = item.replaces || "new";
  $("lookarmor").checked = !!item.armor; S.armorEdited = !!item.armor;
  if (item.armor) {
    $("armorvendor").value = item.armor.vendor; $("armorplay").value = item.armor.playthrough;
    $("armorpct").value = item.armor.protection; $("armorprice").value = item.armor.price; $("armorabout").value = item.armor.description || "";
  } else { armorFill($("replaces").value); $("armorabout").value = ""; }
  armorUI();
  status(`Editing "${item.name}".`); draw();
}

// ---- the pack ----------------------------------------------------------------------------------
// A .zip for Model Swap Framework's Import Looks: customs.json says what each file is for; the
// textures are PNGs as the game draws them. See the README's "The pack".
async function exportPack() {
  const picked = S.library.filter((i) => i.pack !== false);
  if (!picked.length) { status("Tick at least one of your paint jobs or looks."); return; }
  const paints = picked.filter((i) => !i.kind), looks = picked.filter((i) => i.kind === "look"), aphs = picked.filter((i) => i.kind === "aph");
  const slots = new Set(), targets = new Set(), aslots = new Set();
  for (const i of paints) { if (slots.has(i.slot)) { status(`Two ticked paint jobs go into slot ${i.slot}: untick one.`); return; } slots.add(i.slot); }
  for (const i of aphs) { if (aslots.has(i.slot)) { status(`Two ticked Aphelion paint jobs go into slot ${i.slot}: untick one.`); return; } aslots.add(i.slot); }
  for (const i of looks) if (i.replaces) { if (targets.has(i.replaces)) { status(`Two ticked looks replace ${S.looks.get(i.replaces)?.name || i.replaces}: untick one.`); return; } targets.add(i.replaces); }
  const packName = $("packname").value.trim() || "My customs";
  status("Making the pack…");
  const files = [], enc = new TextEncoder();
  const manifest = { slims_customs: 1, game: "rac2", name: packName, ship_paints: [], aphelion_paints: [], looks: [] };
  for (const item of paints.sort((a, b) => a.slot - b.slot)) {
    const file = `ship_paints/${item.slot}.png`;
    files.push([file, await loadPNG(item)]);
    manifest.ship_paints.push({ slot: item.slot, new: item.slot >= 18, ...(item.slot < 18 ? { replaces: GAME_PAINTS[item.slot] } : {}), name: item.name, size: item.res,
      ...(item.slot >= 18 ? { price: item.price || 0, skill_points: item.skill || 0 } : {}), icon: item.icon || "#808080", texture: file });
  }
  // The Aphelion's: her layers (see "the Aphelion" above), each in its slot's folder.
  for (const item of aphs.sort((a, b) => a.slot - b.slot)) {
    const layers = {};
    for (const [n, l] of item.layers.entries()) { const file = `aphelion_paints/${item.slot}/${l.file}.png`; files.push([file, await aphPNG(item, n)]); layers[l.file] = file; }
    manifest.aphelion_paints.push({ slot: item.slot, new: item.slot >= 18, ...(item.slot < 18 ? { replaces: GAME_PAINTS[item.slot] } : {}), name: item.name, size: APH_RES,
      ...(item.slot >= 18 ? { price: item.price || 0, skill_points: item.skill || 0 } : {}), icon: item.icon || "#808080", layers });
  }
  for (const [n, item] of looks.entries()) {
    const textures = {};
    for (const [k, t] of item.textures.entries()) { const file = `looks/${n + 1}/${t.file}`; files.push([file, await lookPNG(item, k)]); textures[t.file] = file; }
    manifest.looks.push({ name: item.name, base: item.base, base_name: item.baseName, replaces: item.replaces,
      ...(item.replaces ? { replaces_name: S.looks.get(item.replaces)?.name || item.replaces } : {}), textures,
      ...(item.armor ? { armor: { ...item.armor } } : {}) });
  }
  const lines = [...manifest.ship_paints.map((p) => `- Star Explorer: ${p.name}, ${p.new ? `new paint slot ${p.slot}` : `replaces paint ${p.slot}, ${p.replaces}`}`),
    ...manifest.aphelion_paints.map((p) => `- Aphelion: ${p.name}, ${slots.has(p.slot) ? `paint slot ${p.slot} on the Aphelion (with this pack's Star Explorer paint job there)`
      : p.new ? `new paint slot ${p.slot}, the Aphelion's only` : `replaces the Aphelion's ${p.replaces}`}`),
    ...manifest.looks.map((l) => `- Ratchet: ${l.name}, ${l.replaces ? `replaces ${l.replaces_name}` : "a new look"} (painted on ${l.base_name})${l.armor ? `: ${armorLine(l.armor)}` : ""}`)];
  const readme = [packName, "", "Made with Slim's Customs.", "", ...lines, "",
    "To use it: run Model Swap Framework's Import Looks and give it the folder this .zip is in.", ""].join("\r\n");
  const zip = makeZip([["customs.json", enc.encode(JSON.stringify(manifest, null, 1))], ["README.txt", enc.encode(readme)], ...files]);
  try {
    const saved = await host.save(packName.replace(/[^A-Za-z0-9 _.-]+/g, "").trim() || "customs", zip);
    status(saved ? `Saved ${saved} (${(zip.length / 1048576).toFixed(1)} MB). Give Import Looks the folder it is in.` : "Not saved.");
  } catch (e) { status(`Could not save the pack: ${e.message}`); }
}

// ---- controls ----------------------------------------------------------------------------------
function setTool(t) { S.tool = t; for (const k of ["paint", "erase", "pick", "move", "select"]) $("t-" + k).classList.toggle("on", k === t); cursor(); draw(); }
function setRes(r) {
  r = +r; if (r === S.res) return;
  const old = S.layer; S.layer = newLayer(r, old); S.res = r; $("res").value = String(r); gl.deleteTexture(old);
  gl.deleteTexture(S.decalTex); S.decalTex = texture(r, r);
  if (S.lock) { const old = S.lock, from = Math.round(Math.sqrt(old.length)); S.lock = new Uint8Array(r * r);
    for (let y = 0; y < r; y++) for (let x = 0; x < r; x++) S.lock[y * r + x] = old[Math.floor(y * from / r) * from + Math.floor(x * from / r)]; }
  S.sel = null; selUI(); marks(); bakeDecals(); draw();
}
function setSlot(n) {
  if (n < 18) $("slot").value = String(n); else { $("slot").value = "new"; $("newslot").value = n; }
  slotChanged();
}
function slotChanged() {
  const isNew = $("slot").value === "new"; $("newslotrow").hidden = !isNew; $("pricerows").hidden = !isNew;
  if (isNew) iconSwatches();
  const w = $("slotwarn");
  w.hidden = isNew || +$("slot").value !== 17;
  w.textContent = "Showroom Star Explorer uses paint 17: with it on, its Showroom Silver comes before a pack's.";
}
(() => {
  const sel = $("slot");
  GAME_PAINTS.forEach((n, i) => { const o = document.createElement("option"); o.value = String(i); o.textContent = `Replace ${i}: ${n}`; sel.append(o); });
  const o = document.createElement("option"); o.value = "new"; o.textContent = "A new paint slot (18 to 255)"; sel.append(o);
  sel.value = "new"; slotChanged();
})();
$("slot").onchange = slotChanged; $("newslot").oninput = slotChanged;
$("t-paint").onclick = () => setTool("paint"); $("t-erase").onclick = () => setTool("erase"); $("t-pick").onclick = () => setTool("pick");
$("colour").oninput = () => { $("hex").textContent = $("colour").value; }; $("hex").textContent = $("colour").value;
$("base").onchange = () => { S.baseKey = $("base").value; draw(); if (!$("pricerows").hidden) iconSwatches(); };
$("res").onchange = () => { remember(); setRes($("res").value); };
$("undo").onclick = () => restore(S.undo, S.redo); $("redo").onclick = () => restore(S.redo, S.undo);
// Fill all: the colour over everything but the locked colours.
$("fill").onclick = () => {
  remember(); const [r, g, b] = hexRGB($("colour").value);
  target(S.layer); gl.viewport(0, 0, S.res, S.res); gl.disable(gl.DEPTH_TEST); gl.enable(gl.BLEND);
  gl.blendFuncSeparate(gl.ONE, gl.ONE_MINUS_SRC_ALPHA, gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
  gl.useProgram(quadProg.p); gl.uniform1i(quadProg.u.uMode, 3); gl.uniform4fv(quadProg.u.uCol, [r, g, b, 1]);
  gl.activeTexture(gl.TEXTURE6); gl.bindTexture(gl.TEXTURE_2D, S.marks); gl.uniform1i(quadProg.u.uMarks, 6);
  for (const unit of [0, 1, 3]) { gl.activeTexture(gl.TEXTURE0 + unit); gl.bindTexture(gl.TEXTURE_2D, grey); }  // not the strokes it draws into
  gl.bindVertexArray(quad); gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4); gl.bindVertexArray(null);
  gl.disable(gl.BLEND); gl.bindFramebuffer(gl.FRAMEBUFFER, null); draw();
};
$("clear").onclick = () => { remember(); fillLayer([0, 0, 0, 0]); };
// Temp Save: the paint job so far becomes a base at the bottom of the list (this session only),
// and the strokes start again on it.
$("tempsave").onclick = async () => {
  if (S.mode === "aph") {                  // the texture so far goes under the next strokes
    const sf = S.surfs.get(S.cur); if (!sf || !S.cur.startsWith("aph|")) return;
    const px = aphLayerPixels(sf); if (sf.under) gl.deleteTexture(sf.under);
    sf.under = texture(APH_RES, APH_RES, px); aphShown(sf);
    remember(); fillLayer([0, 0, 0, 0]);
    for (const d of S.decals) { if (d.tex) gl.deleteTexture(d.tex); if (!S.decals.some((x) => x !== d && x.img === d.img)) gl.deleteTexture(d.img); }
    S.decals = []; S.active = null; decalList(); bakeDecals(); if (S.tool === "move") setTool("paint");
    status("Temp saved: this texture's progress is now under your next strokes.");
    return;
  }
  if (S.mode === "ratchet") {              // the texture so far becomes its base
    const s = S.surfs.get(S.cur); if (!s || S.cur === "ship") return;
    const px = composite(); s.base = { tex: texture(S.res, S.res, px), w: S.res, h: S.res }; s.temp = true;
    remember(); fillLayer([0, 0, 0, 0]);
    for (const d of S.decals) { if (d.tex) gl.deleteTexture(d.tex); if (!S.decals.some((x) => x !== d && x.img === d.img)) gl.deleteTexture(d.img); }
    S.decals = []; S.active = null; decalList(); bakeDecals(); if (S.tool === "move") setTool("paint");
    status("Temp saved: this texture's progress is now its base.");
    return;
  }
  const png = await encodePNG(S.res, S.res, composite()), key = "t" + Date.now().toString(36);
  const time = new Date().toLocaleTimeString([], { hour: "2-digit", minute: "2-digit", second: "2-digit" });
  S.bases.set(key, { label: `${$("name").value.trim() || "Untitled"} (${time})`, ...(await imageTexture(png)) });
  remember(); S.baseKey = key; baseOptions(); fillLayer([0, 0, 0, 0]);
  for (const img of new Set(S.decals.map((d) => d.img))) gl.deleteTexture(img);
  for (const d of S.decals) if (d.tex) gl.deleteTexture(d.tex);
  S.decals = []; S.active = null; decalList(); bakeDecals(); if (S.tool === "move") setTool("paint");
  status("Temp saved: it is at the bottom of the Base Texture list.");
};
$("save").onclick = savePaint; $("savelook").onclick = saveLook;
$("iconcustom").oninput = () => { S.icon = iconOfShown($("iconcustom").value); S.iconAuto = false; iconSwatches(); };
// The swatches follow the paint job as it is painted (each stroke's end).
canvas.addEventListener("pointerup", () => { if (!$("pricerows").hidden && S.mode !== "ratchet") setTimeout(iconSwatches, 0); });
$("tab-ship").onclick = () => setMode("ship"); $("tab-ratchet").onclick = () => setMode("ratchet");
$("tab-aph").onclick = () => { if (S.aph) setMode("aph"); };
$("aphbase").onchange = () => aphBase($("aphbase").value).catch((e) => status(`Could not load that paint: ${e.message}`));
$("aphopen").onchange = () => showAphelion().catch((e) => status(`Could not load the Aphelion: ${e.message}`));
$("aphsurf").onchange = () => useSurface($("aphsurf").value);
$("look").onchange = () => showLook($("look").value).catch((e) => status(`Could not load the look: ${e.message}`));
$("surface").onchange = () => useSurface($("surface").value);
$("openmsf").onclick = () => $("msfin").click();
$("msfin").onchange = (e) => { takeMSF([...e.target.files]).catch((x) => status(`Could not read it: ${x.message}`)); e.target.value = ""; };
$("t-move").onclick = () => setTool("move");
$("t-select").onclick = () => setTool("select");
$("range").oninput = () => { selMask(); };
$("newcolour").oninput = recolourSoon;
$("lock").onclick = lockSelection;
$("unlock").onclick = () => { S.lock = null; marks(); selUI(); status("Every colour unlocked."); };
$("deselect").onclick = () => { S.sel = null; marks(); selUI(); };
$("import").onclick = chooseImage;
$("imgin").onchange = async (e) => { for (const f of e.target.files) await importImage(await f.arrayBuffer(), f.name.replace(/\.[^.]+$/, "")); e.target.value = ""; };
for (const id of ["d-size", "d-turn", "d-opacity", "d-hue"]) $(id).oninput = decalInput; $("export").onclick = exportPack;
$("mode").onclick = () => { S.painting = !S.painting; $("mode").textContent = S.painting ? "Painting" : "Moving"; $("mode").classList.toggle("on", S.painting); };
$("home").onclick = homeView;
// The Ship Shack behind the ship (the player's choice, kept in the store).
function setBg(on) { S.bg = on; $("view").classList.toggle("shack", on); $("bg").classList.toggle("on", on); draw(); }
$("bg").onclick = () => { setBg(!S.bg); host.set("bg", S.bg).catch(() => {}); };
$("assembled").onchange = () => { S.assembled = $("assembled").checked; partsList(); layout(); homeView(); };
$("menu").onclick = () => document.body.classList.toggle("open");
window.addEventListener("keydown", (e) => {
  if (e.target.tagName === "INPUT" && e.target.type !== "range" && e.target.type !== "checkbox") return;
  if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === "z") { e.preventDefault(); e.shiftKey ? restore(S.redo, S.undo) : restore(S.undo, S.redo); }
  else if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === "y") { e.preventDefault(); restore(S.redo, S.undo); }
  else if (e.key === "b") setTool("paint"); else if (e.key === "e") setTool("erase"); else if (e.key === "i") setTool("pick");
  else if (e.key === "[" || e.key === "]") { $("size").value = +$("size").value + (e.key === "]" ? 4 : -4); cursor(); }
});
function resize() {
  const r = $("view").getBoundingClientRect(), k = Math.min(window.devicePixelRatio || 1, 2);
  canvas.width = over.width = Math.max(1, Math.round(r.width * k)); canvas.height = over.height = Math.max(1, Math.round(r.height * k)); draw();
}
window.addEventListener("resize", resize);

// ---- start ---------------------------------------------------------------------------------------
async function start() {
  resize();
  try { S.info = await host.info(); } catch { S.info = {}; }
  // 3.0.0: where OpenRAC can't draw more of Ratchet's looks yet (Android; ARM and Mac, by the platform the launcher
  // runs on: Model Swap Framework lifts the limit only on x86-64 Windows and Linux), Ratchet's Looks says so.
  const android = S.info.system === "android";
  if (host.inFrame && (android || /arm|aarch64|mac|iphone|ipad/i.test(navigator.platform || ""))) {
    S.noLooks = `OpenRAC on ${android ? "Android" : "this device"} does not have the capacity for more Ratchet looks yet. It will support them in a future update.`;
    $("nolooks").textContent = S.noLooks; document.body.classList.add("nolooks");
  }
  try { const bg = await host.get("bg"); if (bg === false) setBg(false); } catch { /* shown */ }
  await loadLibrary().catch(() => {});
  for (const item of S.library) await ensureBase(item).catch(() => {});
  baseOptions();
  // The Aphelion: the page is served from MSF's own folder, whose imports say whether Import Looks has built her.
  await ownFile("../../imports/catalogue.txt").then((b) => aphFound(new TextDecoder().decode(b), "mod")).catch(() => {});
  if (host.inFrame) { await readLevels().catch((e) => { $("srcnote").textContent = `Could not read the levels: ${e.message}`; }); return; }
    $("pick").style.display = "block";
  const take = async (list) => {
    host.files.clear();
    for (const f of list) {
      const rel = (f.webkitRelativePath || f.name).replace(/\\/g, "/");
      const m = rel.match(/(?:^|\/)(level_\d+\/.+)$/);
      host.files.set(m ? m[1] : `level_24/${/\.glb$/.test(f.name) ? "mobys" : /\.png$/.test(f.name) ? "textures" : ""}/${f.name}`.replace("//", "/"), f);
    }
    await readLevels().catch((e) => { $("srcnote").textContent = `Could not read them: ${e.message}`; });
  };
  $("pickdir").onclick = () => $("dirin").click(); $("pickfiles").onclick = () => $("filein").click();
  $("dirin").onchange = (e) => take([...e.target.files]); $("filein").onchange = (e) => take([...e.target.files]);
}
start();
