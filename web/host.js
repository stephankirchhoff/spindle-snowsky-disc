/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Stephan Kirchhoff */
/* Everything the player hardware would do: files, covers, sound. Files are only read in this tab. */
const store = { get(k) { try { return JSON.parse(localStorage.getItem('disc:' + k)); } catch { return null; } }, set(k, v) { try { localStorage.setItem('disc:' + k, JSON.stringify(v)); } catch {} } };
let M, tracks = [], likes = store.get('likes') || {}, spots = store.get('spots') || {}, demo = true;

/* ---------- sound ---------- */
let ac, inp, eqs, out, an, wave, vol = .46, media, speed = 1;
const EQ = [[0, 0, 0], [7, -1, 0], [4, 1, -3], [-4, 5, 1], [-1, 0, 6], [3, 2, 3]]; let eqI = 0;
function audio() {
  if (ac) { if (ac.state === 'suspended') ac.resume(); return; }
  ac = new (window.AudioContext || window.webkitAudioContext)(); inp = ac.createGain(); out = ac.createGain(); an = ac.createAnalyser(); an.fftSize = 512; wave = new Uint8Array(512);
  eqs = [['lowshelf', 160], ['peaking', 1400], ['highshelf', 5000]].map(([type, f]) => { const b = ac.createBiquadFilter(); b.type = type; b.frequency.value = f; b.Q.value = .8; return b; });
  inp.connect(eqs[0]); eqs[0].connect(eqs[1]); eqs[1].connect(eqs[2]); eqs[2].connect(an); an.connect(out); out.connect(ac.destination);
  media = new Audio(); media.preservesPitch = true; ac.createMediaElementSource(media).connect(inp);
  media.onended = () => { M._w_ended(); }; media.onerror = () => { if (cur && cur.file && media.src) { say(`${cur.title} can't be played in this browser. Skipping it.`); setTimeout(() => M._w_ended(), 600); } };
  P.volume(vol * 100); P.eq(eqI);
}
/* demo songs: a small generative band, the same song always sounds the same */
let cur = null, on = false, base = 0, t0 = 0, bus, next = 0, urlNow;
const rnd = (a, b) => { let x = Math.imul(a + 1, 374761393) ^ Math.imul(b + 7, 668265263); x = Math.imul(x ^ x >>> 13, 1274126177); return ((x ^ x >>> 16) >>> 0) / 4294967296; };
const hz = (n) => 440 * 2 ** ((n - 69) / 12);
function note(type, f, t, len, g, cut) { const o = ac.createOscillator(), e = ac.createGain(), l = ac.createBiquadFilter(); o.type = type; o.frequency.value = f; l.frequency.value = cut; e.gain.setValueAtTime(0, t); e.gain.linearRampToValueAtTime(g, t + .012 + len * .08); e.gain.exponentialRampToValueAtTime(.0008, t + len); o.connect(l); l.connect(e); e.connect(bus); o.start(t); o.stop(t + len + .05); }
function band() {
  if (!on || !cur || cur.file) return; const s = cur.seed, talk = cur.kind > 0, bpm = talk ? 46 : 74 + Math.floor(rnd(s, 1) * 46), st = 30 / bpm / speed, key = 45 + Math.floor(rnd(s, 2) * 10), minor = rnd(s, 3) > .45;
  const sc = minor ? [0, 2, 3, 5, 7, 8, 10] : [0, 2, 4, 5, 7, 9, 11], prog = [[0, 5, 3, 4], [0, 3, 5, 4], [0, 4, 5, 3], [5, 3, 0, 4]][Math.floor(rnd(s, 4) * 4)], deg = (d) => key + sc[(d % 7 + 7) % 7] + 12 * Math.floor(d / 7);
  while (next * st + t0 < ac.currentTime + .35) {
    const t = Math.max(ac.currentTime, t0 + next * st), i = next, ch = prog[Math.floor(i / 8) % 4], part = Math.floor(i / 64) % 4;
    if (i % 8 === 0) for (const k of [0, 2, 4]) note('triangle', hz(deg(ch + k) + 12), t, st * 9, .07, 900);
    if (!talk) { if (i % 4 === 0) note('sine', hz(deg(ch) - 12), t, st * 3, .32, 400); if (part && rnd(s + Math.floor(i / 16) % 2, i % 16) > .42) note('sawtooth', hz(deg(ch + [0, 2, 4, 7, 9][Math.floor(rnd(s, i % 16 + 90) * 5)]) + 24), t, st * 1.6, .045, 2400); if (part > 1) { if (i % 4 === 0) note('sine', 55, t, .22, .4, 300); if (i % 2) note('square', 6200, t, .04, .02, 9000); } }
    next++;
  }
}
setInterval(band, 90);
const pos = () => !cur ? 0 : cur.file ? media.currentTime || 0 : on ? base + (ac.currentTime - t0b) * speed : base; let t0b = 0;
function kill() { if (bus) { const b = bus; b.gain.setTargetAtTime(0, ac.currentTime, .03); setTimeout(() => b.disconnect(), 300); bus = null; } }
function go() { bus = ac.createGain(); bus.connect(inp); t0b = ac.currentTime; const st = 30 / (cur.kind ? 46 : 74 + Math.floor(rnd(cur.seed, 1) * 46)); next = Math.ceil(base / st); t0 = ac.currentTime + .03 - (base / st) * (st / speed); on = true; band(); }
const P = window.P = {
  load(t, p, play) {
    audio(); kill(); on = false; media.pause(); if (urlNow) { URL.revokeObjectURL(urlNow); urlNow = null; } cur = tracks[t]; base = p;
    if (cur.file) { media.src = urlNow = URL.createObjectURL(cur.file); media.playbackRate = speed; media.onloadedmetadata = () => { if (p) media.currentTime = p; if (isFinite(media.duration)) M._set_pos(p, Math.round(media.duration)); }; if (play) media.play().catch(() => {}); } else if (play) go();
  },
  play(v) { if (!cur) return; audio(); if (cur.file) { v ? media.play().catch(() => {}) : media.pause(); return; } if (v && !on) go(); else if (!v && on) { base = pos(); on = false; kill(); } },
  seek(s) { if (!cur) return; if (cur.file) { media.currentTime = s; return; } const w = on; on = false; kill(); base = s; if (w) go(); },
  volume(v) { vol = v / 100; if (out) out.gain.setTargetAtTime(vol * vol * 1.4, ac.currentTime, .02); },
  eq(i) { eqI = i; if (eqs) eqs.forEach((b, k) => b.gain.setTargetAtTime(EQ[i][k], ac.currentTime, .03)); },
  speed(v) { if (cur && !cur.file && on) { base = pos(); kill(); speed = v; go(); } else speed = v; if (media) media.playbackRate = v; },
  level() { if (!an) return 0; an.getByteTimeDomainData(wave); let s = 0; for (const x of wave) s += (x - 128) ** 2; return Math.min(1, Math.sqrt(s / wave.length) / 40); },
  save(t, p, d) { spots[tracks[t].key] = [Math.round(p), d]; store.set('spots', spots); }, like(t, v) { if (v) likes[tracks[t].key] = 1; else delete likes[tracks[t].key]; store.set('likes', likes); },
  battery() { return power.level + (power.cable ? 1000 : 0); },
  focus(v) { store.set('focus', v); },
  async cover(t, size, slot) {
    const g = gen; let px; try { px = await picture(tracks[t], size); } catch { px = paint(blank, tracks[t], size); } if (g !== gen) { M._w_ready(slot); return; }
    const p = M._w_buf(slot), h = M.HEAPU8; for (let i = 0; i < px.length; i += 4) { h[p + i] = px[i + 2]; h[p + i + 1] = px[i + 1]; h[p + i + 2] = px[i]; h[p + i + 3] = 255; } M._w_ready(slot);
  },
};
let gen = 0;
var power = { level: 82, cable: false };   /* set with the controls on the page */

