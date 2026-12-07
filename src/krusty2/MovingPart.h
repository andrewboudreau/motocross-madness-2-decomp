// MovingPart.h
//
// A moving part of a vehicle model: a named node of the model, and the
// node's local matrix when the part is made. The tires (Tire.h) and the
// shocks (Suspension.h) are moving parts.
#ifndef MOVING_PART_H
#define MOVING_PART_H

#include "MatrixUtil.h"

// A scene-graph node (SoultreeObject.h).
class SoultreeObject;

// The first three entries of `row` of `m`. Called by
// MorphBastardModifier and Bike.
Vector3 GetMatrixRow(const Matrix4* m, int row);

class MovingPart {
public:
    // Finds `name` below `root` and copies its local matrix.
    MovingPart(const char* name, SoultreeObject* root, int ownerRef_);
    // Empty, defined out of line (GameplayDefaults.cpp).
    ~MovingPart();

    Matrix4 matrix;          // the node's local matrix at construction
    SoultreeObject* node;
    int ownerRef;            // constructor argument (Tire.h, Suspension.h: ownerRef)
    int field_0x48;          // 0
};

#endif
