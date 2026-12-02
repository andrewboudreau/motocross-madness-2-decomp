// Krusty3DObjects.cpp -- reconstruction of part of
// D:\aardvark\VC\krusty2\Krusty3DObjects.cpp. See Krusty3DObjects.h and
// docs/KRUSTY3DOBJECTS.md.

#include "../krusty2/broadphase/Terrain.h"
#include "BikeRaceCore.h"
#include "BikeRace.h"
#include "../krusty2/vehicle/KrustyBikeCore.h"
#include "../krusty2/tire/Tire.h"
#include "RaceView.h"
#include "TrackGame.h"
#include "Krusty3DObjects.h"
#include "KrustyBikeCamera.h"
#include "RaceGateEvent.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "ControlInterface.h"
#include "DebugAlloc.h"
#include "TextureMap.h"
#include "ResourceEntry.h"
#include "InputModifier.h"
#include "RaceMode.h"
#include "DIKeyCodes.h"
#include "../krusty2/math/FloatToIntFistp.h"

// Per-TU vector constants: Krusty3DObjects.cpp's four dynamic initializers
// (.CRT$XCU 0x00566260..0x0056626c, code 0x0048d640..0x0048d77b) build
// (0,0,0), (1,0,0), (0,1,0) and (0,0,1) into 0x0067c308, 0x0067c318,
// 0x0067c328 and 0x0067c2f8. Only this file's code reads them (the zero
// vector from 0x0048a986, 0x0048b837, 0x0048c97e, 0x0048d48e; the y axis
// from 0x0048b3d7 .. 0x0048cf9b).
static const Vector3 kVec3Zero = Vector3(0.0f, 0.0f, 0.0f);
static const Vector3 kVec3XAxis = Vector3(1.0f, 0.0f, 0.0f);
static const Vector3 kVec3YAxis = Vector3(0.0f, 1.0f, 0.0f);
static const Vector3 kVec3ZAxis = Vector3(0.0f, 0.0f, 1.0f);

static inline Vector3 operator-(const Vector3& a, const Vector3& b) {
    return Vector3(a.x - b.x, a.y - b.y, a.z - b.z);
}

static inline Vector3 operator+(const Vector3& a, const Vector3& b) {
    return Vector3(a.x + b.x, a.y + b.y, a.z + b.z);
}

static inline Vector3& operator*=(Vector3& v, float s) {
    v.x *= s;
    v.y *= s;
    v.z *= s;
    return v;
}

// Scales `v` to unit length; the zero vector stays zero.
static inline void Normalize(Vector3& v) {
    float squared = v.z * v.z + (v.x * v.x + v.y * v.y);
    if (squared == 0.0f)
        v = kVec3Zero;
    else
        v *= FastInvSqrt(squared);
}

// ---------------------------------------------------------------- RunwayLights

// 0x0048a5b0
RunwayLights::RunwayLights(int flags) : GameObject(flags) {
    for (int i = 0; i < 5; i++)
        lightModels[i] = 0;
    trackedRacer = 0;
    blinkTimer = 0;
}

// 0x0048a600
RunwayLights* RunwayLights::SetupLights(void* context, const LightManager* lights, const TextureContext* textures,
                                        Terrain* terrain) {
    char name[0x104];

    GameObject::SetRenderContext(context);
    groundTerrain = terrain;
    sprintf(name, "%s\\%s", "Res", "pointer.slt");
    int i = 0;
    Vector3 position(0.0f, 0.0f, 0.0f);
    for (; i < 5; i++) {
        lightModels[i] = (new (__FILE__, 0x40) ArcadeObject(1))
                            ->Create(context, lights, textures, name, position, 0, 0, 2.0f, 0.5f, 0.5f, 0);
        if (!AppendChild(lightModels[i], -1)) {
            Release();
            return 0;
        }
        lightModels[i]->isVisible = 0;
    }
    return this;
}

