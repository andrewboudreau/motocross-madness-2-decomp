// wrecker.cpp
//
// The rider's wreck: the wreck animations and the tumbling rigid body, the
// probe points that keep the rider out of the bike's box, and the particles
// the probes throw up as they slide.

#include "Wrecker.h"
#include "SoultreeObject.h"
#include "ParticleManager.h"
#include "Motion.h"

#include <math.h>
#include <stdlib.h>

#include "DebugAlloc.h"

// The zero vector and the three unit axes.
static const Vector3 kVec3Zero = Vector3(0.0f, 0.0f, 0.0f);
static const Vector3 kVec3XAxis = Vector3(1.0f, 0.0f, 0.0f);
static const Vector3 kVec3YAxis = Vector3(0.0f, 1.0f, 0.0f);
static const Vector3 kVec3ZAxis = Vector3(0.0f, 0.0f, 1.0f);

// A random value in [0, 1).
//! codegen: a macro, not an inline function -> WRECKER.md#helpers
#define RANDOM_UNIT() (rand() * (1.0f / 32768))

Wrecker::Wrecker(int flags) : GraphicsTest(flags)
{
    indexedAnimations = NULL;
    indexedAnimationCount = 0;
    randomAnimations = NULL;
    randomAnimationCount = 0;
    contactAnimations = NULL;
    contactAnimationCount = 0;
    ignoreObjects = NULL;
    ignoreObjectCount = 0;
    wreckState = 0;
    hadContact = 0;
    carryRiderPose = 0;
    pendingAnimation = 0;
    anyProbeHit = 0;
    probePositions = NULL;
    probeHits = NULL;
    hitCenter = Vector3(0.0f, 0.0f, 0.0f);
    pushImpulse = Vector3(0.0f, 0.0f, 0.0f);
    pushScale = 5.0f;
    trailFrame = 0;
    sprayFrame = 0x1d;
    particles = NULL;
    for (int i = 0; i < 256; i++)
        randomTable[i] = RANDOM_UNIT();
    randomIndex = 0;
    skipProbeEffects = 0;
    blendStarted = 0;
    poseStepsPending = 0;
    tumbleStarted = 0;
}

Wrecker::~Wrecker()
{
    if (probePositions) DebugFree(probePositions, __FILE__, 62);
    if (probeHits) DebugFree(probeHits, __FILE__, 64);
    if (contactAnimations) DebugFree(contactAnimations, __FILE__, 67);
    if (randomAnimations) DebugFree(randomAnimations, __FILE__, 69);
    if (indexedAnimations) DebugFree(indexedAnimations, __FILE__, 71);
}

Wrecker* Wrecker::SetupWrecker(RenderTarget* owner, D3DIMSoultreeCharacter* rider, const char* name)
{
    GameObject::SetRenderContext(owner);
    CreateBodies(rider, name);
    return this;
}

void Wrecker::CreateBodies(D3DIMSoultreeCharacter* rider, const char* name)
{
    character = rider;
    rider->modelNode->TranslateIn(NULL, Vec3(0.0f, 120.0f, 0.0f));
    gravityModel = new (__FILE__, 91) SelectiveGravityModel(1);
    gravityModel->SetRenderContext(renderContext);
    AppendChild(gravityModel, -1);
    rigidBody = new (__FILE__, 95) PhysicsRigidBody(1);
    rigidBody->SetRenderContext(renderContext);
    AppendChild(rigidBody, -1);
    rigidBody->SetNode(character->modelNode);
    gravityModel->AddBody(reinterpret_cast<GravityBody*>(rigidBody));
    collisionModel = new (__FILE__, 104) ConstraintMethodCollisionModel(1);
    collisionModel->SetRenderContext(renderContext);
    collisionModel->SetBody(rigidBody, 1, name);
    AppendChild(collisionModel, -1);
    collisionModel->shapeCollisionEnabled = 0;
    collisionModel->collisionEnabled = 0;
    collisionModel->collidable = 0;
    collisionModel->applyImpulses = 0;
    collisionModel->damping = 0.99f;
    collisionModel->impulseLoss = 0.95f;
    collisionModel->maxImpulse = 2000.0f;
    g_collisionQuadTree->Remove(collisionModel, collisionModel->quadtreeCell);
    rigidBody->SetMass(200.0f);
    inertiaFactor = rigidBody->mass * (1.0f / 12);
    rigidBody->inertia = ZeroMatrix();
    rigidBody->invInertia = ZeroMatrix();
    rigidBody->isEnabled = 0;
    rigidBody->initialAngularVelocity = Vec3(0.0f, 0.0f, 0.0f);
    rigidBody->initialVelocity = Vec3(0.0f, 0.0f, 0.0f);
    character->modelNode->subtreeDirty = 1;
    character->SetMotionByName("Fall02");
    UpdateInertia();
    rigidBody->SetInitialAngularVelocity(Vec3(0.0f, 0.0f, 0.0f));
    rigidBody->SetInitialVelocity(Vec3(0.0f, 0.0f, 0.0f));
    rigidBody->ResetState();
    poseNode = character->modelNode->firstChild;
    collisionModel->manualStep = 1;
    rigidBody->stepDisabled = 1;
    gravityModel->manualStep = 1;
    boxCenter = Vector3(0.0f, 0.0f, 0.0f);
    boxHalfExtents = Vector3(0.0f, 0.0f, 0.0f);
    boxFrame = NULL;
}

