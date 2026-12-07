// CharacterDefaults.cpp
//
// Character's model and pose hooks, which do nothing by default;
// D3DIMSoultreeCharacter overrides all five.
#include "D3DIMSoultreeCharacter.h"

// The hooks without an argument.
//! order: these three are identical-code folds, so their place is unknown -> ORIGINAL_UNITS.md#definition-order
void Character::BuildModel() {}
void Character::CaptureRestPose() {}
void Character::DumpNodeTransforms() {}

// The hooks with one argument, which they ignore.
//! order: these two are identical-code folds, so their place is unknown -> ORIGINAL_UNITS.md#definition-order
void Character::CaptureFramePoses(MotionPoseList*) {}
void Character::CopyModelFrom(int) {}