// 0x0048a760
int RunwayLights::Tick(float frameTime) {
    GameObject::Tick(frameTime);
    if (!trackedRacer)
        return 1;
    for (int i = 0; i < 5; i++)
        lightModels[i]->isVisible = 0;
    if (trackedRacer->hasFinished)
        return 1;
    blinkTimer += frameTime;
    if (blinkTimer > 1.375f)
        blinkTimer = 0;
    if (trackedRacer->onTrack)
        return 1;
    Vector3 direction;
    Vector3 position;
    Vector3 next;
    if (trackedRacer->race->raceTrack) {
        trackedRacer->race->raceTrack->PointAt(trackedRacer->statusNode->placedPos, (Vec3*)&position);
        trackedRacer->race->raceTrack->PointAt(trackedRacer->statusNode->progressPos, (Vec3*)&next);
        direction = position - next;
    } else {
        position = *(Vector3*)&trackedRacer->respawnPosition;
        next = *(Vector3*)&trackedRacer->respawnPosition;
        direction = *(Vector3*)&trackedRacer->respawnHeading;
    }
    if (direction.x == 0.0f && direction.z == 0.0f) {
        position = *(Vector3*)&trackedRacer->respawnPosition;
        next = *(Vector3*)&trackedRacer->respawnPosition;
        direction = *(Vector3*)&trackedRacer->respawnHeading;
    } else {
        Normalize(direction);
    }
    if (blinkTimer > 1.125f)
        lightModels[0]->isVisible = 1;
    else if (blinkTimer > 0.875f)
        lightModels[1]->isVisible = 1;
    else if (blinkTimer > 0.625f)
        lightModels[2]->isVisible = 1;
    else if (blinkTimer > 0.375f)
        lightModels[3]->isVisible = 1;
    else if (blinkTimer > 0.125f)
        lightModels[4]->isVisible = 1;
    Vector3 point;
    Vector3 normal;
    point = position + direction * 6.0f;
    groundTerrain->QueryGround(reinterpret_cast<Vec3*>(&point), reinterpret_cast<Vec3*>(&normal), 0, 0);
    point.y += 4.0f;
    lightModels[0]->SetPosition(&point);
    lightModels[0]->SetAxes(&direction, &normal, 1, 0);
    point = position + direction * 3.0f;
    groundTerrain->QueryGround(reinterpret_cast<Vec3*>(&point), reinterpret_cast<Vec3*>(&normal), 0, 0);
    point.y += 4.0f;
    lightModels[1]->SetPosition(&point);
    lightModels[1]->SetAxes(&direction, &normal, 1, 0);
    point = position;
    groundTerrain->QueryGround(reinterpret_cast<Vec3*>(&point), reinterpret_cast<Vec3*>(&normal), 0, 0);
    point.y += 4.0f;
    lightModels[2]->SetPosition(&point);
    lightModels[2]->SetAxes(&direction, &normal, 1, 0);
    point = position - direction * 3.0f;
    groundTerrain->QueryGround(reinterpret_cast<Vec3*>(&point), reinterpret_cast<Vec3*>(&normal), 0, 0);
    point.y += 4.0f;
    lightModels[3]->SetPosition(&point);
    lightModels[3]->SetAxes(&direction, &normal, 1, 0);
    point = position - direction * 6.0f;
    groundTerrain->QueryGround(reinterpret_cast<Vec3*>(&point), reinterpret_cast<Vec3*>(&normal), 0, 0);
    point.y += 4.0f;
    lightModels[4]->SetPosition(&point);
    lightModels[4]->SetAxes(&direction, &normal, 1, 0);
    return 1;
}

// 0x0048ad50
void RunwayLights::SetRacer(KrustyBike* racer) {
    trackedRacer = racer;
}

// ------------------------------------------------------------------- VisualCue

// 0x0048ad60
VisualCue::VisualCue(int flags) : ArcadeObject(flags) {
    cueView = 0;
    cycleCues = 0;
    skippedRacer = 0;
    currentRacer = 0;
    reportedRacer = -1;
    cueRacerCount = 0;
    groundTerrain = 0;
    for (int i = 0; i < 11; i++)
        cueRacers[i] = 0;
}

// 0x0048adf0
VisualCue* VisualCue::LoadVisualCue(void* context, const LightManager* lights, const TextureContext* textures, Terrain* terrain,
                                    Vector3 position, BikeRace* view, int pixels,
                                    Camera* camera, float size, float screenXFraction,
                                    float screenYFraction) {
    char name[0x104];

    if (pixels && camera && screenXFraction != 0.0f && screenYFraction != 0.0f) {
        sprintf(name, "%s\\%s", "Res", "viscue.slt");
        if (ArcadeObject::Create(context, lights, textures, name, position, pixels, camera, size,
                                 screenXFraction, screenYFraction, 0)) {
            cueView = view;
            builtFieldOfView = 0;
            groundTerrain = terrain;
            return this;
        }
    }
    Release();
    return 0;
}

// 0x0048af20
void VisualCue::CollectRacers(BikeRace* view) {
    int iterator;
    KrustyBike* racer;

    cueRacerCount = 0;
    iterator = 0;
    cueView = view;
    while ((racer = cueView->NextBike(&iterator)) != 0) {
        cueRacers[cueRacerCount] = racer;
        cueRacerCount++;
    }
    if (cueRacerCount)
        currentRacer++;
}

// 0x0048afa0
int VisualCue::OnControlPress(ControlEvent* event, InputButtonState* entry) {
    int active = 0;
    for (int i = 0; i < cueRacerCount; i++)
        if (cueRacers[i]->isEnabled)
            active++;
    if (TestInputEvent(DIK_T, 0, event, kModifierNone) && !cueView->chatOpen &&
        cueView->isRacing && active > 1) {
        cycleCues = 1 - cycleCues;
        return 1;
    }
    if (TestInputEvent(DIK_INSERT, 0, event, kModifierNone)) {
        if (++currentRacer >= active)
            currentRacer = 0;
        if (currentRacer == skippedRacer) {
            if (++currentRacer >= active)
                currentRacer = 0;
        }
        return 1;
    }
    if (TestInputEvent(DIK_DELETE, 0, event, kModifierNone)) {
        if (--currentRacer < 0)
            currentRacer = active - 1;
        if (currentRacer == skippedRacer) {
            if (--currentRacer < 0)
                currentRacer = active - 1;
        }
        return 1;
    }
    return 0;
}

