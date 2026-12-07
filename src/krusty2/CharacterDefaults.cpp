// CharacterDefaults.cpp
//
// Character's model and pose hooks, which do nothing by default;
// D3DIMSoultreeCharacter overrides all five.
#include "D3DIMSoultreeCharacter.h"

// The hooks without an argument.
void Character::BuildModel() {}
void Character::CaptureRestPose() {}
void Character::DumpNodeTransforms() {}

// The hooks with one argument, which they ignore.
void Character::CaptureFramePoses(MotionPoseList*) {}
void Character::CopyModelFrom(int) {}