void Wrecker::AddContactAnimation(int value)
{
    contactAnimations = (int*)DebugRealloc(contactAnimations, contactAnimationCount * 4 + 4, __FILE__, 157);
    contactAnimations[contactAnimationCount] = value;
    contactAnimationCount++;
}

void Wrecker::AddRandomAnimation(int value)
{
    randomAnimations = (int*)DebugRealloc(randomAnimations, randomAnimationCount * 4 + 4, __FILE__, 164);
    randomAnimations[randomAnimationCount] = value;
    randomAnimationCount++;
}

int Wrecker::AddIndexedAnimation(int value)
{
    indexedAnimations = (int*)DebugRealloc(indexedAnimations, indexedAnimationCount * 4 + 4, __FILE__, 172);
    indexedAnimations[indexedAnimationCount] = value;
    indexedAnimationCount++;
    return indexedAnimationCount - 1;
}

void Wrecker::AddIgnoredObject(CollisionObject* object)
{
    ignoreObjects = (CollisionObject**)DebugRealloc(ignoreObjects, ignoreObjectCount * 4 + 4, __FILE__, 180);
    ignoreObjects[ignoreObjectCount] = object;
    ignoreObjectCount++;
    collisionModel->AddIgnoredOwner(object);
    object->AddIgnoredOwner(collisionModel);
}

// The sum and difference of two vectors, as d3dvec.inl writes them
// (MatrixUtil.h's Vector3 has only the scale and += operators).
inline Vector3 operator+(const Vector3& a, const Vector3& b)
{
    return Vector3(a.x + b.x, a.y + b.y, a.z + b.z);
}
inline Vector3 operator-(const Vector3& a, const Vector3& b)
{
    return Vector3(a.x - b.x, a.y - b.y, a.z - b.z);
}
// The difference, normalisation and cross product that Tick's carry-over of
// the rider's pose calls.
//! codegen: these three declared only: retail calls the out-of-line copies -> WRECKER.md#helpers
Vector3 WreckerSubtractValue(const Vector3& a, const Vector3& b);
Vec3 Vec3Normalize(const Vec3& v);
Vec3 CrossProductCall(const Vec3& a, const Vec3& b);

// A copy of a vector, member by member.
//! codegen: the stack temporary of the old position and forward row -> WRECKER.md#helpers
static inline Vector3 WreckerCopy(const Vector3& v)
{
    Vector3 r;
    r.x = v.x;
    r.y = v.y;
    r.z = v.z;
    return r;
}


static inline Vector3& operator*=(Vector3& v, float s)
{
    v.x *= s;
    v.y *= s;
    v.z *= s;
    return v;
}

// One physics step of a game object.
//! codegen: these two: inline calls, not direct ones -> WRECKER.md#tick
static inline void WreckerStep(GameObject* object, float step)
{
    object->Step(step);
}

// One physics step of the collision model.
static inline void WreckerStepModel(ConstraintMethodCollisionModel* model, float step)
{
    model->Step(step);
}

// Inverts a rigid transform in place (BoundingBoxTreeQuery.h's InvertRigid),
// reading the translation into scalars first as soultree.cpp's InvertRigid
// does.
//! codegen: the translation scalars -> WRECKER.md#tick
static inline void WreckerInvertRigid(WreckerD3DMatrix* m)
{
    float swap;
    swap = m->_12; m->_12 = m->_21; m->_21 = swap;
    swap = m->_13; m->_13 = m->_31; m->_31 = swap;
    swap = m->_23; m->_23 = m->_32; m->_32 = swap;
    float x = m->_41, y = m->_42, z = m->_43;
    Vector3 t;
    t.x = -(x * m->_11 + y * m->_21 + z * m->_31);
    t.y = -(x * m->_12 + y * m->_22 + z * m->_32);
    t.z = -(x * m->_13 + y * m->_23 + z * m->_33);
    m->_41 = t.x;
    m->_42 = t.y;
    m->_43 = t.z;
}

