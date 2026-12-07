# BikeNumberPainter.cpp

The plate number painter's provisional unit: `src/krusty2/BikeNumberPainter.h`,
`BikeNumberPainterCore.h` and `BikeNumberPainter.cpp`. [BIKERACE](BIKERACE.md)
has its extent (`0x00417500..0x00417aff`, between BikeCamera's code and
BikeRace's at `0x00417b00`), the open question of its unit and what each
function does; [GARAGE_PREVIEW_CONNECTIONS](GARAGE_PREVIEW_CONNECTIONS.md#painter-declaration-and-lifetime)
has its declaration and layout. No `__FILE__` or RTTI names the unit. Its
"BikeNumbers128.tga" (`0x005679dc`) and "PROCEDURAL" (`0x005679f0`)
literals sit among BikeAI.cpp's and bikerace.cpp's strings.

## Functions

### Constructor

`0x00417500`, exact. Retail stores the digit widths in index order with the
1's (`digitWidths[1]`, +0x08) last. BikeNumberPainter.cpp tags it
`//! codegen`.
