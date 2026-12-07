// QuatState.cpp
//
// The quaternion QuatNormalize returns for a zero quaternion, and the rigid
// body's reset reads. It starts out as zero bytes; despite its name, nothing is
// known to set it to the identity.
#include "Quat.h"

Quat g_QuatIdentity;