// Rebuilds the rotation rows of a pose from its up and forward rows.
static inline void WreckerOrthonormalize(WreckerD3DMatrix* m)
{
    Vec3 up = Vec3(m->_21, m->_22, m->_23);
    Vec3 forward = Vec3(m->_31, m->_32, m->_33);
    forward = Vec3Normalize(forward);
    Vec3 right = Vec3Normalize(CrossProductCall(up, forward));
    up = CrossProductCall(forward, right);
    m->_11 = right.x;
    m->_12 = right.y;
    m->_13 = right.z;
    m->_14 = 0.0f;
    m->_21 = up.x;
    m->_22 = up.y;
    m->_23 = up.z;
    m->_24 = 0.0f;
    m->_31 = forward.x;
    m->_32 = forward.y;
    m->_33 = forward.z;
    m->_34 = 0.0f;
}

// *out = b * a in the row-vector convention, MatrixMultiply's text (Math3D.h).
//! codegen: both operands by value -> WRECKER.md#tick
static inline void WreckerMatrixProduct(WreckerD3DMatrix* out, WreckerD3DMatrix a, WreckerD3DMatrix b)
{
    out->_11 = a._11 * b._11 + a._21 * b._12 + a._31 * b._13 + a._41 * b._14;
    out->_12 = a._12 * b._11 + a._22 * b._12 + a._32 * b._13 + a._42 * b._14;
    out->_13 = a._13 * b._11 + a._23 * b._12 + a._33 * b._13 + a._43 * b._14;
    out->_14 = a._14 * b._11 + a._24 * b._12 + a._34 * b._13 + a._44 * b._14;
    out->_21 = a._11 * b._21 + a._21 * b._22 + a._31 * b._23 + a._41 * b._24;
    out->_22 = a._12 * b._21 + a._22 * b._22 + a._32 * b._23 + a._42 * b._24;
    out->_23 = a._13 * b._21 + a._23 * b._22 + a._33 * b._23 + a._43 * b._24;
    out->_24 = a._14 * b._21 + a._24 * b._22 + a._34 * b._23 + a._44 * b._24;
    out->_31 = a._11 * b._31 + a._21 * b._32 + a._31 * b._33 + a._41 * b._34;
    out->_32 = a._12 * b._31 + a._22 * b._32 + a._32 * b._33 + a._42 * b._34;
    out->_33 = a._13 * b._31 + a._23 * b._32 + a._33 * b._33 + a._43 * b._34;
    out->_34 = a._14 * b._31 + a._24 * b._32 + a._34 * b._33 + a._44 * b._34;
    out->_41 = a._11 * b._41 + a._21 * b._42 + a._31 * b._43 + a._41 * b._44;
    out->_42 = a._12 * b._41 + a._22 * b._42 + a._32 * b._43 + a._42 * b._44;
    out->_43 = a._13 * b._41 + a._23 * b._42 + a._33 * b._43 + a._43 * b._44;
    out->_44 = a._14 * b._41 + a._24 * b._42 + a._34 * b._43 + a._44 * b._44;
}