/* ---------- covers ---------- */
const cv = document.createElement('canvas'), cx = cv.getContext('2d', { willReadFrequently: true });
function paint(fn, t, size) { cv.width = cv.height = size; cx.save(); cx.scale(size / 100, size / 100); fn(cx, t.album, t.art); cx.restore(); return cx.getImageData(0, 0, size, size).data; }
function blank(c, name) { let h = 0; for (const ch of name) h = (h * 31 + ch.charCodeAt(0)) % 360; c.fillStyle = `hsl(${h} 32% 34%)`; c.fillRect(0, 0, 100, 100); c.fillStyle = `hsl(${h} 45% 72%)`; c.font = '600 46px "Instrument Sans",sans-serif'; c.textAlign = 'center'; c.fillText((name[0] || '?').toUpperCase(), 50, 66); }
async function picture(t, size) {
  if (t.art) return paint(ART[t.art[0]], t, size); if (!t.pic) return paint(blank, t, size);
  const b = await createImageBitmap(t.pic instanceof File ? t.pic : t.file.slice(t.pic[0], t.pic[0] + t.pic[1])), m = Math.min(b.width, b.height);
  cv.width = cv.height = size; cx.imageSmoothingQuality = 'high'; cx.drawImage(b, (b.width - m) / 2, (b.height - m) / 2, m, m, 0, 0, size, size); b.close(); return cx.getImageData(0, 0, size, size).data;
}
const disc = (c, x, y, r, f) => { c.fillStyle = f; c.beginPath(); c.arc(x, y, r, 0, 7); c.fill(); }, bg = (c, f) => { c.fillStyle = f; c.fillRect(0, 0, 100, 100); };
const ART = {
  sun(c, n, [, a, b, d, e]) { const g = c.createLinearGradient(0, 0, 0, 100); g.addColorStop(0, a); g.addColorStop(1, b); bg(c, g); disc(c, 50, 46, 27, d); c.fillStyle = e; for (let i = 0; i < 9; i++) { c.fillRect(0, 50 + i * 5.8, 100, .8 + i * .62); } },
  hills(c, n, [, a, ...l]) { bg(c, a); disc(c, 68, 27, 9, l[3] || '#fff'); l.slice(0, 3).forEach((f, i) => { c.fillStyle = f; c.beginPath(); c.moveTo(0, 100); for (let x = 0; x <= 100; x += 2) c.lineTo(x, 42 + i * 17 + Math.sin(x * (.05 + i * .018) + i * 2.4) * (11 - i * 2) + Math.sin(x * .13 + i) * 3); c.lineTo(100, 100); c.fill(); }); },
  arcs(c, n, [, a, ...l]) { bg(c, a); for (let i = 6; i >= 0; i--) disc(c, 0, 100, 18 + i * 13.5, l[i % l.length]); disc(c, 76, 24, 10, l[0]); },
  tiles(c, n, [, a, ...l]) { bg(c, a); for (let y = 0; y < 4; y++) for (let x = 0; x < 4; x++) { const k = (x * 7 + y * 5 + x * y) % 4; c.fillStyle = l[(x + y * 3) % l.length]; c.save(); c.translate(x * 25 + 12.5, y * 25 + 12.5); c.rotate(k * Math.PI / 2); c.beginPath(); c.moveTo(-12.6, -12.6); c.arc(-12.6, -12.6, 25.2, 0, Math.PI / 2); c.fill(); c.restore(); } },
  scales(c, n, [, a, b, d]) { bg(c, a); for (let y = 0; y < 9; y++) for (let x = -1; x < 5; x++) { const X = x * 25 + (y % 2 ? 25 : 12.5), Y = 18 + y * 12.5; [[13, a], [11.6, (x + y * 2) % 5 === 1 ? d : b], [7.6, a], [5, b]].forEach(([r, f]) => disc(c, X, Y, r, f)); } },
  bloom(c, n, [, a, b, d, e]) { bg(c, a); c.save(); c.translate(50, 50); for (let i = 0; i < 12; i++) { c.rotate(Math.PI / 6); c.fillStyle = i % 2 ? b : d; c.beginPath(); c.ellipse(0, -25, 9.5, 21, 0, 0, 7); c.fill(); } c.restore(); disc(c, 50, 50, 11, e); },
  door(c, n, [, a, b, d, e]) { bg(c, a); c.fillStyle = b; c.fillRect(0, 74, 100, 26); c.fillStyle = d; c.beginPath(); c.moveTo(30, 80); c.lineTo(30, 42); c.arc(50, 42, 20, Math.PI, 0); c.lineTo(70, 80); c.fill(); c.fillStyle = e; c.beginPath(); c.moveTo(30, 80); c.lineTo(70, 80); c.lineTo(92, 100); c.lineTo(8, 100); c.fill(); disc(c, 50, 45, 7, a); },
  word(c, n, [, a, b, d]) { bg(c, a); c.fillStyle = d; c.fillRect(0, 0, 100, 30); c.fillStyle = b; let s = 26; const w = n.split(' '); c.textAlign = 'left'; do { c.font = `600 ${s}px "Instrument Sans",sans-serif`; s--; } while (Math.max(...w.map((q) => c.measureText(q).width)) > 84); w.slice(0, 3).forEach((q, i) => c.fillText(q, 8, 92 - (Math.min(w.length, 3) - 1 - i) * s * 1.02)); disc(c, 82, 30, 11, b); },
  phases(c, n, [, a, b, d]) { bg(c, a); for (let y = 0; y < 5; y++) for (let x = 0; x < 5; x++) { const X = 14 + x * 18, Y = 14 + y * 18; disc(c, X, Y, 7, b); const k = (x + y) / 8; c.save(); c.beginPath(); c.arc(X, Y, 7.3, 0, 7); c.clip(); disc(c, X + 15 * k, Y, 7.6, d); c.restore(); } },
};