#define UNKNOWN_DEGREES_TO_RADIANS(degrees) ((degrees) * 0.01745329f)

// Places the cue at its screen position in front of the camera, rebuilding
// the screen offsets when the field of view changed. The view direction goes
// into the caller's `direction`, which then holds the direction to the target;
// the cue position is the caller's function-scope `position` (retail keeps it
// in the frame slot below `direction`). The scalar-first `viewDistance *
// direction` and `screenOffsetY * up` and the direct screenX/screenY reads are
// read off the x87 operand order (fld t.y; fadd pos.y, faddp, fld 0.5; fsub).
#define UNKNOWN_PLACE_CUE() \
    { \
    direction.x = arcadeView->viewMatrix.m[0][2]; \
    direction.y = arcadeView->viewMatrix.m[1][2]; \
    direction.z = arcadeView->viewMatrix.m[2][2]; \
    Vector3 up = Vector3(arcadeView->viewMatrix.m[0][1], arcadeView->viewMatrix.m[1][1], arcadeView->viewMatrix.m[2][1]); \
    Vector3 right = Vector3(arcadeView->viewMatrix.m[0][0], arcadeView->viewMatrix.m[1][0], arcadeView->viewMatrix.m[2][0]); \
    if (arcadeView->fieldOfView != builtFieldOfView) { \
        builtFieldOfView = arcadeView->fieldOfView; \
        float half = (float)tan(UNKNOWN_DEGREES_TO_RADIANS(builtFieldOfView * 0.5f)) * viewDistance; \
        screenOffsetX = (screenX - 0.5f) * half * 2.0f; \
        screenOffsetY = (0.5f - screenY) * arcadeView->heightWidthRatio * half * 2.0f; \
        modelScale = targetPixels * viewDistance / (arcadeView->focalLength * modelSize); \
    } \
    position = arcadeView->eyePosition; \
    position += viewDistance * direction; \
    position += right * screenOffsetX; \
    position += screenOffsetY * up; \
    SetPosition(&position); \
    }

// 0x0048b100. Not exact (268 of 2796 bytes, 2800 compiled), register
// allocation only: VC6 caches 0 in ebx so it can test `hasFinished` with
// `cmp byte ptr [..], bl`, where retail caches 0 in edi and tests through cl
// (and uses ebp, not ebx, for the PointAt copy). Diagnostic: with that one
// test replaced by `== 2` this body gives 2735 of 2796 bytes, retail's three
// hide epilogues and its tail merges; docs/KRUSTY3DOBJECTS.md forms tried.
// Places the cue in front of the camera by event type (TrackGame +0x2d74,
// jump table 0x0048bbec) and turns it toward the followed racer, the next
// gate, the selected racer or the free camera's target.
int VisualCue::Tick(float frameTime) {
    float scale;
    Vector3 direction;
    Vector3 position;

    if (!ArcadeObject::Tick(frameTime))
        return 1;
    if (!cycleCues) {
        if (((RenderTarget*)renderContext)->currentCamera != arcadeView ||
            (KrustyBike*)cueView->raceCamera->bike != cueView->localRacer || !cueView->localRacer ||
            cueView->localRacer->hasFinished) {
            isVisible = 0;
            return 1;
        }
    }
    switch (g_TrackGame->mode.raceSettings.eventType) {
    case kEventNationals:
    case kEventSupercross: {
        if (cueView->raceTrack) {
            if (cueView->localRacer->onTrack) {
                isVisible = 0;
                return 1;
            }
            isVisible = 1;
            UNKNOWN_PLACE_CUE();
            Vector3 target;
            if (cueView->raceTrack)
                cueView->raceTrack->PointAt(cueView->localRacer->statusNode->progressPos, (Vec3*)&target);
            else
                target = *(Vector3*)&cueView->localRacer->respawnPosition;
            groundTerrain->QueryGround(reinterpret_cast<Vec3*>(&target), 0, 0, 0);
            direction = target - arcadeView->eyePosition;
            SetAxes(&direction, &kVec3YAxis, 1, 1);
            scale = modelScale;
            arcadeModel->Scale(scale, scale, scale);
            return 1;
        }
        isVisible = 0;
        return 1;
    }
    case kEventBaja:
    case kEventEnduro: {
        UNKNOWN_PLACE_CUE();
        KrustyBike* ref = g_TrackGame->bajaEnduroEvent->raceView->raceCamera->krustyBike;
        if (!ref)
            return 1;
        direction =
            ((RaceGateEvent*)g_TrackGame->bajaEnduroEvent)->gateSources[ref->lapGate].center - arcadeView->eyePosition;
        SetAxes(&direction, &kVec3YAxis, 1, 1);
        scale = modelScale;
        break;
    }
    case kEventStunt: {
        if (!cycleCues || cueRacerCount <= 1)
            { isVisible = 0; return 1; }
        isVisible = 1;
        UNKNOWN_PLACE_CUE();
        Vector3 target = kVec3Zero;
        for (int i = 0; i < cueRacerCount; i++) {
            if (currentRacer == i) {
                target.x = cueRacers[i]->position.x;
                target.y = cueRacers[i]->position.y;
                target.z = cueRacers[i]->position.z;
                break;
            }
        }
        direction = target - arcadeView->eyePosition;
        SetAxes(&direction, &kVec3YAxis, 1, 1);
        scale = modelScale;
        arcadeModel->Scale(scale, scale, scale);
        return 1;
    }
    case kEventTag: {
        UNKNOWN_PLACE_CUE();
        if (g_TrackGame->mode.raceSettings.tagBall) {
            Vector3 target;
            ((SoultreeObject*)g_TrackGame->tagEvent->ball->sceneObject)->GetPosition((Vec3*)&target);
            direction = target - arcadeView->eyePosition;
            SetAxes(&direction, &kVec3YAxis, 1, 1);
            scale = modelScale;
        } else {
            KrustyBike* followed = 0;
            if (g_TrackGame->tagEvent->raceCamera->isEnabled)
                followed = ((KrustyBikeCamera*)g_TrackGame->tagEvent->raceCamera)->krustyBike;
            if (!g_TrackGame->tagEvent->followedRacer)
                return 1;
            if (followed == g_TrackGame->tagEvent->followedRacer)
                { isVisible = 0; return 1; }
            direction = *(Vector3*)&g_TrackGame->tagEvent->followedRacer->position - arcadeView->eyePosition;
            SetAxes(&direction, &kVec3YAxis, 1, 1);
            scale = modelScale;
        }
        break;
    }
    default:
        return 1;
    }
    arcadeModel->Scale(scale, scale, scale);
    isVisible = 1;
    return 1;
}

