// SoultreePhysicsMethods.cpp
//
// The small virtuals of SoultreePhysicsBaseObject: tests of the body's state,
// the hooks the derived bodies fill in, and the body-axis helpers.
#include <math.h>
#include <string.h>
#include "SoultreePhysicsBaseObject.h"
#include "SoultreePhysicsCallees.h"
#include "SoultreePhysicsContact.h"

int SoultreePhysicsBaseObject::IsAtBaseWeight()
{
    if (totalWeight == baseWeight)
        return 1;
    return 0;
}

int SoultreePhysicsBaseObject::ShouldUpdateShadowLight()
{
    return staggerCounter == staggerPhase;
}

void SoultreePhysicsBaseObject::UpdateSlideEffect(SoultreeAttachment* attachment)
{
}

void SoultreePhysicsBaseObject::OnPhysicsStep()
{
}

// Compares its argument with zero.
int SoultreePhysicsBaseObject::ShouldRefreshContacts(int value)
{
    return value == 0;
}

int SoultreePhysicsBaseObject::ShouldEmitMovingEffects()
{
    return !airborne && linearSpeed >= 1.0f;
}

int SoultreePhysicsBaseObject::ShouldRestartSteamEffect()
{
    return 0;
}

float SoultreePhysicsBaseObject::EffectiveLoadWeight()
{
    if (IsAtBaseWeight())
        return 0.0f;
    return loadWeight;
}

void SoultreePhysicsBaseObject::LoadBodyAxes()
{
    sceneNode->GetAxesIn(NULL, &bodyForward, &bodyUp);
}

// Stores the body axes in the scene node.
void SoultreePhysicsBaseObject::StoreBodyAxes(int orthogonalize, int keepZ)
{
    sceneNode->SetAxesIn(NULL, &bodyForward, &bodyUp, orthogonalize, keepZ);
}

// Sets the body upright: a forward axis that points straight up or down turns
// into the up axis (reversed), up becomes the world's up, forward is
// flattened, and StoreBodyAxes and LoadBodyAxes square the axes up again. The
// pose angles and their saved copies start over.
void SoultreePhysicsBaseObject::ResetBodyOrientation()
{
    if (bodyForward.x == 0.0f && bodyForward.z == 0.0f) {
        float s = (bodyForward.y >= 0.0f) ? -1.0f : 1.0f;
        bodyForward = s * bodyUp;
    }
    bodyUp = kVec3YAxis;
    bodyForward.y = 0.0f;
    StoreBodyAxes(1, 0);
    LoadBodyAxes();
    bodyRoll = 0.0f;
    bodyPitch = 0.0f;
    bodySinRoll = 0.0f;
    bodyCosRoll = 1.0f;
    savedForward = bodyForward;
    savedUp = bodyUp;
    bodySinPitch = 0.0f;
    bodyCosPitch = 1.0f;
    savedPitch = 0.0f;
    savedRoll = 0.0f;
    savedYaw = bodyYaw;
    savedSinRoll = 0.0f;
    savedCosRoll = 1.0f;
    savedCosPitch = 1.0f;
    savedSinPitch = 0.0f;
}

int SoultreePhysicsBaseObject::ClassifyOutOfBounds(int value)
{
    return 0;
}
