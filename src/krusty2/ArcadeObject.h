// ArcadeObject.h
//
// A model shown for effect. Create loads and places it, scaled to a size on
// screen if asked and faded through a TransparencyMod; it can carry a
// collision object and spin. It hides once its lifetime is up; while it is
// inactive, its delay timer reactivates it after the delay, a limited number
// of times.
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
// callback in the collision object's onHitCallback.
typedef void (*CollisionCallback)(CollisionObject* self, CollisionObject* other);

class ArcadeObject : public GameObject {
public:
    explicit ArcadeObject(int flags);
    virtual ~ArcadeObject();
    virtual int Tick(float frameTime);
    virtual int Render3D();

    // Takes the render context, then loads the model `name`, places it,
    // optionally scales it to `pixels` and attaches a TransparencyMod with
    // `alpha`. 0 when the model fails to load.
    ArcadeObject* Create(RenderTarget* context, const LightManager* lights, const TextureContext* textures, const char* name, Vector3 position,
                                        int pixels, Camera* view, float size,
                                        float screenXFraction, float screenYFraction, unsigned char alpha);
    void SetPosition(const Vector3* position);
    // Forwards the axes and flags to the model's SetAxesPtr.
    void SetAxes(const Vector3* axisZ, const Vector3* axisY, int orthogonalize, int keepZ);
    // Builds the collision object from "<name>.col" when the archive has it,
    // under the "Collision" memory category.
    int BuildCollision(const char* name, int value, CollisionCallback callback, void* context,
                              unsigned char a, unsigned char b);
    // Spins the model around `axis` at `speed` degrees per unit time.
    void StartSpin(Vector3 axis, float speed);

    D3DIMSoultreeObject* arcadeModel;           // model
    int isVisible;                            // visible
    float modelScale;                          // scale, 1 by default
    float targetPixels;                       // Create's `pixels`: the on-screen size the scale aims for
    float modelSize;                          // twice the largest bounds half-extent
    Camera* arcadeView;
    float viewDistance;                       // Create's `size`; modelScale = targetPixels * viewDistance / (modelSize * focalLength), and VisualCue places the cue this far in front of the camera
    float screenX;                            // Create's screenXFraction: VisualCue's horizontal screen fraction
    float screenY;                            // Create's screenYFraction: VisualCue's vertical screen fraction
    float modelWidth;                          // model width
    float modelHeight;                        // model height
    TransparencyMod* transparency;
    CollisionObject* collisionObject;
    int collisionBuilt;                       // collision built
    int lifetimeEnabled;                      // lifetime enabled
    float lifetime;                           // lifetime
    int field_0x6c;
    float elapsedLifetime;                    // elapsed lifetime
    int active;                               // 1 at first; the delay timer runs only while it is clear and sets it again; gates the spin and Render3D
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