// 0x0048bc10
int VisualCue::Render3D() {
    if (isVisible)
        return ArcadeObject::Render3D();
    return 1;
}

// 0x0048bc30
int VisualCue::NextCueIndex() {
    if (reportedRacer != currentRacer) {
        reportedRacer = currentRacer;
        return currentRacer;
    }
    if (currentRacer == skippedRacer) {
        if (++currentRacer >= cueRacerCount)
            currentRacer = 0;
        reportedRacer = currentRacer;
        return currentRacer;
    }
    return -1;
}

// 0x0048bc80
int VisualCue::CanCycleCues() {
    return cycleCues && cueRacerCount > 1;
}

// --------------------------------------------------------- NumberObjectManager

// 0x0048bca0
NumberObjectManager::NumberObjectManager(int flags) : GameObject(flags) {
    countdownRacer = 0;
    drawEnabled = 1;
    digitCamera = 0;
    for (int i = 0; i < 5; i++)
        digitModels[i] = 0;
}

// 0x0048bd00
NumberObjectManager* NumberObjectManager::SetupDigits(void* context, const TextureContext* textures, BikeRace* racer,
                                                      int pixels, Camera* camera,
                                                      float size) {
    char name[0x104];

    GameObject::SetRenderContext(context);
    countdownRacer = racer;
    char names[5][16] = {"one.slt", "two.slt", "three.slt", "four.slt", "five.slt"};
    if (!pixels || !camera) {
        Release();
        return 0;
    }
    digitCamera = camera;
    FileStream* stream = new (__FILE__, 0x23d) FileStream(g_ResourceManager);
    Vector3 position(0.0f, 0.0f, 0.0f);
    for (int i = 0; i < 5; i++) {
        sprintf(name, "%s\\%s", "Res", names[i]);
        digitModels[i] = (new (__FILE__, 0x240) ArcadeObject(1))
                            ->Create(context, 0, textures, name, position, pixels,
                                                    camera, size, 0.5f, 0.1f, 0);
        if (!AppendChild(digitModels[i], -1)) {
            Release();
            return 0;
        }
    }
    if (stream)
        delete stream;
    return this;
}