// The per-frame update. Out of a wreck the probes ride along with the rider,
// and the pose's linear and angular speed is kept for the start of a
// tumble. In a wreck the gravity
// model, the rigid body and the collision model run in steps of 0.02 seconds
// or a third of the frame; a tumble that hits something blends to a contact
// animation, an animated wreck turns into a tumble half a second before its
// animation ends, and the rider's root follows the wreck node.
//! codegen: the carry-over through inline helpers, the old position through a pointer -> WRECKER.md#tick
int Wrecker::Tick(float frameTime)
{
    GameObject::Tick(frameTime);
    if (wreckState == 0) {
        WreckerStepModel(collisionModel, frameTime);
        if (skipProbeEffects)
            skipProbeEffects = 0;
        else
            EmitProbeEffects(frameTime);
        anyProbeHit = 0;
        PushProbesOutOfBox(frameTime);
        hitCenter = kVec3Zero;
        float touching = 0.0f;
        for (int i = 0; i < collisionModel->probeCount; i++) {
            if (collisionModel->probes[i].hit) {
                probeHits[i] = 1;
                anyProbeHit = 1;
                hitCenter += probePositions[i];
                touching += 1.0f;
            } else {
                probeHits[i] = 0;
            }
        }
        if (anyProbeHit)
            hitCenter *= 1.0f / touching;
        RebuildPoseSteps();
        linearStep = linearStep * (1.0f / frameTime);
        angularStep = angularStep * (1.0f / frameTime);
        poseNode->GetMatrixIn(NULL, reinterpret_cast<Matrix4*>(&lastPose));
    } else {
        if (pendingAnimation && !character->blendActive) {
            character->BlendToMotion(reinterpret_cast<Motion*>(pendingAnimation), 0.5f);
            pendingAnimation = 0;
            if (tumbleStarted == 0 && blendStarted == 0) {
                blendStarted = 1;
            } else {
                carryRiderPose = 1;
                tumbleStarted = 0;
                blendStarted = 0;
            }
        }
        float remaining = frameTime;
        contactThisFrame = 0;
        float step = 0.02f;
        if (frameTime > 0.06f)
            step = frameTime * (1.0f / 3);
        while (remaining > 0.0f) {
            if (remaining < step)
                step = remaining;
            if (wreckState != 1) {
                WreckerStep(gravityModel, step);
                WreckerStep(rigidBody, step);
            }
            if (skipProbeEffects)
                skipProbeEffects = 0;
            else
                EmitProbeEffects(frameTime);
            for (int i = 0; i < collisionModel->probeCount; i++)
                probeHits[i] = collisionModel->probes[i].hit;
            PushProbesOutOfBox(step);
            if (wreckState != 1) {
                Vector3 position;
                rigidBody->node->GetPositionIn(NULL, reinterpret_cast<Vec3*>(&position));
                position += pushImpulse;
                rigidBody->node->SetPositionInFrame(NULL, reinterpret_cast<const Vec3*>(&position));
            }
            WreckerStepModel(collisionModel, step);
            remaining -= step;
        }
        if (collisionModel->hasContact) {
            contactThisFrame = 1;
            hadContact = 1;
            if (wreckState == 2) {
                wreckState = 3;
                pendingAnimation = contactAnimations[(int)(RANDOM_UNIT() * contactAnimationCount)];
            }
        }
        if (wreckState) {
            if (wreckState == 1) {
                Motion* motion = character->currentMotion;
                if ((float)(motion->frameCount - character->currentFrame->frameIndex) / motion->fps < 0.5f) {
                    ContinueAsTumble();
                    RebuildPoseSteps();
                    linearStep = linearStep * (1.0f / frameTime);
                    angularStep = angularStep * (1.0f / frameTime);
                    rigidBody->ResetState();
                    rigidBody->velocity = reinterpret_cast<const Vec3&>(linearStep);
                    rigidBody->prevVelocity = reinterpret_cast<const Vec3&>(linearStep);
                    rigidBody->angularVelocity = rigidBody->node->WorldToLocalDirection(reinterpret_cast<const Vec3&>(angularStep));
                }
            }
            if (blendStarted && !character->blendActive) {
                carryRiderPose = 1;
                blendStarted = 0;
            }
            if (carryRiderPose && poseStepsPending) {
                RebuildPoseSteps();
                linearStep = linearStep * (1.0f / frameTime);
                angularStep = angularStep * (1.0f / frameTime);
                poseStepsPending = 0;
            }
            poseNode->GetMatrixIn(NULL, reinterpret_cast<Matrix4*>(&lastPose));
            character->AdvanceMotionInterpolated(frameTime, 0, NULL);
        }
    }
    if (carryRiderPose) {
        // Carry the rider's root over by the motion of the wreck node since
        // the pose lastPose was taken, then re-orthonormalise its axes.
        WreckerD3DMatrix pose;
        WreckerD3DMatrix relative;
        poseNode->GetMatrixIn(NULL, reinterpret_cast<Matrix4*>(&pose));
        WreckerPoseFrame* frame = &lastPose;
        Vector3 oldPosition = WreckerCopy(frame->position);
        WreckerInvertRigid(&pose);
        WreckerMatrixProduct(&relative, *(WreckerD3DMatrix*)frame, pose);
        character->modelNode->GetMatrixIn(NULL, reinterpret_cast<Matrix4*>(&pose));
        WreckerMatrixProduct(&pose, relative, pose);
        WreckerOrthonormalize(&pose);
        character->modelNode->SetMatrixIn(NULL, reinterpret_cast<Matrix4*>(&pose));
        Vector3 position;
        poseNode->GetPositionIn(NULL, reinterpret_cast<Vec3*>(&position));
        Vector3 delta = WreckerSubtractValue(oldPosition, position);
        character->modelNode->SetPositionIn(NULL, reinterpret_cast<const Vec3*>(&delta));
        carryRiderPose = 0;
    }
    UpdateInertia();
    return 1;
}

