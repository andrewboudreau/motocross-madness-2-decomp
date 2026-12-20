// MotionPose.h
//
// The pose of one node of a character: which node, and its axes and
// position.
#ifndef MOTION_POSE_H
#define MOTION_POSE_H

#include "Math3D.h"

// One pose record: the node it targets (a row of the character's node
// table), a flag selecting between the two apply paths and the node's pose.
struct CharacterPose {
    unsigned char nodeIndex;  // row in the name table
    int hasPose;              // 1 once the pose is captured; the Apply methods test it
    Vec3 axisZ;               // passed as axisZ to SetAxesPtr/SetAxesIn
    Vec3 axisY;               // passed as axisY
    Vec3 position;            // passed to SetPosition/SetPositionIn
};

// MotionPoseList (the {int, records, count} list) is declared with Character in
// D3DIMSoultreeCharacter.h.
#endif
