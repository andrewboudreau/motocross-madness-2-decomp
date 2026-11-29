// Motion-start candidate, retail 0x004a8bf0..0x004a8c41.  Original translation-unit
// ownership and the blend method at 0x004a8c50 remain unknown.
#include "motion/Motnctrl.h"

#include "math/FloatToIntFistp.h"

// The frame is rounded with retail's inline-asm fistp helper (math/FloatToIntFistp.h;
// docs/INLINE_ASM_FLOATTOINT.md), which also gives the function its ebp frame.  An unmasked
// invalid conversion leaves the destination (the count minus one) untouched.
void Character::ApplyMotionAtPhase(int handle, float phase)
{
    Motion* motion = reinterpret_cast<Motion*>(handle);
    int frame = motion->frameCount - 1;
    phase = frame * phase - 0.5f;
    FloatToIntFistp(phase, &frame);
    currentMotion = motion;
    currentFrame = &motion->frames[frame];
    ApplyPoseList(currentFrame, 0);
}
