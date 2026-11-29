// LightColorByte.cpp -- helper (no retail body of its own) for the vertex lighting in
// LightManagerLighting.cpp: one channel of a light's colour scaled to 0..255.
//
// Retail's lighting workers (0x0049e6b0, 0x0049f1c0, 0x0049f8d0 in LightEmitter.cpp)
// convert the light colours with `fld; fmul 255.0f; call __ftol` (truncation;
// 0x0049e7b1, 0x0049e7c1, 0x0049e7d1 and the other ftol sites) next to their
// inline-asm fistp roundings. It was split out while LightManagerLighting.cpp was
// compiled with /QIfist, which would also have made this cast round. Every rounding
// there now calls the inline-asm fistp helper and the flag is gone, so the cast could
// move back inline as retail has it; it has not moved yet (config/game_build.json
// candidate_sources, no extra flags).
int LightingColorByte(float channel) {
    return (int)(channel * 255.0f);
}
