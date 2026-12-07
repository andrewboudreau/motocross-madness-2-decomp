// CarProcedural.h -- the reconstructed part of
// D:\aardvark\VC\krusty2\CarProcedural.cpp (code 0x0042f390..0x00430feb).
//
// Confirmed (tier 1): RTTI .?AVCarProcedural@@ (COL 0x0055ae98, vtable
// 0x00551000, 28 slots): CarProcedural : GraphicsTest : GameObject :
// BaseObject, all single non-virtual inheritance. It overrides slot 0
// (scalar deleting destructor 0x0042f570) and slot 10 (0x0042fd80) and adds
// slot 27 (0x0042f600). The constructor 0x0042f390 writes the vptr at
// 0x0042f3a0, the destructor 0x0042f590 at 0x0042f5ad. __FILE__
// (0x005683e4) is used by slot 27 (lines 0x63, 0x7e, 0x95, 0xa2) and by
// 0x0042fa00 (lines 0xd9, 0xf1).
//
// What the code does (tier 3): slot 27 loads a car model (a
// D3DIMSoultreeObject) with up to six named wheels, two CollisionObjects and
// a keyframed path ("FRAME" / "transform" records of a text file); slot 10
// moves the car along that path each frame (0x00430b10 evaluates the path,
// 0x004308e0 searches it for a point at a given distance). All member and
// method names are provisional.
#ifndef CAR_PROCEDURAL_H
#define CAR_PROCEDURAL_H

#include "MatrixUtil.h"
#include "Wrecker.h"   // GraphicsTest

// The car model is a D3DIMSoultreeObject (D3DIMSoulTree.h; constructor
// 0x0043f160, new 0x2d8 at line 0x63), and its "Body" and wheel nodes are
// SoultreeObjects (src/krusty2/SoultreeObject.h) found by name.
class LightManager;
class SoultreeObject;
struct TextureContext;
class D3DIMSoultreeObject;

// Rigid body reached through CarProceduralCollision::shape.
struct CarProceduralBody {
    int swept;                                // hull payload +0x00; HullVsHull forwards to HullVsHullSwept when nonzero
    unsigned char field_0x04[0xf8 - 0x04];
    Vector3 position;                         // hull payload translation row of its current transform (CollisionObject::GetShapePosition 0x00436000 reads hull +0xf8); slot 10 pushes it out by the contact offset
};

// Contact record reached through CarProceduralCollision::contactRecord (the
// collision object's +0x5c, a void* in src/krusty2). Slot 10
// reads +0x00 as the push-out vector of the body collider (scaled by 1.005,
// off the body hull's position), and from the sensor collider the float at +0
// and the normal at +0x08 (tier 3 roles).
struct CarProceduralContact {
    Vector3 contactOffset;                    // CollisionSweepQuery +0x00, the push-out the body collider subtracts
    Vector3 contactNormal;                    // CollisionSweepQuery::contactNormal
    Vector3 contactPoint;                     // CollisionSweepQuery::contact
};



// The two owned colliders use the canonical 0xb8-byte layout; their
// GraphicsTest/GameObject secondary base is at +0xc.
typedef CollisionObject CarProceduralCollision;

// One path key (16 bytes): time, then position.
struct CarProceduralKey {
    float time;
    Vector3 position;
};

class CarProcedural : public GraphicsTest {
public:
    explicit CarProcedural(int flags);                               // 0x0042f390 (ret 4)
    virtual ~CarProcedural();                                        // 0x0042f590 (slot 0 0x0042f570)
    virtual int Tick(float frameTime);
    // Slot 27 (0x0042f600, ret 0x40): sets the car up; returns this. a11 is
    // unused here; Scene's loader passes it 1.0f (`push 0x3f800000` at
    // 0x004ee7a9), so it is a float.
    virtual CarProcedural* Create(void* renderContext, const char* name, const char* collisionFile,
                                  const LightManager* lights, const TextureContext* textures, void* ground, const char* pathFile,
                                  const Vector3* offset, float speed, int steerFront, float trail,
                                  float a11, unsigned int wheelCount, float a13, float a14,
                                  float a15);

    void ReadPath(const char* pathFile, const char* name); // 0x0042fa00 (ret 8)
    float FindOffsetAtDistance(float time, float distance);         // 0x004308e0 (ret 8)
    Vector3 PositionAtTime(float time);                       // 0x00430b10 (ret 8)
    // 0x00430e60 (ret 0x14): the four cubic Hermite basis weights of t.
    void HermiteWeights(float t, float* h0, float* h1, float* h2, float* h3);

    D3DIMSoultreeObject* carModel;            // the car model (slot 27)
    CarProceduralCollision* sensorCollider;   // two-point mesh collider that finds the ground (slot 10)
    CarProceduralCollision* bodyCollider;     // the body's hull collider (slot 27's collision file)
    Vector3 pathVelocity;                     // flat path direction times velocityScale
    float groundSpeed;                        // |pathVelocity|
    int steersFrontWheels;                    // wheels 0 and 1 steer (slot 27's steerFront)
    int started;                              // set once slot 10 has run its first update
    int field_0x58;
    int skipSmoothing;                        // provisional: while set slot 10 takes the raw back direction and ground normal; the constructor sets it and Scene::RestartEntry (0x004eb040) rewrites it (0 when the restart time was clamped)
    unsigned int numWheels;                   // wheel count
    unsigned int currentPathKey;              // current path key
    int field_0x68;
    unsigned int pathKeyCount;                // path key count
    char carName[0x100];                      // name (at most 0xff characters)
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
    float trailDistance;                      // slot 27's trail: distance behind pathTime
    float trailTimeOffset;                    // the time offset for trailDistance
    float lookAheadTime;                      // 0.1
    float velocityScale;                      // 10
    float backBlend;                          // 0.8: weight of the previous smoothedBack
    float normalBlend;                        // 0.5: weight of the previous smoothedNormal
    CarProceduralKey* pathKeys;               // path keys
    Vector3 field_0x1b8;
    Vector3 pathPosition;                     // path position at pathTime less the trail
    Vector3 pathOffset;                       // slot 27's offset, added to the path position
    Vector3 bodyOffset;                       // the "Body" node's position
    Vector3 field_0x1e8;
    Vector3 smoothedBack;                     // smoothed direction to the path behind
    Vector3 smoothedNormal;                   // smoothed ground normal
    void* groundProvider;                     // the Terrain whose ground QueryGround 0x00507c10 reads (slot 10)
    SoultreeObject** wheelNodes;              // wheels
    Vector3 bodyContactPoint;                 // slot 10 copies the body collider's contact record +0x18 (not read in this unit)
    Vector3 bodyContactNormal;                // slot 10 copies the body collider's contact record +0x0c (not read in this unit)
};

#endif
