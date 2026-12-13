// CarProcedural.h
//
// A scene vehicle that drives itself along a keyframed path. Create loads the
// car model with up to six named wheels, a collider that finds the ground
// under the car and one for its body, and reads the path from a text file of
// "FRAME" and "transform" records. Each frame Tick moves the car along the
// path, sets it on the ground, steers the front wheels and spins all of them.
#ifndef CAR_PROCEDURAL_H
#define CAR_PROCEDURAL_H

#include "MatrixUtil.h"
#include "Wrecker.h"   // GraphicsTest

// The car model is a D3DIMSoultreeObject (D3DIMSoulTree.h); its "Body" and
// wheel nodes are SoultreeObjects (SoultreeObject.h) found by name.
class LightManager;
class SoultreeObject;
struct TextureContext;
class D3DIMSoultreeObject;

// The body collider's hull, as Tick sees it through the collider's shape.
struct CarProceduralBody {
    int swept;                                // nonzero: HullVsHull tests the hull as it moves (HullVsHullSwept)
    unsigned char field_0x04[0xf8 - 0x04];
    Vector3 position;                         // the translation of the hull's current transform; Tick pushes it out of what it hits
};

// A collider's contact record (its contactRecord), laid out as a
// CollisionSweepQuery. Tick takes the body collider's push-out off the body
// hull's position, scaled by 1.005; the sensor collider's record is read as a
// CarProceduralSensorContact (CarProcedural.cpp).
struct CarProceduralContact {
    Vector3 contactOffset;                    // the push-out the body collider subtracts
    Vector3 contactNormal;                    // CollisionSweepQuery's contactNormal
    Vector3 contactPoint;                     // CollisionSweepQuery's contact
};



// The two colliders are plain collision objects.
//! codegen: kept; without it BikeRace::CreateRacers moves -> CARPROCEDURAL.md#carprocedural-class
typedef CollisionObject CarProceduralCollision;

// One key of the path: its frame number and the model's position there.
struct CarProceduralKey {
    float time;
    Vector3 position;
};

class CarProcedural : public GraphicsTest {
public:
    explicit CarProcedural(int flags);
    virtual ~CarProcedural();
    virtual int Tick(float frameTime);
    // Sets the car up; returns this. a11 is unused; the scene's loader passes
    // it 1.0f.
    virtual CarProcedural* Create(RenderTarget* renderContext, const char* name, const char* collisionFile,
                                  const LightManager* lights, const TextureContext* textures, void* ground, const char* pathFile,
                                  const Vector3* offset, float speed, int steerFront, float trail,
                                  float a11, unsigned int wheelCount, float a13, float a14,
                                  float a15);

    void ReadPath(const char* pathFile, const char* name); // reads the path's keys
    float FindOffsetAtDistance(float time, float distance);         // how far back from `time` the path is `distance` long
    Vector3 PositionAtTime(float time);                       // the path position at `time`
    // The four cubic Hermite basis weights of t.
    void HermiteWeights(float t, float* h0, float* h1, float* h2, float* h3);

    D3DIMSoultreeObject* carModel;            // the car model (Create)
    CarProceduralCollision* sensorCollider;   // two-point mesh collider that finds the ground (Tick)
    CarProceduralCollision* bodyCollider;     // the body's hull collider (Create's collision file)
    Vector3 pathVelocity;                     // flat path direction times velocityScale
    float groundSpeed;                        // |pathVelocity|
    int steersFrontWheels;                    // wheels 0 and 1 steer (Create's steerFront)
    int started;                              // set once Tick has run its first update
    int field_0x58;
    int skipSmoothing;                        // while set, Tick takes the raw back direction and ground normal; Scene's RestartEntry sets it, or clears it for a restart at the path's start
    unsigned int numWheels;                   // wheel count
    unsigned int currentPathKey;              // current path key
    int field_0x68;
    unsigned int pathKeyCount;                // path key count
    char carName[0x100];                      // name (at most 255 characters)
    float pathSpeed;                          // speed
    float inversePathSpeed;                   // 1 / speed
    float field_0x178;
    float field_0x17c;
    float field_0x180;
    float inverseWheelRadius;                 // 1 / wheel radius
    float sensorHalfHeight;                   // 5: the sensor mesh's half height
    float wheelSpinAngle;                     // radians, wrapped at 2 pi
    float steeringAngle;                      // clamped to +-30 degrees
    float pathTime;                           // seconds, wrapped at the path's period
    float frontWheelZ;                        // z of a wheel ahead of the origin (first update)
    float trailDistance;                      // Create's trail: distance behind pathTime
    float trailTimeOffset;                    // the time offset for trailDistance
    float lookAheadTime;                      // 0.1
    float velocityScale;                      // 10
    float backBlend;                          // 0.8: weight of the previous smoothedBack
    float normalBlend;                        // 0.5: weight of the previous smoothedNormal
    CarProceduralKey* pathKeys;               // path keys
    Vector3 field_0x1b8;
    Vector3 pathPosition;                     // path position at pathTime less the trail
    Vector3 pathOffset;                       // Create's offset, added to the path position
    Vector3 bodyOffset;                       // the "Body" node's position
    Vector3 field_0x1e8;
    Vector3 smoothedBack;                     // smoothed direction to the path behind
    Vector3 smoothedNormal;                   // smoothed ground normal
    void* groundProvider;                     // the Terrain whose ground Tick reads (QueryGround)
    SoultreeObject** wheelNodes;              // wheels
    Vector3 bodyContactPoint;                 // Tick copies the body collider's contactPoint here (not read in this unit)
    Vector3 bodyContactNormal;                // Tick copies the body collider's contactNormal here (not read in this unit)
};

#endif
