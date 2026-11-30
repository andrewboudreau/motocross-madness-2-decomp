// Complete out-of-line scale operator used by Bike (0x0040ae00, 33 bytes): Vec3::operator*=
// called out of line.  The call view's signature preserves the
// thiscall receiver, four-byte argument and returned receiver reference.
// Names and this source grouping are provisional, not original TU ownership.
#include "VectorScaleAssign.h"

BikeVec3ScaleAssign& BikeVec3ScaleAssign::operator*=(float scale)
{
    x *= scale;
    y *= scale;
    z *= scale;
    return *this;
}

