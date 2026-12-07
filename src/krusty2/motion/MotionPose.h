// Pose records used by D3DIMSoultreeMotnctrl.cpp.
#ifndef KRUSTY2_MOTION_MOTIONPOSE_H
#define KRUSTY2_MOTION_MOTIONPOSE_H

#include "math/Math3D.h"

// One 0x2c-byte pose record (names tier 3): the node it targets (row index into the character's
// node table), a flag selecting between the two apply paths and the node pose.
struct CharacterPose {
    unsigned char nodeIndex;  // row in the name table (<< 6 in the address arithmetic)
    int hasPose;              // slot 3 stores 1 after capturing; slot 6 tests it
    Vec3 axisZ;               // passed as axisZ to SetAxesPtr/SetAxesIn
    Vec3 axisY;               // passed as axisY
    Vec3 position;            // passed to SetPosition/TranslateIn
};

// MotionPoseList (the {int, records, count} list) is declared with Character in
// src/krusty2/motion/D3DIMSoultreeCharacter.h.
#endif