// a x b.
//! codegen: the first product parenthesised -> WRECKER.md#helpers
inline Vector3 WreckerCross(const Vector3& a, const Vector3& b)
{
    Vector3 r;
    r.x = (a.y * b.z) - (a.z * b.y);
    r.y = (a.z * b.x) - a.x * b.z;
    r.z = (a.x * b.y) - a.y * b.x;
    return r;
}

// The scale, constructor, dot product and sum that SprayContactParticles and
// PushProbesOutOfBox call.
//! codegen: these four declared only: retail calls the out-of-line copies -> WRECKER.md#helpers
Vector3 Vec3ScaleCall(const Vector3& v, float scale);
struct WreckerVec3Call : Vector3 {
    WreckerVec3Call(float x_, float y_, float z_);
};
float WreckerDotCall(const Vector3* a, const Vector3* b);
Vector3* WreckerAddCall(Vector3* out, const Vector3* a, const Vector3* b);

// |v|, exact for unit vectors.
static inline float WreckerLength(Vector3 v)
{
    float squared = v.z * v.z + (v.x * v.x + v.y * v.y);
    if (squared == 1.0f)
        return 1.0f;
    return FastSqrt(squared);
}

// v * s.
//! codegen: the constructor called out of line -> WRECKER.md#helpers
static inline Vector3 WreckerScaleCtorCall(const Vector3& v, float s)
{
    return WreckerVec3Call(v.x * s, v.y * s, v.z * s);
}

// v / |v|, unchanged for a unit vector: the first scales in place, the
// second calls the scale.
//! codegen: these two: the dot product called out of line -> WRECKER.md#helpers
static inline Vector3 WreckerNormalizeFirst(const Vector3& v)
{
    float squared = WreckerDotCall(&v, &v);
    if (squared == 1.0f)
        return v;
    return WreckerScaleCtorCall(v, FastInvSqrt(squared));
}
static inline Vector3 WreckerNormalizeTail(const Vector3& v)
{
    float squared = WreckerDotCall(&v, &v);
    if (squared == 1.0f)
        return v;
    float inv = FastInvSqrt(squared);
    return Vec3ScaleCall(v, inv);
}

// a + b.
//! codegen: the constructor called out of line -> WRECKER.md#helpers
static inline Vector3 WreckerAddCtorCall(const Vector3& a, const Vector3& b)
{
    return WreckerVec3Call(a.x + b.x, a.y + b.y, a.z + b.z);
}

// The next free particle of the manager's table.
#define WRECKER_NEXT_PARTICLE() (particles->particles[particles->activeCount])
// The current entry of the random table, and the advance that wraps at 256.
#define WRECKER_RANDOM_TABLE() (randomTable[randomIndex])
#define WRECKER_ADVANCE_RANDOM() if (++randomIndex == 256) randomIndex = 0

// Sprays contact particles along a probe's slide from `from` to `to`. Their
// velocity is the wreck's (or the rigid body's) velocity plus a sideways
// jitter, plus the remaining gravity drift of the frame; frameTime * 200
// particles are emitted per frame.
//! codegen: the free-slot index read into a local -> WRECKER.md#spraycontactparticles
void Wrecker::SprayContactParticles(Vector3 from, Vector3 to, Vector3 normal, float frameTime)
{
    Vector3 delta = to - from;
    Vector3 velocity;
    if (wreckState == 0)
        velocity = linearStep;
    else
        velocity = reinterpret_cast<const Vector3&>(rigidBody->velocity);
    float speed = WreckerLength(velocity);
    if (speed < 1.0f)
        return;
    Vector3 scaled = WreckerNormalizeFirst(velocity) * (speed + 2.0f);
    Vector3 side = WreckerNormalizeTail(WreckerCross(scaled, Vector3(0.0f, 1.0f, 0.0f)));
    Vector3 spread = side * 0.5f * speed;
    float count = frameTime * 200.0f;
    float inv = 1.0f / count;
    Vector3 step = delta * inv;                           // the step per particle
    // The gravity drift per particle.
    Vector3 dirStep = WreckerScaleCtorCall(WreckerScaleCtorCall(reinterpret_cast<const Vector3&>(particles->gravity), frameTime), inv);
    for (int i = 0; i < count; i++) {
        int slot = particles->activeCount;
        if (slot != 1000) {
            particles->particles[slot]->age = 0.0f;
            Vector3 along = WreckerScaleCtorCall(step, (float)i);
            reinterpret_cast<Vector3&>(WRECKER_NEXT_PARTICLE()->position) = WreckerAddCtorCall(along, from);
            WRECKER_NEXT_PARTICLE()->frame = sprayFrame;
            WRECKER_NEXT_PARTICLE()->size = WRECKER_RANDOM_TABLE() * 0.15f;
            WRECKER_NEXT_PARTICLE()->growth = WRECKER_RANDOM_TABLE() * 0.3f;
            WRECKER_ADVANCE_RANDOM();
            WRECKER_NEXT_PARTICLE()->lifetime = 375.0f;
            float jitter = WRECKER_RANDOM_TABLE() * 2.0f - 1.0f;
            WRECKER_ADVANCE_RANDOM();
            Vector3 drift = WreckerScaleCtorCall(dirStep, count - (float)i);
            Vector3 sideways = WreckerScaleCtorCall(spread, jitter);
            Vector3 sum = WreckerAddCtorCall(sideways, scaled);
            Vector3 result;
            reinterpret_cast<Vector3&>(WRECKER_NEXT_PARTICLE()->velocity) = *WreckerAddCall(&result, &sum, &drift);
            WRECKER_NEXT_PARTICLE()->flags = 0x14;
            particles->activeCount++;
        }
        if (++sprayFrame >= 0x2d)
            sprayFrame = 0x1d;
    }
}


