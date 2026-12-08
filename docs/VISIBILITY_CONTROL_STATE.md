# Visibility control storage

`src/krusty2/VisibilityQuadTree.cpp` defines three mutable four-byte cells
that its debug drawing, key handler and query use. Their retail addresses lie
in the writable `.data` section's zero-filled virtual tail (`.bss`); none has
file-backed initial bytes.

| Cell | Retail address | Decoded use |
| --- | --- | --- |
| `g_visibilityQueryTicks` | `0x0068ab88` | Stores the clock difference around the query and supplies profiling reads |
| `g_visibilityDebugDraw` | `0x0068ab9c` | Updated to `1 - value` for input code `0x44`; gates debug drawing |
| `g_visibilityFreeze` | `0x0068aba0` | Updated to `1 - value` for input code `0x57`; selects the saved camera |

The names are provisional. The unit is strong inference: all three cells lie
inside VisibilityQuadTree.cpp's own `.bss` block, between statics the unit
defines and binds. The query cell follows the frozen camera
(`0x0068a968`..`0x0068ab87`) and precedes the query timer at `0x0068ab90`;
the two toggle cells follow the timer and precede `g_collisionQuadTree`
(`0x0068aba4`) and the unit's Math3D.h vectors (`0x0068aba8`..). They are
separate globals, not a recovered contiguous structure. Until W4 U5 they were
defined in a file of their own, `VisibilityControlState.cpp`; the unit now
defines them where it declared them `extern`, before their first user.

The exhaustive encoded-address scan finds nine references:

| Cell | Operand addresses |
| --- | --- |
| Query ticks | `0x52ef99`, `0x52efc2`, `0x52f02d` |
| Debug draw | `0x52e3b1`, `0x52eee0`, `0x52eeed` |
| Freeze | `0x52ef11`, `0x52ef1e`, `0x52ef5c` |

Every reference belongs to one of three complete, independently strict source
consumers: debug drawing at `0x52e3b0` (148 bytes), OnControlPress at `0x52eec0`
(135 bytes), and PrepareGeometry at `0x52ef50` (252 bytes). Their declarations,
instructions and destination bindings are unchanged. The regression retains
all nine DIR32 destinations and the actual read/write sequences. It also
checks the camera copy's 0x88 DWORD count and the per-frame query's explicit
`-0x874` receiver adjustment; it does not collapse the secondary GameObject
base into the primary QuadTree pointer.

In the unit's authentic VC6 object the three are public definitions in its
`.bss` section, at offsets VC6 chooses; no code section changed when they
moved in.

`tests/test_visibility_control_state.py` checks PE section flags and zero-fill
extent, complete explicit address coverage, all three full strict consumers,
and the three definitions in the unit's `.bss`. This is storage and
instruction evidence; it does not execute keyboard events, camera freezing,
scene queries or rendering. The explicit address scan does not exclude
possible indirect uses.

```powershell
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
$env:PYTHONPATH='.;tests'
python -m unittest test_visibility_control_state -v
```