// 0x0048bfc0
int NumberObjectManager::Tick(float frameTime) {
    GameObject::Tick(frameTime);
    for (int i = 0; i < 5; i++)
        if (digitModels[i])
            digitModels[i]->isVisible = 0;
    if (((RenderTarget*)renderContext)->currentCamera == digitCamera) {
        int counting = countdownRacer->startCountdown > 0.0f && countdownRacer->thirtySecondMan == 0;
        if (!(countdownRacer->localRacer->offTrackTime > 1.0f) && !counting)
            return 1;
        drawEnabled = 1;
        Vector3 up;
        Vector3 forward;
        forward = digitCamera->viewDirection;
        up = digitCamera->upDirection;
        int index;
        if (counting) {
            index = (int)countdownRacer->startCountdown;
            if (index >= 5 || index < 0 || !digitModels[index])
                return 1;
            digitModels[index]->isVisible = 1;
            digitModels[index]->SetAxes(&forward, &up, 0, 1);
            Vector3 position = digitCamera->eyePosition;
            position += up * 2.5f;
            position += forward * 6.0f;
            digitModels[index]->SetPosition(&position);
        } else {
            index = 5 - (int)countdownRacer->localRacer->offTrackTime;
            if (index >= 5 || index < 0 || !digitModels[index])
                return 1;
            digitModels[index]->isVisible = 1;
            digitModels[index]->SetAxes(&forward, &up, 0, 1);
            Vector3 position = digitCamera->eyePosition;
            position += up * 2.5f;
            position += forward * 6.0f;
            digitModels[index]->SetPosition(&position);
        }
    }
    return 1;
}

// 0x0048c290
int NumberObjectManager::Render3D() {
    if (drawEnabled)
        return GameObject::Render3D();
    return 1;
}

// ---------------------------------------------------------- BonusObjectManager