// Division by a scalar through the reciprocal.
//! codegen: the reciprocal product inside the operator -> WRECKER.md#emitprobetrail
inline Vector3 operator/(const Vector3& v, float s)
{
    return v * (1.0f / s);
}

// Emits a trail of particles along a probe's movement.
//! codegen: the squared length as (y*y + x*x) + z*z -> WRECKER.md#emitprobetrail
void Wrecker::EmitProbeTrail(Vector3 from, Vector3 to, float frameTime)
{
    Vector3 delta = to - from;
    float lengthSq = (delta.y * delta.y + delta.x * delta.x) + delta.z * delta.z;
    float length = lengthSq == 1.0f ? 1.0f : FastSqrt(lengthSq);
    float speed = length / frameTime;
    if (speed < 0.5f)
        return;
    speed *= 0.013333f;
    if (wreckState) {
        if (speed < 1.5f)
            speed = 1.5f;
        else if (speed > 2.0f)
            speed = 2.0f;
    } else {
        if (speed < 0.25f)
            speed = 0.25f;
        else if (speed > 2.0f)
            speed = 2.0f;
    }
    float lifetime = speed * 2000.0f;
    if (lifetime < 500.0f)
        lifetime = 500.0f;
    else if (lifetime > 1000.0f)
        lifetime = 1000.0f;
    int count = (int)(length / (speed * 0.6f));
    if (!count)
        count = 1;
    float age = lifetime * 0.25f;
    Vector3 step = delta / (float)count;
    for (int i = 0; i < count; i++) {
        Vector3 position = from + step * (float)i;
        particles->AddParticle(age, reinterpret_cast<const ParticleVec3*>(&position), trailFrame, speed, lifetime,
                               speed + speed, 10, 0xffffff);
        if (++trailFrame >= 13)
            trailFrame = 0;
    }
}

void Wrecker::EmitProbeEffects(float frameTime)
{
    for (int i = 0; i < collisionModel->probeCount; i++) {
        if (collisionModel->probes[i].hit) {
            Vector3 point = reinterpret_cast<const Vector3&>(reinterpret_cast<SoultreeObject*>(collisionModel->probes[i].node)->LocalToWorldPoint(
                reinterpret_cast<const Vec3&>(collisionModel->probes[i].localPoint)));
            EmitProbeTrail(probePositions[i], point, frameTime);
            SprayContactParticles(probePositions[i], point, reinterpret_cast<const Vector3&>(collisionModel->probes[i].normal), frameTime);
        }
    }
}

void Wrecker::UpdateInertia()
{
    Vector3 size;
    character->modelNode->GetSubtreeBounds(&rigidBody->centerOfMass, reinterpret_cast<Vec3*>(&size));
    rigidBody->inertia(0, 0) = (size.y * size.y + size.z * size.z) * inertiaFactor;
    rigidBody->inertia(1, 1) = (size.x * size.x + size.z * size.z) * inertiaFactor;
    rigidBody->inertia(2, 2) = (size.x * size.x + size.y * size.y) * inertiaFactor;
    rigidBody->invInertia(0, 0) = 1.0f / rigidBody->inertia(0, 0);
    rigidBody->invInertia(1, 1) = 1.0f / rigidBody->inertia(1, 1);
    rigidBody->invInertia(2, 2) = 1.0f / rigidBody->inertia(2, 2);
}

