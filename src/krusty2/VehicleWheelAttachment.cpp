// VehicleWheelAttachment.cpp
//
// Poses the model node of the shock a wheel hangs on to match the shock's
// length.

#include "Suspension.h"
#include "Vehicle.h"
#include "Vec3.h"
#include "Matrix4.h"
#include "SoultreeObject.h"
#include <float.h>

// The attachment is the wheel's InlineShock, else its RotatingShock. The
// inline shock's node moves back along its axis by the shock's length; the
// rotating shock's node turns from its rest matrix by length / armLength,
// when that angle is finite.
void VehicleWheel::UpdateAttachment()
{
    if (InlineShock* slider = inlineShock) {
        float offset = -slider->length;
        slider->node->SetPositionVec3(Vec3(offset * slider->axis.x,
                                           offset * slider->axis.y,
                                           offset * slider->axis.z));
    } else if (RotatingShock* hinge = rotatingShock) {
        float angle = hinge->length / hinge->armLength;
        if (_finite(angle)) {
            hinge->node->SetLocalMatrix(&hinge->matrix);
            hinge->node->Rotate(*(const Vec3*)&hinge->rotationAxis, angle);
        }
    }
}