// 0x0056c820: the bonus animation keys (times are frames / 15).
static const BonusAnimationKey g_BonusAnimationKeys[7] = {
    {0, 0.0f, {0.0275f, 0.0275f, 0.0275f}, {0.0f, 8.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, 0.0f},
    {6, 0.4f, {2.78f, 2.78f, 2.78f}, {0.0f, 8.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, 0.0f},
    {8, 0.5333f, {2.09f, 2.09f, 2.09f}, {0.0f, 8.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, 0.0f},
    {25, 1.6667f, {2.09f, 2.09f, 2.09f}, {0.0f, 8.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, 0.0f},
    {33, 2.2f, {1.99f, 1.99f, 1.99f}, {0.0f, 18.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, 3.1415923f},
    {40, 2.6667f, {1.18f, 1.18f, 1.18f}, {0.0f, 29.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, 4.607669f},
    {90, 6.0f, {0.05f, 0.05f, 0.05f}, {0.0f, 117.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, 15.079643f},
};

// A key's vector built from its three floats.
#define KEY_VECTOR(i, member) \
    Vector3(g_BonusAnimationKeys[i].member[0], g_BonusAnimationKeys[i].member[1], g_BonusAnimationKeys[i].member[2])

// 0x0048c2b0
BonusObjectManager::BonusObjectManager(int flags) : GameObject(flags) {
    elapsed = 0;
    camera = 0;
    placedFieldOfView = 0;
    cameraDistance = 0;
    isResizePending = 0;
    currentKey = -1;
    targetScreenWidth = 60.0f;
    sizeFactor = 1.0f;
}

// 0x0048c320
BonusObjectManager::~BonusObjectManager() {
}

// 0x0048c330
int BonusObjectManager::LoadDigitModels(void* context, const LightManager* lights, const TextureContext* textures) {
    char name[0x104];
    Vector3 position;
    int digit;
    int place;

    position = Vector3(0.74f, 0.0f, 0.0f);
    sprintf(name, "%s\\%1d.slt", "Res", 0);
    digitModels[0][0] = new (__FILE__, 0x2d3) D3DIMSoultreeObject(isEnabled);
    digitModels[0][0]->LoadModel(context, name, lights, textures, 1);
    digitModels[0][0]->SetPosition(*reinterpret_cast<const Vec3*>(&position));
    baseFrame->AppendChild(digitModels[0][0], -1);
    digitModels[0][0]->ClearScreenRects();
    position.x = 0.37f;
    digitModels[0][1] = new (__FILE__, 0x2da) D3DIMSoultreeObject(isEnabled);
    digitModels[0][1]->LoadModel(context, name, lights, textures, 1);
    digitModels[0][1]->SetPosition(*reinterpret_cast<const Vec3*>(&position));
    baseFrame->AppendChild(digitModels[0][1], -1);
    digitModels[0][1]->ClearScreenRects();
    for (digit = 1; digit < 10; digit++) {
        digitModels[digit][0] = 0;
        digitModels[digit][1] = 0;
    }
    for (digit = 0; digit < 10; digit++) {
        sprintf(name, "%s\\%1d.slt", "Res", digit);
        position.x = 0.0f;
        for (place = 2; place < 5; place++) {
            digitModels[digit][place] = new (__FILE__, 0x2ec) D3DIMSoultreeObject(isEnabled);
            digitModels[digit][place]->LoadModel(context, name, lights, textures, 1);
            digitModels[digit][place]->SetPosition(*reinterpret_cast<const Vec3*>(&position));
            baseFrame->AppendChild(digitModels[digit][place], -1);
            digitModels[digit][place]->ClearScreenRects();
            position.x -= 0.37f;
        }
    }
    for (place = 0; place < 5; place++)
        shownDigits[place] = -1;
    position.x = 1.18f;
    sprintf(name, "%s\\x.slt", "Res", 0);
    timesModel = new (__FILE__, 0x2fe) D3DIMSoultreeObject(isEnabled);
    timesModel->LoadModel(context, name, lights, textures, 1);
    timesModel->SetPosition(*reinterpret_cast<const Vec3*>(&position));
    baseFrame->AppendChild(timesModel, -1);
    timesModel->ClearScreenRects();
    position.x = 1.67f;
    sprintf(name, "%s\\DecimalPoint.slt", "Res", 0);
    decimalPointModel = new (__FILE__, 0x307) D3DIMSoultreeObject(isEnabled);
    decimalPointModel->LoadModel(context, name, lights, textures, 1);
    decimalPointModel->SetPosition(*reinterpret_cast<const Vec3*>(&position));
    baseFrame->AppendChild(decimalPointModel, -1);
    decimalPointModel->ClearScreenRects();
    for (digit = 0; digit < 10; digit++) {
        sprintf(name, "%s\\%1d.slt", "Res", digit);
        position.x = 1.87f;
        for (place = 0; place < 2; place++) {
            fractionDigitModels[digit][place] = new (__FILE__, 0x312) D3DIMSoultreeObject(isEnabled);
            fractionDigitModels[digit][place]->LoadModel(context, name, lights, textures, 1);
            fractionDigitModels[digit][place]->SetPosition(*reinterpret_cast<const Vec3*>(&position));
            baseFrame->AppendChild(fractionDigitModels[digit][place], -1);
            fractionDigitModels[digit][place]->ClearScreenRects();
            position.x -= 0.41f;
        }
    }
    for (place = 0; place < 2; place++)
        shownFractionDigits[place] = -1;
    return 1;
}

// 0x0048c8a0
int BonusObjectManager::CreateFrameNode(void* context, const LightManager* lights, const TextureContext* textures) {
    baseFrame = new (__FILE__, 0x326) D3DIMSoultreeObject(1);
    if (!AppendChild(baseFrame->LoadModel(context, "", lights, textures, 1), -1))
        return 0;
    strcpy(baseFrame->name, "Base Bonus Frame");
    reinterpret_cast<Vector3&>(baseFrame->subtreeBoundsCenter) = kVec3Zero;
    reinterpret_cast<Vector3&>(baseFrame->subtreeBoundsHalfExtent) = Vector3(0.9f, 0.22f, 0.09f);
    baseFrame->subtreeBoundsValid = 1;
    reinterpret_cast<Vector3&>(baseFrame->localBoundsCenter) = kVec3Zero;
    reinterpret_cast<Vector3&>(baseFrame->localBoundsHalfExtent) = Vector3(0.9f, 0.22f, 0.09f);
    baseFrame->localBoundsValid = 1;
    frameWidth = baseFrame->localBoundsHalfExtent.x + baseFrame->localBoundsHalfExtent.x;
    return 1;
}

// 0x0048ca60
BonusObjectManager* BonusObjectManager::SetupCounter(void* context, const LightManager* lights, const TextureContext* textures,
                                                     BikeRace* racer, Camera* camera) {
    GameObject::SetRenderContext(context);
    raceView = racer;
    this->camera = camera;
    if (!CreateFrameNode(context, lights, textures)) {
        Release();
        return 0;
    }
    if (!LoadDigitModels(context, lights, textures)) {
        Release();
        return 0;
    }
    return this;
}

// 0x0048cad0
void BonusObjectManager::NextKey() {
    int i = ++currentKey;
    keyDuration = g_BonusAnimationKeys[i + 1].time - g_BonusAnimationKeys[i].time;
    keyAngle = g_BonusAnimationKeys[i].rotationAngle;
    keyAngleChange = g_BonusAnimationKeys[i + 1].rotationAngle - keyAngle;
    Vector3 next = KEY_VECTOR(i + 1, position);
    keyPosition = KEY_VECTOR(i, position);
    keyPositionChange = next - keyPosition;
    next = KEY_VECTOR(i + 1, scale);
    keyScale = KEY_VECTOR(i, scale);
    keyScaleChange = next - keyScale;
    next = KEY_VECTOR(i + 1, rotationAxis);
    keyAxis = KEY_VECTOR(i, rotationAxis);
    keyAxisChange = next - keyAxis;
}

// The camera's +0x198 value read by value: VC6 then multiplies
// `fld [camera+0x198]; fmul [this+0x1e4]` as retail does (a plain
// camera->focalLength loads this+0x1e4 first).
static inline float CameraZoom(const Camera* camera) {
    return camera->focalLength;
}

// |v|, exact for unit vectors.
static inline float Length(Vector3 v) {
    float squared = v.z * v.z + (v.y * v.y + v.x * v.x);
    if (squared == 1.0f)
        return 1.0f;
    return FastSqrt(squared);
}

// 0x0048ccc0: steps the bonus animation keys and places the frame. The
// numerator is named and computed before the cameraDistance store, which
// lets VC6 load the camera ahead of that store as retail does.
int BonusObjectManager::Tick(float frameTime) {
    int digit;
    int place;

    if (currentKey == -1 || g_TrackGame->uiInteractionBlocked)
        return 1;
    if (raceView->localRacer->crashState && elapsed > 2.0f) {
        HideDigits();
        return 1;
    }
    elapsed += frameTime;
    if (elapsed < g_BonusAnimationKeys[6].time) {
        while (elapsed > g_BonusAnimationKeys[currentKey + 1].time)
            NextKey();
        float t = (elapsed - g_BonusAnimationKeys[currentKey].time) / keyDuration;
        Vector3 position;
        raceView->localRacer->modelNode->GetPosition((Vec3*)&position);
        position += t * keyPositionChange + keyPosition;
        baseFrame->TranslateIn(0, *(Vec3*)&position);
        if (camera != g_TrackGame->renderTarget->currentCamera || camera->fieldOfView != placedFieldOfView ||
            isResizePending) {
            camera = g_TrackGame->renderTarget->currentCamera;
            placedFieldOfView = camera->fieldOfView;
            Vector3 delta = position - camera->eyePosition;
            isResizePending = 0;
            float distance = Length(delta);
            float width = distance * targetScreenWidth;
            cameraDistance = distance;
            sizeFactor = width / (CameraZoom(camera) * frameWidth);
        }
        position += *(Vector3*)&raceView->localRacer->rearWheel->rollDirection * 5.0f;
        if (keyAngleChange == 0.0f && keyAngle == 0.0f) {
            eyeToFrame = position - camera->eyePosition;
            Vector3 forward = eyeToFrame;
            forward.y = 0.0f;
            baseFrame->SetAxesPtr(reinterpret_cast<const Vec3*>(&forward), reinterpret_cast<const Vec3*>(&kVec3YAxis), 1, 1);
        } else {
            Vector3 axis = t * keyAxisChange + keyAxis;
            baseFrame->SetRotation(axis.x, axis.y, axis.z, t * keyAngleChange + keyAngle);
        }
        Vector3 scale = t * keyScaleChange + keyScale;
        scale *= sizeFactor;
        baseFrame->Scale(scale.x, scale.y, scale.z);
        digitModels[0][0]->subtreeDirty = !digitModels[0][0]->hidden;
        digitModels[0][1]->subtreeDirty = !digitModels[0][0]->hidden;
        for (digit = 0; digit < 10; digit++)
            for (place = 2; place < 5; place++)
                digitModels[digit][place]->subtreeDirty = !digitModels[digit][place]->hidden;
        for (digit = 0; digit < 10; digit++)
            for (place = 0; place < 2; place++)
                fractionDigitModels[digit][place]->subtreeDirty = !fractionDigitModels[digit][place]->hidden;
        timesModel->subtreeDirty = !timesModel->hidden;
        decimalPointModel->subtreeDirty = !decimalPointModel->hidden;
    } else {
        HideDigits();
    }
    GameObject::Tick(frameTime);
    return 1;
}

// 0x0048d1e0 (864 bytes to padding, ret 8): hides the old digits, shows `points` rounded to
// the hundred (the two lowest places always 0, four places below 10000, else five), and when
// `multiplier` is at least 1.05 the "x" and decimal point with its two digits (tenths).  Then
// starts the key animation and points the frame from the camera eye at the local racer's
// model node, flagging a re-size when that distance changed by more than 1.
// Exact (864/864).  KrustyBike.cpp reaches the object at BikeRace+0xbc (BikeRace::scoreBoard).
//
// Retail rounds with its inline-asm fistp helper at 0x0048d221 and 0x0048d33a
// (math/FloatToIntFistp.h, docs/INLINE_ASM_FLOATTOINT.md), which also gives ShowValue its ebp
// frame.  Audited against the retail disassembly on 2026-11-11: no behavioural difference
// (places, the -1 sentinels, the hundred rounding, the digit-model indexing, the 1.05
// threshold, the multiplier*10 conversion, the fraction digits, NextKey, the eye distance
// through FastSqrt and the scaling).  Differentially tested with
// tools/emu_cases/scoreboard_show_value.py under 53- and 24-bit precision.
// Range (inference from the callers): `points` is one trick sequence's score, which the caller
// (KrustyBike 0x00495ff0) converts to int itself after multiplying it by the multiplier
// (>= 1), and the multiplier is a trick count plus 0.5, so both results stay inside int.
// Shape (inferred from the bytes):
// - Retail stores the -1 for the fifth place only on the four-place path, and its five-place
//   block (after the zero-vector return) jumps past that store: a `places < 5` test on the
//   chosen count, which VC6 threads away.  A conditional -1 store inside an if/else, or an
//   unconditional one, keeps the five-place block in line.
// - Each model is shown through member reads at every use (retail computes the slot address
//   once and reloads the model after each call).  For the two zero places retail loads the
//   model before the shownDigits store; an inline helper taking the model by reference
//   schedules the store first.
// - eyeToFrame is assigned `position - camera->eyePosition` (the unit's inline operator-:
//   retail forms &eyePosition once, stores the three differences and copies them), then
//   squared in Normalize's order z*z + (x*x + y*y); the zero case copies kVec3Zero as
//   Normalize does.  resize is declared at NextKey (retail zeroes ebx there).
void BonusObjectManager::ShowValue(float points, float multiplier)
{
    BonusObjectManager* self = this;
    int place;
    self->HideDigits();
    int places = points < 10000.0f ? 4 : 5;
    if (places < 5)
        self->shownDigits[4] = -1;
    int remaining;
    FloatToIntFistp(points, &remaining);
    remaining /= 100;
    self->shownDigits[0] = 0;
    self->digitModels[0][0]->ClearFlag14c();
    self->digitModels[0][0]->subtreeDirty = 1;
    self->baseFrame->AddChild(self->digitModels[0][0]);
    self->shownDigits[1] = 0;
    self->digitModels[0][1]->ClearFlag14c();
    self->digitModels[0][1]->subtreeDirty = 1;
    self->baseFrame->AddChild(self->digitModels[0][1]);
    for (place = 2; place < places; place++) {
        int digit = remaining % 10;
        self->digitModels[digit][place]->ClearFlag14c();
        self->digitModels[digit][place]->subtreeDirty = 1;
        self->baseFrame->AddChild(self->digitModels[digit][place]);
        self->shownDigits[place] = digit;
        remaining /= 10;
    }
    if (multiplier >= 1.05f) {
        int tenths;
        FloatToIntFistp(multiplier * 10.0f, &tenths);
        for (place = 0; place < 2; place++) {
            int digit = tenths % 10;
            self->fractionDigitModels[digit][place]->ClearFlag14c();
            self->fractionDigitModels[digit][place]->subtreeDirty = 1;
            self->baseFrame->AddChild(self->fractionDigitModels[digit][place]);
            self->shownFractionDigits[place] = digit;
            tenths /= 10;
        }
        self->timesModel->ClearFlag14c();
        self->timesModel->subtreeDirty = 1;
        self->baseFrame->AddChild(self->timesModel);
        self->decimalPointModel->ClearFlag14c();
        self->decimalPointModel->subtreeDirty = 1;
        self->baseFrame->AddChild(self->decimalPointModel);
    }
    int resize = 0;
    self->NextKey();
    Vector3 position;
    self->raceView->localRacer->modelNode->GetPosition((Vec3*)&position);
    Vector3& v = self->eyeToFrame;
    v = position - self->camera->eyePosition;
    // Krusty3DObjects.cpp's Normalize order (z first, then x and y).
    float lengthSquared = v.z * v.z + (v.x * v.x + v.y * v.y);
    if (lengthSquared == 0.0f) {
        // Retail copies Krusty3DObjects.cpp's zero vector (0x0067c308).
        v = kVec3Zero;
        self->cameraDistance = 0.0f;
        self->isResizePending = 0;
        return;
    }
    float length = FastSqrt(lengthSquared);
    float inverse = 1.0f / length;
    float change = length - self->cameraDistance;
    if (change < 0.0f)
        change = -change;
    if (change > 1.0f)
        resize = 1;
    self->cameraDistance = length;
    self->isResizePending = resize;
    self->eyeToFrame.x = inverse * self->eyeToFrame.x;
    self->eyeToFrame.y = inverse * self->eyeToFrame.y;
    self->eyeToFrame.z = inverse * self->eyeToFrame.z;
}

// 0x0048d540
void BonusObjectManager::HideDigits() {
    if (currentKey < 0)
        return;
    for (int i = 0; i < 5; i++) {
        if (shownDigits[i] >= 0) {
            baseFrame->RemoveChild(digitModels[shownDigits[i]][i]);
            digitModels[shownDigits[i]][i]->ClearScreenRects();
            shownDigits[i] = -1;
        }
    }
    if (shownFractionDigits[0] >= 0) {
        for (int i = 0; i < 2; i++) {
            baseFrame->RemoveChild(fractionDigitModels[shownFractionDigits[i]][i]);
            fractionDigitModels[shownFractionDigits[i]][i]->ClearScreenRects();
            shownFractionDigits[i] = -1;
        }
        baseFrame->RemoveChild(timesModel);
        timesModel->ClearScreenRects();
        baseFrame->RemoveChild(decimalPointModel);
        decimalPointModel->ClearScreenRects();
    }
    elapsed = 0;
    currentKey = -1;
}

// 0x0048d620
int BonusObjectManager::Render3D() {
    if (baseFrame->visible)
        return GameObject::Render3D();
    return 1;
}
