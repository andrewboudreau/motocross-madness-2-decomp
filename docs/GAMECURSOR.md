# cursor.cpp (GameCursor)

`src/krusty2/GameCursor.h` / `cursor.cpp`. The unit has its retail name,
cursor.cpp; its header is named after the class.

Evidence:
- The `__FILE__` literal `D:\aardvark\VC\krusty2\cursor.cpp` at `0x0056890c`,
  used by `0x0043ebd0` at line 128.
- RTTI `GameCursor : GameObject`, vtable `0x0055130c`.

Extent: `0x0043ea00..0x0043f15f` (strong inference). The constructor at
`0x0043f160`, which writes vptr `0x005513ec`, starts the next unit. The
vector initializers `0x0043e870..0x0043e9ab` and the Parameterblocks.h
copies before `0x0043ea00` belong to cubedraw.cpp; see [CUBE](CUBE.md).
cursor.cpp has no `.CRT$XCU` entries of its own.

GameCursor (0x5c bytes) draws a TGA cursor image (the PCTextureMap
`cursorTexture`, +0x34) over a saved background region. It follows two
control bindings (+0x3c, +0x40) or, without them, GetCursorPos. GUIManager.h
now includes GameCursor.h, and its GUICursor : GameCursor stays there; no
mangled names changed. BackgroundImage.h declares `0x00404700`, which slot 15
calls.

Exact: 8 calibration cases. These are the constructor, the destructor and
its deleting wrapper, the two init functions `0x0043ea70` and `0x0043eaf0`,
the image load `0x0043ebd0`, slot 15 `0x0043ed40` and the position
`0x0043f100`.

## Functions

### RenderPost3D

Slot 15, `0x0043ed40`, exact. The two Blt branches share one
`failed: return 0;` label (`goto failed`), and the image branch reads
`cursorTexture` into a local; with `return 0` in each branch VC6 merges the
two calls or turns one test into `neg/sbb/inc`. The window frame's offsets
go through `BRANCHING_ABS`, a branching absolute value: retail does not use
the abs intrinsic here. cursor.cpp tags the macro `//! codegen`.