/* ---------- demo library, all invented ---------- */
const DEMO = [
  ['Harbour Lights', 'Marlow Quay', 2024, ['sun', '#f4835a', '#5a2a5c', '#ffd9a0', '#5a2a5c'], 'First Ferry|Salt on the Window|Harbour Lights|Low Tide Radio|Eleven Boats|The Long Pier|Anchor Song'],
  ['Slow Northern', 'Marlow Quay', 2021, ['hills', '#c9dbe0', '#7ba2ad', '#3f6b7c', '#1c3947', '#fdf6e3'], 'Slow Northern|Gravel Road|Two Coats|Frost Map|Lantern|Home by Six'],
  ['Night Kiosk', 'Tamsin Oro', 2025, ['tiles', '#1f1b3a', '#e94f64', '#f7b32b', '#4d7ea8', '#f2e9dc'], 'Night Kiosk|Change for a Tram|Neon Pastry|Red Umbrella|Last Two Oranges|Closing Time|Corner Store Waltz|Receipt'],
  ['Papercut Garden', 'The Velvet Atlas', 2023, ['bloom', '#17433a', '#f2a7b5', '#e2566f', '#f7d774'], 'Papercut Garden|Foxglove|Scissors First|Green Letters|Under the Trellis|Seed Money'],
  ['Counterweight', 'Iso Brandt', 2022, ['arcs', '#efe6d5', '#d9482b', '#efe6d5', '#1f4e79', '#efe6d5'], 'Counterweight|Pulley|Steel Drum Morning|Hinge|Ballast|Lift Shaft|Plumb Line'],
  ['Fernsprecher', 'Zimmer Neun', 2019, ['word', '#f0c419', '#17181b', '#e8562a'], 'Fernsprecher|Freizeichen|Bitte warten|Über den Dächern|Münzeinwurf|Letzte Ansage'],
  ['Tidal Memory', 'Nadia Sol', 2024, ['scales', '#0f2338', '#8fc1d4', '#f2796b'], 'Tidal Memory|Undertow|Glass Buoy|Pull|Moon Table|Slack Water|Return'],
  ['The Blue Door', 'Otis Fennimore', 2018, ['door', '#e9d8c0', '#b98b62', '#21409a', '#c9a27c'], 'The Blue Door|Three Knocks|Spare Key|Hallway Blues|Porch Light|Nobody Home'],
  ['Phases', 'Kilo Meridian', 2025, ['phases', '#2b1d33', '#f4e3c1', '#2b1d33'], 'New|Waxing|First Quarter|Gibbous|Full|Waning|Old'],
  ['Sundown Motel', 'Otis Fennimore', 2023, ['sun', '#1d2951', '#d1495b', '#edae49', '#1d2951'], 'Room Six|Sundown Motel|Ice Machine|Vacancy|Checkout Is at Ten|Highway Hymn'],
  ['Alpenglow', 'Zimmer Neun', 2024, ['hills', '#f6b8a0', '#c96f7d', '#7b4b75', '#33305c', '#fff4d6'], 'Alpenglow|Seilbahn|Hüttenlied|Föhn|Gipfelbuch|Talfahrt'],
  ['Small Machines', 'Iso Brandt', 2025, ['tiles', '#e8efe9', '#0b7a75', '#19535f', '#d7c9aa', '#7b2d26'], 'Small Machines|Tick|Wind-up Bird|Cog and Feather|Tock|Battery Not Included|Spring'],
];
const TALKS = [
  [1, 'Sleeve Notes', 'Radio Lowland', ['word', '#e2566f', '#fff4ec', '#7a1f3d'], [['Why the B-side still matters', 2710], ['Pressing day at a small plant', 3365], ['How to file two thousand records', 1980], ['The sound of an empty hall', 2875]]],
  [1, 'Quiet Trails', 'Mira Halden', ['hills', '#dfe8c8', '#9dba7b', '#5c8a5a', '#2c5545', '#fff6c9'], [['Crossing the pass in fog', 2240], ['Hut manners', 1615], ['What the marmots know', 1890]]],
  [2, 'The Lamplighter of Vell', 'Edda Rosmarin', ['door', '#1d2140', '#3b3560', '#f3b957', '#6a5a86'], [['The Unlit Street', 1840], ['A Borrowed Ladder', 2115], ['Wick and Oil', 1975], ['The Night Watch', 2310], ['Letters in the Glass', 2055], ['The Last Lamp', 2480]]],
  [2, 'Cartography for Beginners', 'Jonas Pell', ['scales', '#f1e7d0', '#5a7d7c', '#c8553d'], [['North Is a Decision', 1720], ['Paper Coasts', 1905], ['Here Be Nothing', 2140], ['Folding It Back', 1660]]],
];
function send(list, lists, start) {
  gen++; if (ac) { kill(); media.pause(); } on = false; cur = null; tracks = list; M._w_reset();
  for (const t of list) { const s = spots[t.key] || t.spot || [0, 0]; t.id = M.ccall('w_add', 'number', ['string', 'string', 'string', 'number', 'number', 'number', 'number', 'number', 'number', 'number'], [t.title, t.artist, t.album, t.kind, t.dur, t.no, t.year || 0, s[0], +!!s[1], +!!likes[t.key]]); }
  const fav = list.filter((t) => likes[t.key] && !t.kind); if (fav.length) lists = [['Favourites', fav], ...lists];
  for (const [n, l] of lists) { M.ccall('w_list', null, ['string'], [n]); for (const t of l) M._w_list_add(t.id); } M._w_done(); if (start) { const t = list.find(start); if (t && ac !== undefined) M._queue(t.id, 0); else if (t) lazyQueue(t); } M._w_open(start ? 1 : 0);
}
/* Browsers allow sound only after a tap, so the first song is lined up silently. */
function lazyQueue(t) { const o = { ...P }; Object.assign(P, { load(i, p) { cur = tracks[i]; base = p; }, play() {}, seek(s) { base = s; }, speed(v) { speed = v; } }); M._queue(t.id, 0); Object.assign(P, o); }
function demoLibrary() {
  demo = true; const l = []; let s = 0;
  for (const [album, artist, year, art, names] of DEMO) names.split('|').forEach((title, i) => l.push({ title, artist, album, year, art, kind: 0, no: i + 1, seed: ++s, dur: 150 + Math.floor(rnd(s, 9) * 130), key: 'demo/' + album + '/' + title }));
  for (const [kind, album, artist, art, eps] of TALKS) eps.forEach(([title, dur], i) => l.push({ title, artist, album, art, kind, no: i + 1, seed: ++s, dur, key: 'demo/' + album + '/' + title, spot: kind === 2 && album[0] === 'T' ? (i < 2 ? [0, 1] : i === 2 ? [760, 0] : null) : album[0] === 'S' && i === 1 ? [1310, 0] : album[0] === 'S' && i === 3 ? [0, 1] : null }));
  const pick = (f) => l.filter((t) => !t.kind && f(t)); send(l, [['Sunday Kitchen', pick((t) => t.seed % 5 === 1)], ['Train to Zürich', pick((t) => t.seed % 6 === 2)], ['Late Shift', pick((t) => t.year > 2023 && t.seed % 3 === 0)]], (t) => t.title === 'Harbour Lights');
}

