# Narrated deck videos

`make.mjs` turns a slide deck under `docs/presentations/` into a narrated MP4:
one still of each slide, held while its line from `narration/<deck>.json` is
spoken by ElevenLabs, with an `.srt` of the lines. The narration is written
for speech (no hex, no symbols to spell out), so it is kept apart from the
slides' speaker notes. The tool follows the tutorial recorder in the sibling ThatLottoGame repo.

```bash
python tools/build_pages.py --out work/video/site     # the decks' pages
(cd tools/video && npm install)                       # playwright-core
node tools/video/make.mjs zero-to-hero --dry          # lines and character count
node tools/video/make.mjs zero-to-hero [--only cover,boot]
```

Output goes to `work/video/<deck>.mp4` and `.srt` (ignored). Needs ffmpeg and
ffprobe on PATH and a Chromium that Playwright downloaded (any version: the
newest `ms-playwright/chromium-*` is used). The key is `ELEVENLABS_API_KEY`
from the environment, the ignored repo-root `.env`, or `../curator/.env`; it
is never printed. Takes are cached in `work/video/cache` by voice, settings
and text, so only changed lines cost credits (about one credit a character).
A line's `take` picks another rendition of the same words.
