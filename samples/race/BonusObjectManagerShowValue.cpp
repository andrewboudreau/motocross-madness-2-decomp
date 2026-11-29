// BonusObjectManagerShowValue.cpp -- BonusObjectManager::ShowValue (0x0048d1e0, 864 bytes
// to padding, ret 8), the bonus counter's value display, of
// D:\aardvark\VC\krusty2\Krusty3DObjects.cpp (canonical source
// src/reconstructed/Krusty3DObjects.cpp, which does not define it).  Status:
// reviewed-nonexact.  The game build links it (config/game_build.json
// candidate_sources) in place of the former src/bringup/Group4_ScoreBoard.cpp copy.
// KrustyBike.cpp reaches the object at
// BikeRace+0xbc (BikeRace::scoreBoard, BikeRaceCore.h); it is the race's
// BonusObjectManager (Krusty3DObjects.h declares the same address as
// BonusObjectManager::ShowValue). The body is written from the decoded
// retail function against BonusObjectManager's layout; not a byte match.
// Retail rounds with its inline-asm fistp helper at 0x0048d221 and 0x0048d33a
// (math/FloatToIntFistp.h, docs/INLINE_ASM_FLOATTOINT.md), which also gives
// ShowValue its ebp frame.
// Audited against the retail disassembly on 2026-11-11 for the linked game: no
// behavioural difference (places, the -1 sentinels, the hundred rounding, the
// digit-model indexing, the 1.05 threshold, the multiplier*10 conversion, the
// fraction digits, NextKey, the eye distance through FastSqrt and the scaling).
// The differential run (tools/emu_cases/scoreboard_show_value.py) then found a
// last-bit difference in the squared eye distance under 53-bit precision (18 of
// 2000 runs), fixed by building the vector in a local; now 0 of 6000 runs differ
// under 53- and 24-bit precision.
// Range (inference from the callers): `points` is one trick sequence's score, which
// the caller (KrustyBike 0x00495ff0) converts to int itself after multiplying it by
// the multiplier (>= 1), and the multiplier is a trick count plus 0.5, so both
// results stay inside int.
// Session 23 (ShowValue 0.69 -> 0.84 masked): the show helper inline with a reference
// parameter (retail computes the slot address once and reloads the model after each call;
// a non-inline static stayed out of line), places as one conditional, resize declared at
// NextKey (retail zeroes ebx there), and eyeToFrame through a reference squared in
// Normalize's order z*z + (x*x + y*y) (same sum as before). Ruled out: copying a file-local
// zero vector (0.834, retail's 0x0067c308 belongs to Krusty3DObjects.cpp), scaling through
// the reference (0.816), the y,x,z and x,y,z sum orders (0.816). Remaining (after the
// helper): retail's places = 5 block placed at the function end (a `places < 10000 ? 4 : 5`
// or if/else form does not move it), the zero-vector copy, and the scheduling of a few
// stores around the first two ShowBonusModel calls.
#include "../../src/reconstructed/BikeRaceCore.h"
#include "../../src/krusty2/vehicle/KrustyBikeCore.h"
#include "../../src/reconstructed/Krusty3DObjects.h"
#include "../../src/reconstructed/Camera.h"
#include "math/FloatToIntFistp.h"

float FastSqrt(float x); // 0x00460b50

// Shows a model under the base frame (0x004fdb50, mark the subtree dirty,
// 0x004fd910 AddChild).
static inline void ShowBonusModel(BonusObjectManager* self, D3DIMSoultreeObject*& model)
{
    model->ClearFlag14c();
    model->subtreeDirty = 1;
    self->baseFrame->AddChild(model);
}

// 0x0048d1e0 (ret 8): hides the old digits, shows `points` rounded to the
// hundred (the two lowest places always 0, four places below 10000, else
// five), and when `multiplier` is at least 1.05 the "x" and decimal point
// with its two digits (tenths). Then starts the key animation and points the
// frame from the camera eye at the local racer's model node, flagging a
// re-size when that distance changed by more than 1.
void BonusObjectManager::ShowValue(float points, float multiplier)
{
    BonusObjectManager* self = this;
    int place;
    self->HideDigits();
    int places = points >= 10000.0f ? 5 : 4;
    self->shownDigits[4] = -1;
    int remaining;
    FloatToIntFistp(points, &remaining);
    remaining /= 100;
    self->shownDigits[0] = 0;
    ShowBonusModel(self, self->digitModels[0][0]);
    self->shownDigits[1] = 0;
    ShowBonusModel(self, self->digitModels[0][1]);
    for (place = 2; place < places; place++) {
        int digit = remaining % 10;
        ShowBonusModel(self, self->digitModels[digit][place]);
        self->shownDigits[place] = digit;
        remaining /= 10;
    }
    if (multiplier >= 1.05f) {
        int tenths;
        FloatToIntFistp(multiplier * 10.0f, &tenths);
        for (place = 0; place < 2; place++) {
            int digit = tenths % 10;
            ShowBonusModel(self, self->fractionDigitModels[digit][place]);
            self->shownFractionDigits[place] = digit;
            tenths /= 10;
        }
        ShowBonusModel(self, self->timesModel);
        ShowBonusModel(self, self->decimalPointModel);
    }
    int resize = 0;
    self->NextKey();
    Vec3 position;
    self->raceView->localRacer->modelNode->GetPosition(&position);
    // Retail stores the three differences, copies them into eyeToFrame and
    // squares the stored floats; assigning the fields directly let VC6 keep
    // the unrounded z in ST0 (a last-bit difference under 53-bit precision,
    // tools/emu_cases/scoreboard_show_value.py).
    Vector3 delta;
    delta.x = position.x - self->camera->eyePosition.x;
    delta.y = position.y - self->camera->eyePosition.y;
    delta.z = position.z - self->camera->eyePosition.z;
    Vector3& v = self->eyeToFrame;
    v = delta;
    // Krusty3DObjects.cpp's Normalize order (z first, then x and y).
    float lengthSquared = v.z * v.z + (v.x * v.x + v.y * v.y);
    if (lengthSquared == 0.0f) {
        // Retail copies Krusty3DObjects.cpp's zero vector (0x0067c308).
        v.x = 0.0f;
        v.y = 0.0f;
        v.z = 0.0f;
        self->cameraDistance = 0.0f;
        self->isResizePending = 0;
        return;
    }
    float length = FastSqrt(lengthSquared);
    float inverse = 1.0f / length;
    float change = length - self->cameraDistance;
    if (change < 0.0f)
        change = -change;
    if (change > 1.0f)
        resize = 1;
    self->cameraDistance = length;
    self->isResizePending = resize;
    self->eyeToFrame.x = inverse * self->eyeToFrame.x;
    self->eyeToFrame.y = inverse * self->eyeToFrame.y;
    self->eyeToFrame.z = inverse * self->eyeToFrame.z;
}