void Wrecker::StartAnimatedWreck(int index)
{
    collisionModel->shapeCollisionEnabled = 1;
    collisionModel->SnapPlacement();
    collisionModel->Enable();
    collisionModel->collisionEnabled = 1;
    collisionModel->collidable = 1;
    collisionModel->applyImpulses = 1;
    character->SetMotion(reinterpret_cast<Motion*>(indexedAnimations[index]));
    wreckState = 1;
    rigidBody->isEnabled = 0;
    rigidBody->ResetState();
    rigidBody->angularVelocity = Vec3(0.0f, 0.0f, 0.0f);
    rigidBody->velocity = Vec3(0.0f, 0.0f, 0.0f);
    hadContact = 0;
}

void Wrecker::StartTumble()
{
    collisionModel->shapeCollisionEnabled = 1;
    collisionModel->SnapPlacement();
    collisionModel->Enable();
    collisionModel->collisionEnabled = 1;
    collisionModel->collidable = 1;
    collisionModel->applyImpulses = 1;
    wreckState = 2;
    character->BlendToMotion(reinterpret_cast<Motion*>(randomAnimations[(int)(RANDOM_UNIT() * randomAnimationCount)]), 0.5f);
    blendStarted = 1;
    poseStepsPending = 1;
    rigidBody->isEnabled = 1;
    rigidBody->ResetState();
    rigidBody->velocity = reinterpret_cast<const Vec3&>(linearStep);
    rigidBody->prevVelocity = reinterpret_cast<const Vec3&>(linearStep);
    rigidBody->angularVelocity = rigidBody->node->WorldToLocalDirection(reinterpret_cast<const Vec3&>(angularStep));
    for (int i = 0; i < collisionModel->probeCount; i++)
        probePositions[i] = Vector3(0.0f, 0.0f, 0.0f);
    hadContact = 0;
    tumbleStarted = 1;
}

void Wrecker::ContinueAsTumble()
{
    wreckState = 2;
    pendingAnimation = randomAnimations[(int)(RANDOM_UNIT() * randomAnimationCount)];
    if (!character->blendActive) {
        character->BlendToMotion(reinterpret_cast<Motion*>(pendingAnimation), 0.5f);
        pendingAnimation = 0;
        if (blendStarted) {
            carryRiderPose = 1;
            tumbleStarted = 0;
            blendStarted = 0;
        } else {
            blendStarted = 1;
        }
    }
    rigidBody->isEnabled = 1;
    for (int i = 0; i < collisionModel->probeCount; i++)
        probePositions[i] = Vector3(0.0f, 0.0f, 0.0f);
    poseStepsPending = 1;
}

// Rebuilds the wreck pose's linear (linearStep) and angular
// (angularStep) step from the node's frame.
//! codegen: the references target and up -> WRECKER.md#rebuildposesteps
void Wrecker::RebuildPoseSteps()
{
    WreckerPoseFrame pose;
    linearStep = WreckerCopy(lastPose.position);
    poseNode->GetMatrixIn(NULL, reinterpret_cast<Matrix4*>(&pose));
    linearStep = pose.position - linearStep;
    Vector3 forward = WreckerCopy(lastPose.forward);
    const Vector3& target = pose.forward;
    const Vector3& up = lastPose.up;
    float upX = up.x;
    float upY = up.y;
    float upZ = up.z;
    if (upX == pose.up.x && upY == pose.up.y && upZ == pose.up.z) {
        if (forward.x == target.x && forward.y == target.y && forward.z == target.z)
            angularStep = Vector3(0.0f, 0.0f, 0.0f);
        else
            angularStep = WreckerCross(forward, pose.forward);
    } else {
        angularStep = WreckerCross(Vector3(upX, upY, upZ), pose.up);
    }
    {
        Vector3 scaled;
        angularStep = *reinterpret_cast<Vector3*>(Vec3ScaleCall(reinterpret_cast<Vec3*>(&scaled),
            reinterpret_cast<const Vec3*>(&angularStep), 1.0f));
    }
}

