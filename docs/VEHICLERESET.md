# VehicleReset.cpp: the vehicle orientation reset

`src/krusty2/VehicleReset.cpp` defines the **368-byte**
`Vehicle::ResetBodyOrientation` at `0x0040c710`. The primary Vehicle, Bike and
KrustyBike tables at `0x00558a84`, `0x00550900` and `0x00554548` each select this
body in slot 36. Their RTTI object offset is zero; secondary tables are not
used to infer this method identity. The reset name is inferred, and the file's
name does not claim an original unit.

When the facing vector has no horizontal component, the method derives its
horizontal direction from the previous up vector and the sign of facing Y.
It writes Y axis to the up vector, clears facing Y, invokes virtual slots 35
and 34 in that order, resets roll/pitch and copies the current orientation
into saved fields. It then resets the steering node's position and axes and
requests steering angle zero in the current pose frame. Fields and pointers
can be changed by callbacks, so it reloads them where retail does.

`0x005778a8` is the zero vector and `0x005778c8` the Y axis: the body uses
Math3D.h's `kVec3Zero` and `kVec3YAxis`, whose 60-byte initializers match
retail `0x00407890` and `0x00407930`. The unit has four such constants and
their initializers; these copies establish neither the original unit grouping
nor retail's full initialization order.

SetAxesPtr takes the primary SoultreeObject pointer. Besides `__fltused`, the
body needs three strict exact methods:

| Provider | Retail VA | Bytes |
| --- | --- | ---: |
| SoultreeObject::SetPosition(const Vec3&) | `0x004fc660` | 38 |
| SoultreeObject::SetAxesPtr | `0x004fbd70` | 733 |
| SteeringControl::SetAngle | `0x00504e20` | 150 |

`tests/test_vehicle_reset.py` compiles those providers, checks their strict
bytes and the three reset call relocations, and checks both virtual call
sites.

The native fixture links the production reset object and runs **6,144
cases** over prepared Vehicle, node and steering storage. It observes whole
storage and guard bytes at all five call boundaries and at completion. Inputs
include positive/negative and signed-zero horizontal components, both vertical
signs, subnormal and nonfinite vertical values, and finite previous-up vectors.
Expected horizontal signs use bit operations independently of the production
multiplication. Checks cover reset scalars, saved field copies, argument values,
exact field-output addresses, node/steering/pose replacement between calls,
callback field mutation and exceptions at every boundary. Late callback writes
must remain visible; the method must not repeat saved-field copies afterward.

Virtual slots 35/34 and the three direct helper calls are scripted in this
fixture. The helpers' bodies are separately strict; the native fixture does
not execute their scene/matrix/steering closure. It establishes reset state
and call behavior for the prepared cases, not object construction, full helper
integration, arbitrary invalid pointers or complete vehicle physics.
