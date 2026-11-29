// Motion start, retail 0x004a8bf0..0x004a8c41 (strict exact).  Original translation-unit
// ownership and the blend method at 0x004a8c50 remain unknown.
#include "motion/Motnctrl.h"

#include "math/FloatToIntFistp.h"

// The frame is rounded with retail's inline-asm fistp helper (math/FloatToIntFistp.h;
// docs/INLINE_ASM_FLOATTOINT.md), which also gives the function its ebp frame.  Strict exact
// (81/81): the position is the helper's argument expression and `frame` is only its
// destination, so VC6 takes `&frame` first (retail's `lea eax, [ebp + 8]` ahead of the count
// load).  A named `frame = count - 1` rounded in place (the sibling 0x004a8c50's form, which
// reads it again) and a `phase = ...` assignment both give 65/81.  The count-minus-one
// conversion temporary shares frame's slot, so an unmasked invalid conversion still leaves
// that value in place, as retail.
void Character::ApplyMotionAtPhase(int handle, float phase)
{
    Motion* motion = reinterpret_cast<Motion*>(handle);
    int frame;
    FloatToIntFistp((motion->frameCount - 1) * phase - 0.5f, &frame);
    currentMotion = motion;
    currentFrame = &motion->frames[frame];
    ApplyPoseList(currentFrame, 0);
}
