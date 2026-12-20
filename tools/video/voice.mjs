// ElevenLabs narration, adapted from ThatLottoGame's tools/tutorial/voice.mjs.
// Takes are cached by voice, settings and text in work/video/cache, so a rerun
// costs no credits unless a line changed. The key is never printed.
import { createHash } from 'node:crypto';
import { execFileSync } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

export const HERE = path.dirname(fileURLToPath(import.meta.url));
export const ROOT = path.resolve(HERE, '..', '..');
export const WORK = path.join(ROOT, 'work', 'video');
export const CACHE = path.join(WORK, 'cache');
fs.mkdirSync(CACHE, { recursive: true });

export const DEFAULT_VOICE = { id: 'JBFqnCBsd6RMkjVDRZzb', model: 'eleven_multilingual_v2', stability: 0.4, similarity: 0.75, style: 0.2, speed: 1, stitch: true };

/** ELEVENLABS_API_KEY: the environment, this repo's ignored .env, else ../curator/.env (as ThatLottoGame does). */
export function apiKey() {
  if (process.env.ELEVENLABS_API_KEY) return process.env.ELEVENLABS_API_KEY;
  for (const f of [path.join(ROOT, '.env'), path.join(ROOT, '..', 'curator', '.env')]) {
    if (!fs.existsSync(f)) continue;
    const line = fs.readFileSync(f, 'utf8').split(/\r?\n/).find((l) => /^\s*ELEVENLABS_API_KEY\s*=/.test(l));
    if (line) return line.split('=').slice(1).join('=').trim().replace(/^["']|["']$/g, '');
  }
  return null;
}

export const duration = (file) => Number(execFileSync('ffprobe', ['-v', 'error', '-show_entries', 'format=duration', '-of', 'csv=p=0', file]).toString().trim());

/** Speaks one line; previous/next give ElevenLabs the neighbouring lines so the read flows. */
export async function speak(text, voice = DEFAULT_VOICE, { previous, next, take = 1 } = {}) {
  const v = { ...DEFAULT_VOICE, ...voice };
  const body = {
    text,
    model_id: v.model,
    voice_settings: { stability: v.stability, similarity_boost: v.similarity, style: v.style, use_speaker_boost: true, speed: v.speed },
    seed: 1000 + take,
    previous_text: v.stitch ? previous : undefined,
    next_text: v.stitch ? next : undefined,
  };
  const id = createHash('sha1').update(JSON.stringify([v.id, body])).digest('hex').slice(0, 20);
  const file = path.join(CACHE, `${id}.mp3`);
  if (fs.existsSync(file)) return { file, seconds: duration(file), cached: true };
  const key = apiKey();
  if (!key) throw new Error('no ELEVENLABS_API_KEY (environment, repo-root .env or ../curator/.env)');
  const res = await fetch(`https://api.elevenlabs.io/v1/text-to-speech/${v.id}?output_format=mp3_44100_128`, {
    method: 'POST',
    headers: { 'xi-api-key': key, 'Content-Type': 'application/json', Accept: 'audio/mpeg' },
    body: JSON.stringify(body),
  });
  if (!res.ok) throw new Error(`ElevenLabs ${res.status}: ${(await res.text()).slice(0, 300)}`);
  fs.writeFileSync(file, Buffer.from(await res.arrayBuffer()));
  return { file, seconds: duration(file), cached: false };
}
