// ArcadeObject.h -- the reconstructed D:\aardvark\VC\krusty2\ArcadeObject.cpp
// (literal __FILE__ at 0x00566644, xrefs 0x00401338..0x00401646; code
// 0x00401260..0x00401944, after AgeManager.cpp and before Arrow.cpp).
//
// Confirmed (tier 1): RTTI .?AVArcadeObject@@ (COL 0x0055a778, vtable
// 0x00550414, 27 slots), single base GameObject at mdisp 0. The constructor
// 0x00401260 and the destructor 0x00401300 write the vptr. Overrides: slot 0
// (deleting destructor 0x004012e0), slot 10 (0x00401800) and slot 14
// (0x00401920). 0x00401940 (slot 3) is BaseObject::GetRefCount, emitted here.
// Member and method names are provisional (tier 3).
#ifndef ARCADE_OBJECT_H
#define ARCADE_OBJECT_H

#include "GameObject.h"
#include "MatrixUtil.h"
#include "TransparencyMod.h"

class Camera;
class LightManager;
struct TextureContext;
class CollisionObject;
class D3DIMSoultreeObject;
// The same declaration as CollisionObject.h's: BuildCollision stores the
// callback in CollisionObject::onHitCallback (+0x88).
typedef void (*CollisionCallback)(CollisionObject* self, CollisionObject* other);

class ArcadeObject : public GameObject {
public:
    explicit ArcadeObject(int flags);
    virtual ~ArcadeObject();                   // 0x00401300 (deleting wrapper 0x004012e0)
    virtual int Tick(float frameTime);
    virtual int Render3D();

    // 0x00401310 (ret 0x34): slot 8 of the base, then loads the model `name`
    // (line 78), places it and optionally scales it to `pixels` and attaches
    // a TransparencyMod with `alpha` (line 104). 0 when the model fails.
    ArcadeObject* Create(void* context, const LightManager* lights, const TextureContext* textures, const char* name, Vector3 position,
                                        int pixels, Camera* view, float size,
                                        float screenXFraction, float screenYFraction, unsigned char alpha);
    void SetPosition(const Vector3* position);
    // Forwards the axes and flags to the model's SetAxesPtr (0x004fbd70).
    void SetAxes(const Vector3* axisZ, const Vector3* axisY, int orthogonalize, int keepZ);
    // 0x00401540 (ret 0x18): builds the collision object (line 154) from
    // "<name>.col" when the archive has it, under the "Collision" category.
    int BuildCollision(const char* name, int value, CollisionCallback callback, void* context,
                              unsigned char a, unsigned char b);
    // 0x004017a0 (ret 0x10): spins around `axis` at `speed` degrees per unit time.
    void StartSpin(Vector3 axis, float speed);

    D3DIMSoultreeObject* arcadeModel;           // model
    int isVisible;                            // visible
    float modelScale;                          // scale, 1 by default
    float targetPixels;                       // 0x00401310's `pixels`: the on-screen size the scale aims for
    float modelSize;                          // twice the largest bounds half-extent
    Camera* arcadeView;
    float viewDistance;                       // 0x00401310's `size`; modelScale = targetPixels * viewDistance / (modelSize * focalLength), and VisualCue places the cue this far in front of the camera
    float screenX;                            // 0x00401310's `c`: VisualCue's horizontal screen fraction
    float screenY;                            // 0x00401310's `d`: VisualCue's vertical screen fraction
    float modelWidth;                          // model width
    float modelHeight;                        // model height
    TransparencyMod* transparency;
    CollisionObject* collisionObject;
    int collisionBuilt;                       // collision built
    int lifetimeEnabled;                      // lifetime enabled
    float lifetime;                           // lifetime
    int field_0x6c;
    float elapsedLifetime;                    // elapsed lifetime
    int active;                               // ctor 1; the delay timer runs only while it is clear and sets it again; gates the spin and slot 14
    int delayEnabled;                         // delay enabled
    float delay;                              // delay
    float elapsedDelay;                       // elapsed delay
    int repeatLimit;                          // repeat limit (999: unlimited)
    int repeatCount;                          // repeats
    int field_0x8c;
    int spinning;                             // spinning
    Vector3 spinAxis;                         // spin axis
    float spinAngle;                          // spin angle
    float spinSpeed;                          // spin speed (radians)
};

#endif