/* ---------- reading real files ---------- */
const dec = (b, e) => new TextDecoder(e).decode(b), clean = (s) => s.replace(/\0[\s\S]*$/, '').trim();
async function bytes(f, a, n) { return new Uint8Array(await f.slice(a, a + n).arrayBuffer()); }
const u32 = (b, i) => ((b[i] << 24 | b[i + 1] << 16 | b[i + 2] << 8 | b[i + 3]) >>> 0), ss = (b, i) => b[i] << 21 | b[i + 1] << 14 | b[i + 2] << 7 | b[i + 3];
function istr(b) { const e = b[0], d = b.subarray(1); return clean(e === 1 ? (d[0] === 0xfe ? dec(d.subarray(2), 'utf-16be') : dec(d[0] === 0xff ? d.subarray(2) : d, 'utf-16le')) : e === 2 ? dec(d, 'utf-16be') : dec(d, e === 3 ? 'utf-8' : 'windows-1252')); }
async function id3(f, h, t) {
  const v = h[3], size = ss(h, 6), b = size + 10 <= h.length ? h : await bytes(f, 0, Math.min(size + 10, 400000)); let i = 10; if (h[5] & 64) i += v === 4 ? ss(b, 10) : u32(b, 10) + 4; const L = v === 2 ? 6 : 10;
  while (i + L < Math.min(b.length, size + 10) && b[i]) {
    const id = dec(b.subarray(i, i + (v === 2 ? 3 : 4)), 'latin1'), n = v === 2 ? b[i + 3] << 16 | b[i + 4] << 8 | b[i + 5] : v === 4 ? ss(b, i + 4) : u32(b, i + 4), p = i + L; if (!n) { i = p; continue; }
    const d = b.subarray(p, p + n), k = { TIT2: 'title', TT2: 'title', TPE1: 'who', TP1: 'who', TPE2: 'aa', TP2: 'aa', TALB: 'album', TAL: 'album', TCON: 'genre', TCO: 'genre', TRCK: 'trk', TRK: 'trk', TPOS: 'disk', TPA: 'disk', TYER: 'yr', TDRC: 'yr', TYE: 'yr' }[id];
    if (k) t[k] = istr(d); else if ((id === 'APIC' || id === 'PIC') && !t.pic) { let q = 1; if (v === 2) q = 4; else { while (d[q]) q++; q++; } q++; if (d[0] === 1 || d[0] === 2) { while (q + 1 < d.length && (d[q] || d[q + 1])) q += 2; q += 2; } else { while (d[q]) q++; q++; } t.pic = [p + q, n - q]; }
    i = p + n;
  }
  return size + 10;
}
const BR = [0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320], BR2 = [0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160];
async function mp3(f, t) {
  const h = await bytes(f, 0, 65536); let at = 0; if (dec(h.subarray(0, 3), 'latin1') === 'ID3') at = await id3(f, h, t); const b = await bytes(f, at, 8192);
  for (let i = 0; i < b.length - 200; i++) if (b[i] === 255 && (b[i + 1] & 0xe6) === 0xe2) {
    const v1 = (b[i + 1] >> 3 & 3) === 3, br = (v1 ? BR : BR2)[b[i + 2] >> 4], sr = [44100, 48000, 32000][b[i + 2] >> 2 & 3] / (v1 ? 1 : (b[i + 1] >> 3 & 3) === 2 ? 2 : 4); if (!br || !sr) continue;
    const x = i + 4 + (v1 ? (b[i + 3] >> 6 === 3 ? 17 : 32) : (b[i + 3] >> 6 === 3 ? 9 : 17)), g = dec(b.subarray(x, x + 4), 'latin1'); t.dur = (g === 'Xing' || g === 'Info') && b[x + 7] & 1 ? u32(b, x + 8) * (v1 ? 1152 : 576) / sr : (f.size - at) * 8 / br / 1000; break;
  }
}
async function flac(f, t) {
  let at = 4, last = false; const h = await bytes(f, 0, 65536); if (dec(h.subarray(0, 3), 'latin1') === 'ID3') at = ss(h, 6) + 14;
  while (!last && at < f.size) {
    const q = await bytes(f, at, 4); last = !!(q[0] & 128); const ty = q[0] & 127, n = q[1] << 16 | q[2] << 8 | q[3]; at += 4;
    if (ty === 0) { const b = await bytes(f, at, 18), sr = b[10] << 12 | b[11] << 4 | b[12] >> 4; t.dur = ((b[13] & 15) * 4294967296 + u32(b, 14)) / sr; }
    else if (ty === 4) { const b = await bytes(f, at, n), v = new DataView(b.buffer); let i = 4 + v.getUint32(0, true), c = v.getUint32(i, true); i += 4; while (c-- && i < n) { const l = v.getUint32(i, true), s = dec(b.subarray(i + 4, i + 4 + l), 'utf-8'), e = s.indexOf('='), k = { TITLE: 'title', ARTIST: 'who', ALBUMARTIST: 'aa', 'ALBUM ARTIST': 'aa', ALBUM: 'album', GENRE: 'genre', TRACKNUMBER: 'trk', DISCNUMBER: 'disk', DATE: 'yr', YEAR: 'yr' }[s.slice(0, e).toUpperCase()]; if (k && !t[k]) t[k] = s.slice(e + 1).trim(); i += 4 + l; } }
    else if (ty === 6 && !t.pic) { const b = await bytes(f, at, 2048); let i = 8 + u32(b, 4); i += 4 + u32(b, i) + 16; t.pic = [at + i + 4, u32(b, i)]; }
    at += n;
  }
}
async function m4a(f, t) {
  async function walk(a, end, path) {
    while (a + 8 <= end) {
      const h = await bytes(f, a, 16); let n = u32(h, 0), hd = 8; const id = dec(h.subarray(4, 8), 'latin1'); if (n === 1) { n = u32(h, 8) * 4294967296 + u32(h, 12); hd = 16; } if (!n) n = end - a; if (n < 8) return;
      if (['moov', 'udta', 'ilst'].includes(id)) await walk(a + hd, a + n, id); else if (id === 'meta') await walk(a + hd + 4, a + n, id);
      else if (id === 'mvhd') { const b = await bytes(f, a + hd, 32), v = b[0]; t.dur = v ? (u32(b, 24) * 4294967296 + u32(b, 28)) / u32(b, 20) : u32(b, 16) / u32(b, 12); }
      else if (path === 'ilst') { const k = { '©nam': 'title', '©ART': 'who', aART: 'aa', '©alb': 'album', '©gen': 'genre', '©day': 'yr', trkn: 'trk' }[id]; if (id === 'covr') t.pic = [a + hd + 16, n - hd - 16]; else if (k) { const b = await bytes(f, a + hd + 16, Math.min(n - hd - 16, 2000)); t[k] = k === 'trk' ? String(b[3]) : dec(b, 'utf-8').trim(); } }
      a += n;
    }
  }
  await walk(0, f.size, '');
}
let say = () => {};
async function readFolder(files, progress) {
  const all = [...files].map((f) => ({ f, path: (f.fullPath || f.webkitRelativePath || f.name).replace(/^\//, '') })).filter((x) => !/(^|\/)[._]/.test(x.path)), songs = all.filter((x) => /\.(mp3|flac|m4a|m4b|ogg|wav)$/i.test(x.path));
  if (!songs.length) { say('No music found there. It reads MP3, FLAC, M4A, M4B, OGG and WAV.'); return; }
  const pics = {}; for (const x of all) if (/\/?(cover|folder|front|album)\.(jpe?g|png|webp)$/i.test(x.path)) pics[x.path.slice(0, x.path.lastIndexOf('/') + 1)] = x.f;
  const list = []; let i = 0, done = 0, bad = 0;
  await Promise.all(Array.from({ length: 8 }, async () => {
    while (i < songs.length) {
      const { f, path } = songs[i++], t = { file: f, key: path }, ps = path.split('/'), dir = path.slice(0, path.lastIndexOf('/') + 1);
      try { if (/\.mp3$/i.test(path)) await mp3(f, t); else if (/\.flac$/i.test(path)) await flac(f, t); else if (/\.m4[ab]$/i.test(path)) await m4a(f, t); } catch { bad++; }
      const nm = ps.at(-1).replace(/\.[^.]+$/, ''), low = path.toLowerCase(); t.kind = /(^|\/)podcasts?\//.test(low) || /podcast/i.test(t.genre || '') ? 1 : /(^|\/)(audiobooks?|hörbücher)\//.test(low) || /audiobook|hörbuch/i.test(t.genre || '') || /\.m4b$/.test(low) ? 2 : 0;
      t.title = t.title || nm.replace(/^\d+[\s._-]+/, ''); t.album = t.album || ps.at(-2) || 'Unknown album'; t.artist = t.aa || t.who || (ps.length > 3 ? ps.at(-3) : '') || 'Unknown artist'; t.no = (parseInt(t.disk) || 1) * 1000 + (parseInt(t.trk) || parseInt(nm) || 0); if (t.kind === 1) { t.artist = t.aa || t.album; t.no = -Math.round(f.lastModified / 60000); }
      t.dur = Math.round(t.dur || 0); if (!isFinite(t.dur)) t.dur = 0; t.year = parseInt((t.yr || '').match(/\d{4}/)?.[0] || 0); if (!t.pic && pics[dir]) t.pic = pics[dir]; list.push(t); if (++done % 20 === 0 || done === songs.length) progress(done, songs.length);
    }
  }));
  const by = {}; for (const t of list) (by[t.key.split('/').at(-1).toLowerCase()] ||= []).push(t); const lists = [];
  for (const x of all) if (/\.m3u8?$/i.test(x.path)) { const b = new Uint8Array(await x.f.arrayBuffer()); let s; try { s = new TextDecoder('utf-8', { fatal: true }).decode(b); } catch { s = dec(b, 'windows-1252'); } const l = []; for (const q of s.split(/\r?\n/)) { if (!q.trim() || q[0] === '#') continue; const p = q.trim().replace(/\\/g, '/').toLowerCase().split('/'), c = by[p.at(-1)]; if (c) l.push(c.find((t) => t.key.toLowerCase().endsWith(p.slice(-3).join('/'))) || c[0]); } if (l.length) lists.push([x.path.split('/').at(-1).replace(/\.[^.]+$/, ''), l]); }
  demo = false; send(list, lists, null); const n = list.filter((t) => !t.kind).length; say(`${n} songs, ${list.length - n} episodes and chapters, ${lists.length} playlists loaded.${bad ? ` ${bad} files had unreadable tags.` : ''}`);
}
