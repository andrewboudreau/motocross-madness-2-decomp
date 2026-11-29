// DropTextOverlayTick.cpp -- DropTextOverlay::Tick (0x0051b070, 123 B, ret 4; vtable
// 0x005586f0 slot 10) of D:\aardvark\VC\krusty2\TrackOverlay.cpp (canonical source
// src/reconstructed/TrackOverlay.cpp, which does not define it).  Status: exact
// (strict 123/123 with DropTextOverlayTick.bindings.json; differentially tested).
// The game build links it (config/game_build.json candidate_sources) in
// place of the former src/bringup/Group4_DropTextOverlayTick.cpp copy; Setup
// (0x0051af00) is DropTextOverlaySetup.cpp next to it.
//
// Retail rounds the drop with its inline-asm fistp helper applied to
// (value - 0.5) (0x0051b0c3; math/FloatToIntFistp.h, docs/INLINE_ASM_FLOATTOINT.md):
// floor(value) except that exact integers round to the even neighbour, under the
// current rounding mode.  dropSeconds near zero can push the drop outside int (or
// to an infinity or NaN at zero), where the 32-bit store gives 0x80000000.  The
// helper also gives Tick its ebp frame.  Differentially tested with
// tools/emu_cases/drop_text_tick.py.
#include "../../src/reconstructed/TrackOverlay.h"
#include "../../src/reconstructed/TrackGame.h"
#include "../../src/reconstructed/PCRenderTarget.h"
#include "math/FloatToIntFistp.h"

// 0x0051b070 (slot 10, ret 4): runs the base update with the game's frame
// time (TrackGame +0x2f0, not the argument), then while shown drops the
// text by elapsedTime / dropSeconds screen heights and hides it once it
// passes the bottom.
int DropTextOverlay::Tick(float frameTime)
{
    GameObject::Tick(g_TrackGame->frameTime);
    if (visible) {
        elapsedTime += g_TrackGame->frameTime;
        int drop;
        FloatToIntFistp(elapsedTime / this->dropSeconds
                        * ((PCRenderTarget*)renderContext)->targetHeight - 0.5f, &drop);
        int y = textYOffset + drop;
        if (y > ((PCRenderTarget*)renderContext)->targetHeight)
            visible = 0;
        textY = y;
    }
    return 1;
}