void Wrecker::EndWreck()
{
    if (wreckState) {
        for (int i = 0; i < ignoreObjectCount; i++) {
            collisionModel->AddIgnoredOwner(ignoreObjects[i]);
            ignoreObjects[i]->AddIgnoredOwner(collisionModel);
        }
        wreckState = 0;
        rigidBody->isEnabled = 0;
        collisionModel->shapeCollisionEnabled = 0;
        collisionModel->collisionEnabled = 0;
        collisionModel->collidable = 0;
        collisionModel->applyImpulses = 0;
        collisionModel->hasContact = 0;
        g_collisionQuadTree->Remove(collisionModel, collisionModel->quadtreeCell);
        pendingAnimation = 0;
        skipProbeEffects = 1;
        character->modelNode->ResetMatrices();
        character->ApplyFullPoseList(&character->poseList, NULL);
        UpdateInertia();
    }
}

// Draws and takes key presses as any game object does.
//! retail-quirk: these two: overrides that only pass on to GameObject -> WRECKER.md#render3d-and-oncontrolpress
int Wrecker::Render3D()
{
    return GameObject::Render3D();
}

int Wrecker::OnControlPress(ControlEvent* event, InputButtonState* entry)
{
    return GameObject::OnControlPress(event, entry);
}

void Wrecker::SetPushBox(SoultreeObject* frame, Vector3 center, Vector3 halfExtents)
{
    boxCenter = center;
    boxHalfExtents = halfExtents;
    boxFrame = frame;
}

void Wrecker::AddProbe(Vector3 offset, int bone)
{
    collisionModel->AddProbePoint(reinterpret_cast<const Vec3&>(offset), reinterpret_cast<SoultreeObject*>(bone));
    probePositions = (Vector3*)DebugRealloc(probePositions, collisionModel->probeCount * sizeof(Vector3), __FILE__, 776);
    probePositions[collisionModel->probeCount - 1] = Vector3(0.0f, 0.0f, 0.0f);
    probeHits = (int*)DebugRealloc(probeHits, collisionModel->probeCount * 4, __FILE__, 779);
    probeHits[collisionModel->probeCount - 1] = 0;
}

// Clips a probe against the box along one axis.
//! codegen: the sums written out = out + (extent - p) -> WRECKER.md#pushprobesoutofbox
static inline void WreckerClipAxis(float p, float extent, float previous, float& out, float& outPrevious)
{
    if (p >= 0.0f) {
        if (p < extent) {
            if (p < previous)
                outPrevious = outPrevious + (previous - p);
            out = out + (extent - p);
        }
    } else {
        if (-extent > p) {
            if (p > previous)
                outPrevious = outPrevious + (previous - p);
            out = out + (extent - p);
        }
    }
}

// Pushes the probes back out of the box boxCenter/boxHalfExtents and turns
// the mean push into pushImpulse. The x-axis clip reads the previous
// position's y.
//! nonmatching -> WRECKER.md#pushprobesoutofbox
void Wrecker::PushProbesOutOfBox(float frameTime)
{
    Vector3 previousSum = Vector3(0.0f, 0.0f, 0.0f);
    Vector3 sum = Vector3(0.0f, 0.0f, 0.0f);
    int hits = 0;
    for (int i = 0; i < collisionModel->probeCount; i++) {
        Vector3 point = reinterpret_cast<const Vector3&>(reinterpret_cast<SoultreeObject*>(collisionModel->probes[i].node)->LocalToWorldPoint(
            reinterpret_cast<const Vec3&>(collisionModel->probes[i].localPoint)));
        probePositions[i] = point;
        point = reinterpret_cast<const Vector3&>(
                    boxFrame->WorldToLocalPoint(reinterpret_cast<const Vec3&>(point))) - boxCenter;
        if (fabs(point.x) < boxHalfExtents.x && fabs(point.y) < boxHalfExtents.y
            && fabs(point.z) < boxHalfExtents.z) {
            Vector3 push = Vector3(0.0f, 0.0f, 0.0f);
            Vector3 previousPush = Vector3(0.0f, 0.0f, 0.0f);
            WreckerClipAxis(point.x, boxHalfExtents.x, probePositions[i].y, push.x, previousPush.x);
            WreckerClipAxis(point.y, boxHalfExtents.y, probePositions[i].y, push.y, previousPush.y);
            WreckerClipAxis(point.z, boxHalfExtents.z, probePositions[i].z, push.z, previousPush.z);
            if (push.x != 0.0f || push.y != boxHalfExtents.y || push.z != boxHalfExtents.z) {
                sum += push;
                hits++;
            }
            if (previousPush.x != 0.0f || previousPush.y != boxHalfExtents.y || previousPush.z != boxHalfExtents.z)
                previousSum += previousPush;
        }
    }
    if (hits)
        sum = sum / hits;
    pushImpulse = Vec3ScaleCall(WreckerScaleCtorCall(sum, pushScale), frameTime);
}
