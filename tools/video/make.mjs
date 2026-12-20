// A narrated video of a slide deck: one still per slide, held while its line is spoken.
//
//   node tools/video/make.mjs zero-to-hero [--only cover,boot] [--dry]
//
// Needs: the site built with `python tools/build_pages.py --out work/video/site`,
// Playwright's Chromium (npx playwright install chromium), ffmpeg/ffprobe on PATH,
// and ELEVENLABS_API_KEY (or the ignored repo-root .env). --dry prints the lines
// and their character count (the ElevenLabs cost) without speaking or rendering.
// Output: work/video/<deck>.mp4 and .srt.
import fs from 'node:fs';
import path from 'node:path';
import { execFileSync } from 'node:child_process';
import { chromium } from 'playwright-core';
import { HERE, WORK, speak } from './voice.mjs';

const [deck, ...rest] = process.argv.slice(2);
if (!deck) { console.error('usage: make.mjs DECK [--only id,id] [--dry]'); process.exit(2); }
const only = rest.includes('--only') ? rest[rest.indexOf('--only') + 1].split(',') : null;
const dry = rest.includes('--dry');

const script = JSON.parse(fs.readFileSync(path.join(HERE, 'narration', `${deck}.json`), 'utf8'));
const lines = script.lines.filter((l) => !only || only.includes(l.slide));
const chars = lines.reduce((n, l) => n + l.text.length, 0);
console.log(`${deck}: ${lines.length} slides, ${chars} characters`);
if (dry) { for (const l of lines) console.log(`\n[${l.slide}] ${l.text}`); process.exit(0); }

const site = path.join(WORK, 'site', 'presentations', deck, 'index.html');
if (!fs.existsSync(site)) throw new Error(`build the site first: python tools/build_pages.py --out work/video/site`);
const out = path.join(WORK, deck);
fs.mkdirSync(out, { recursive: true });

// Stills: the deck's own viewer, one slide per #N, with the HUD hidden.
const order = JSON.parse(fs.readFileSync(path.join(HERE, '..', '..', 'docs', 'presentations', deck, 'deck.json'), 'utf8')).order;
// Any Chromium Playwright already downloaded will do for stills, so a newer
// playwright-core does not force another browser download.
const pw = path.join(process.env.LOCALAPPDATA ?? '', 'ms-playwright');
const local = fs.existsSync(pw) ? fs.readdirSync(pw).filter((d) => /^chromium-\d+$/.test(d)).sort().reverse()
  .map((d) => path.join(pw, d, 'chrome-win64', 'chrome.exe')).find((f) => fs.existsSync(f)) : undefined;
const browser = await chromium.launch(local ? { executablePath: local } : {});
const page = await browser.newPage({ viewport: { width: 1920, height: 1080 } });
for (const l of lines) {
  const n = order.indexOf(l.slide) + 1;
  if (!n) throw new Error(`no slide ${l.slide} in deck.json`);
  await page.goto('about:blank'); // the viewer reads #N only on load
  await page.goto(`file:///${site.replace(/\\/g, '/')}#${n}`);
  await page.addStyleTag({ content: '#hud,#notes{display:none!important}' });
  await page.evaluate(() => document.fonts.ready);
  await page.waitForTimeout(400);
  await page.screenshot({ path: path.join(out, `${l.slide}.png`) });
}
await browser.close();

// Narration, then one segment per slide (still + speech + a short pause), then the join.
const PAD = 0.7;
const segments = [], cues = [];
let t = 0;
for (let i = 0; i < lines.length; i++) {
  const l = lines[i];
  const take = await speak(l.text, script.voice, { previous: lines[i - 1]?.text, next: lines[i + 1]?.text, take: l.take ?? 1 });
  console.log(`${l.slide}: ${take.seconds.toFixed(1)} s${take.cached ? ' (cached)' : ''}`);
  const seg = path.join(out, `${String(i).padStart(2, '0')}-${l.slide}.mp4`);
  const len = take.seconds + PAD * 2;
  execFileSync('ffmpeg', ['-y', '-v', 'error', '-loop', '1', '-framerate', '30', '-i', path.join(out, `${l.slide}.png`),
    '-i', take.file, '-filter_complex', `[1:a]adelay=${Math.round(PAD * 1000)}:all=1,apad[a]`, '-map', '0:v', '-map', '[a]',
    '-t', len.toFixed(3), '-c:v', 'libx264', '-tune', 'stillimage', '-pix_fmt', 'yuv420p', '-r', '30', '-c:a', 'aac', '-b:a', '160k', '-ar', '44100', seg]);
  segments.push(seg);
  cues.push({ from: t + PAD, to: t + PAD + take.seconds, text: l.text });
  t += len;
}
const list = path.join(out, 'segments.txt');
fs.writeFileSync(list, segments.map((s) => `file '${s.replace(/\\/g, '/')}'`).join('\n'));
const mp4 = path.join(WORK, `${deck}.mp4`);
execFileSync('ffmpeg', ['-y', '-v', 'error', '-f', 'concat', '-safe', '0', '-i', list, '-c', 'copy', '-movflags', '+faststart', mp4]);

const stamp = (s) => new Date(s * 1000).toISOString().slice(11, 23).replace('.', ',');
fs.writeFileSync(path.join(WORK, `${deck}.srt`), cues.map((c, i) => `${i + 1}\n${stamp(c.from)} --> ${stamp(c.to)}\n${c.text}\n`).join('\n'));
console.log(`wrote ${mp4} (${(t / 60).toFixed(1)} min) and its .srt`);
