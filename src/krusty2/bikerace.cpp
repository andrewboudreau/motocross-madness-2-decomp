// bikerace.cpp
//
// The race (BikeRaceCore.h): it loads the track, the start objects and the
// racers, counts the start down, keeps the network players in step and
// carries the chat, aims the race camera, records and plays back the replay
// and the ghost, restarts the race, lays out the start grid and draws the
// debug views.
#include "Terrain.h"
#include "GUIManagerCore.h"
#include "CollisionCharacter.h"
#include "BikeRace.h"
#include "KrustyBikeCameraFollow.h"
#include "TrackOverlay.h"

#include <stdio.h>
#include <string.h>

#include "ArcadeObject.h"
#include "D3DIMSoulTree.h"
#include "DebugAlloc.h"
#include "EventManager.h"
#include "BaseQuarryEvent.h"
#include "KrustyBikeCore.h"
#include "ProjectedShadow.h"
#include "SoultreePhysicsObject.h"

#include <math.h>
#include <stdlib.h>

#include "CarProcedural.h"
#include "DemoDlg.h"
#include "FollowCamera.h"
#include "Krusty3DObjects.h"
#include "MemTag.h"
#include "OptionProcs.h"
#include "RaceSound.h"
#include "RaceStatus.h"
#include "SelectGamePicProcs.h"
#include "TextureMap.h"
#include "RaceMode.h"
#include "CameraState.h"
// The DirectInput key codes the race tests (DINPUT.H's values).
//! codegen: these thirteen defined here; including DIKeyCodes.h changes CreateRacers -> BIKERACE.md#key-codes
#define DIK_ESCAPE   0x01
#define DIK_5        0x06
#define DIK_LBRACKET 0x1a
#define DIK_RBRACKET 0x1b
#define DIK_RETURN   0x1c
#define DIK_S        0x1f
#define DIK_G        0x22
#define DIK_B        0x30
#define DIK_SLASH    0x35
#define DIK_UP       0xc8
#define DIK_PRIOR    0xc9
#define DIK_DOWN     0xd0
#define DIK_NEXT     0xd1

// Copies at most `size` - 1 characters of `source` into `dest` and
// terminates them, as dlgprocs.cpp does; `source` is read twice, for the
// length and for the copy.
#define COPY_TEXT(dest, source, size)                              \
    {                                                              \
        int length = strlen(source);                               \
        int copied = length > (size) - 1 ? (size) - 1 : length;    \
        strncpy(dest, source, copied);                             \
        (dest)[copied] = 0;                                        \
    }

// The zero vector and the three unit axes.
static const Vector3 kVec3Zero = Vector3(0.0f, 0.0f, 0.0f);
static const Vector3 kVec3XAxis = Vector3(1.0f, 0.0f, 0.0f);
static const Vector3 kVec3YAxis = Vector3(0.0f, 1.0f, 0.0f);
static const Vector3 kVec3ZAxis = Vector3(0.0f, 0.0f, 1.0f);

// The replay recorder's last tick time (RecordFrame).
static float s_UnknownStatic578e8c;

// The selected row of the LOD debug page (BikeRace.h), row 2 at start:
// OnControlPress steps it and wraps, Tick puts it back on the page.
int g_LodDebugSelectedRow = 2;

static inline Vector3 operator+(const Vector3& a, const Vector3& b)
{
    return Vector3(a.x + b.x, a.y + b.y, a.z + b.z);
}

static inline Vector3 operator-(const Vector3& a, const Vector3& b)
{
    return Vector3(a.x - b.x, a.y - b.y, a.z - b.z);
}

void PickerHitCallback(CollisionObject* self, CollisionObject* other)
{
    BikeRace* race = LpGame->eventManager->FindRaceView();
    if (race != NULL && race->objectPicker != NULL) {
        race->objectPicker->pickedObject = (int)other;
    }
}

void SortDescending(int* keys, int* values, int count)
{
    int swapped = 1;
    for (int pass = 0; pass <= count && swapped; pass++) {
        swapped = 0;
        for (int i = 0; i < count - 1 - pass; i++) {
            if (keys[i] < keys[i + 1]) {
                int key = keys[i];
                keys[i] = keys[i + 1];
                keys[i + 1] = key;
                int value = values[i];
                values[i] = values[i + 1];
                swapped = 1;
                values[i + 1] = value;
            }
        }
    }
}

void BikeRace::RankByPoints(int* order)
{
    int points[11];
    for (int i = 0; i < racerCount; i++) {
        points[i] = LpGame->eventManager->results[i].points;
        order[i] = i + 1;
    }
    SortDescending(points, order, racerCount);
}

BikeRace::BikeRace(int flags) : GraphicsTest(flags)
{
    startProbe.nextGate = NULL;
    finishProbe.nextGate = NULL;
    ghostLap = 0;
    flagGirlState = 0;
    localRacer = NULL;
    racerSlots = NULL;
    aiRacers = NULL;
    raceSound = NULL;
    raceTerrain = NULL;
    raceCamera = NULL;
    particleManager = NULL;
    raceScene = NULL;
    raceShadow = NULL;
    youIndicator = NULL;
    scoreBoard = NULL;
    digitCounter = 0;
    raceTrack = NULL;
    gateList = NULL;
    targetRacer = 0;
    targetEntry = 0;
    targetCaster = 0;
    startCountdown = 0;
    isRacing = false;
    restartPending = false;
    trackLoaded = false;
    racerCount = 0;
    gridReady = false;
    startStampSent = false;
    if (LpGame->playerCount > 1) {
        networkStartPending = true;
    } else {
        networkStartPending = false;
    }
    chatOpen = false;
    chatHideTimer = 0;
    chatInputLineSetting = LpGame->mode.chatInputLine;
    startGate = NULL;
    thirtySecondMan = NULL;
    flagGirl = NULL;
    startGateEntry = -1;
    thirtySecondManEntry = -1;
    startBeforeFinish = 0;
    startGateTimer = 0;
    recordTickTime = 0;
    recordTickCount = 0;
    recordTickRecordCount = 0;
    replayLength = 0;
    replayTime = 0;
    replayLengthFrames = 0;
    replayFrames = 0;
    bestGhostLength = FLT_MAX;
    replayVcr = NULL;
    ghostVcr = NULL;
    vcrFile = NULL;
    LpGame->replaySpeed = 1.0f;
    replayStepFrame = false;
    ghostTimeLimit = (float)LpGame->GetRegistryInt("VCRGhostTimeLimit", 300);
    recordTimeLimit = (float)LpGame->GetRegistryInt("VCRRecordTimeLimit", 3600);
    recorderTickElapsed = 0;
    replayPaused = false;
    replayStepFrame = false;
    replayMode = 4;
    appliedReplayMode = 4;
    lastRecordKind = 0;
    replaySeekTarget = -1.0f;
    recorderTickDue = false;
    scoreRecordDue = false;
    isRecording = 0;
    ghostFilePlayed[0] = 0;
    ghostFileRecorded[0] = 0;
    LpGame->paused = 0;
    hasStartProbe = 0;
    hasFinishProbe = 0;
    chatOverlay = NULL;
    forceHighLod = LpGame->GetRegistryFlag("ForceHighLOD", 0);
    drawChildren = 1;
    lodDebugPage = -1;
    targetKind = 0xff;
    targetIndex = 0;
    objectPicker = NULL;
    debugDraw = 0;
}

// The racers in the race: own and AI (a single player race) or own and
// remote.
static inline int CountRaceRacers()
{
    if (LpGame->playerCount == 1) {
        if (LpGame->mode.raceSettings.raceMode == kRaceModeGhostRace) {
            return LpGame->playerCount;
        }
        return LpGame->mode.raceSettings.aiRacerCount + 1;
    }
    return LpGame->mode.raceSettings.multiplayerAiRacerCount + LpGame->playerCount;
}

// The length of `v` (1 without a square root for unit vectors); the setup
// restores the lengths D3DRMVectorRotate's unit results lose.
//! codegen: the squares and the x + y partial sum named -> BIKERACE.md#create
static inline float VectorLength(const Vector3& v)
{
    float xx = v.x * v.x;
    float yy = v.y * v.y;
    float zz = v.z * v.z;
    float xy = xx + yy;
    float lengthSquared = xy + zz;
    if (lengthSquared == 1.0f)
        return 1.0f;
    return (float)sqrt(lengthSquared);
}

static inline Vector3 ScaledVector(const Vector3& v, float scale)
{
    return Vector3(v.x * scale, v.y * scale, v.z * scale);
}

//! codegen: the arch scale's width ratio bracketed (inferred from the bytes) -> BIKERACE.md#create
BikeRace* BikeRace::Create(RenderTarget* owner, ParticleManager* particles, LightManager* lights,
                                          TextureContext* textures,
                                          Terrain* terrain, KrustyBikeCamera* camera,
                                          Scene* scene, RaceGateEvent* event,
                                          ProjectedShadow* shadow)
{
    char name[0x104];
    char path[0x104];
    char modelName[0x104];
    char message[0x144];
    Vector3 position;
    Vector3 direction;
    Vector3 normal;
    Vector3 point;

    GameObject::SetRenderContext(owner);
    receivesNetworkMessages = 1;
    statusList = NULL;
    aiSettings[0] = 50.0f;
    aiSettings[1] = 10.0f;
    aiSettings[2] = 40.0f;
    aiSettings[3] = 40.0f;
    aiSettings[4] = 60.0f;
    aiSettings[5] = 0.0f;
    aiSettings[6] = 100.0f;
    aiSettings[7] = 10.0f;
    aiSettings[8] = 10.0f;
    aiSettings[9] = 50.0f;
    aiSettings[10] = 100.0f;
    forceAiStep = 0;
    particleManager = particles;
    raceScene = scene;
    raceShadow = shadow;
    if (!LpGame->workingDirectory) {
        Release();
        return NULL;
    }
    raceTerrain = terrain;
    raceCamera = camera;
    replayPaused = false;
    replayStepFrame = false;
    replayTime = 0;
    replayLength = 0;
    replayFrames = 0;
    replayLengthFrames = 0;
    LpGame->ui->StepProgressBar();

    int mode = LpGame->mode.raceSettings.eventType;
    switch (mode) {
    case 2:
    case 3: {
        COPY_TEXT(path, raceScene->environment->terrainFile, 0x104);
        strcpy(strrchr(path, '.'), ".tdf");
        FileStream* stream =
            new(__FILE__, 403) FileStream(g_ResourceManager);
        if (!LpGame->sceneObject->OpenArchiveFile(stream, path, "rb", (int)modelName)) {
            sprintf(message, "No Track file found in env file.  Abort.\n");
            delete stream;
            Release();
            return NULL;
        }
        if (stream) {
            raceTrack = new(__FILE__, 421) Track;
            trackLoaded = raceTrack->LoadTrack(stream, &startProbe, &finishProbe, &hasStartProbe,
                                                 &hasFinishProbe);
            delete stream;
        }
        if (hasFinishProbe)
            raceTerrain->QueryGround(reinterpret_cast<Vec3*>(&finishProbe.center), NULL, 0, NULL);
        if (hasStartProbe)
            raceTerrain->QueryGround(reinterpret_cast<Vec3*>(&startProbe.center), NULL, 0, NULL);
        if (hasFinishProbe && hasStartProbe)
            UpdateTrackSeparation();
        break;
    }
    case 1:
    case 5:
        if (mode != 1 || !LpGame->mode.raceSettings.randomGates) {
            sprintf(path, "%s\\%s%02d.tdf", LpGame->sceneObject->sceneDirectory,
                    LpGame->mode.raceSettings.trackName,
                    LpGame->mode.raceSettings.trackNumber);
            FileStream* stream =
                new(__FILE__, 446) FileStream(g_ResourceManager);
            if (!LpGame->sceneObject->OpenArchiveFile(stream, path, "rb", (int)modelName)) {
                delete stream;
            } else if (stream) {
                {
                    raceTrack = new(__FILE__, 464) Track;
                    trackLoaded = raceTrack->LoadTrack(stream, &startProbe, &finishProbe,
                                                         &hasStartProbe, &hasFinishProbe);
                    if (!trackLoaded) {
                        Track* track = raceTrack;
                        if (track != NULL) {
                            if (track->startNode != NULL)
                                track->FreeReachableNodes(&track->startNode);
                            delete track;
                        }
                    }
                    delete stream;
                }
            }
        }
        trackLoaded = BuildNodeList(event);
        break;
    }
    LpGame->ui->StepProgressBar();

    WriteRelativePositions(&position, &direction, event, 0);
    mode = LpGame->mode.raceSettings.eventType;
    if (mode == 3 || mode == 2) {
        if (raceTrack) {
            if (!LpGame->playingReplay) {
                if (hasStartProbe) {
                    direction.x = -startProbe.direction.x;
                    direction.z = -startProbe.direction.z;
                    point.x = startProbe.center.x - direction.x * 15.0f;
                    point.z = startProbe.center.z - direction.z * 15.0f;
                } else {
                    point = position;
                }
                terrain->QueryGround(reinterpret_cast<Vec3*>(&point), reinterpret_cast<Vec3*>(&normal), 0, NULL);
                thirtySecondMan = raceScene->FindEntryByFileName("30SecMan.slt", &thirtySecondManEntry);
                if (thirtySecondMan) {
                    raceScene->RestartEntry(thirtySecondManEntry, 0, 0, 0);
                    raceScene->animationTable->entries[thirtySecondManEntry].animatesWhileHeld = 1;
                    if (thirtySecondMan->collisionObject) {
                        thirtySecondMan->collisionObject->Release();
                        thirtySecondMan->collisionObject = NULL;
                    }
                }
                if (LpGame->mode.raceSettings.raceMode != kRaceModePractice &&
                    LpGame->mode.raceSettings.raceMode != kRaceModeGhostRace && thirtySecondMan) {
                    thirtySecondMan->modelNode->SetPositionVec3(point);
                    thirtySecondMan->modelNode->SetAxesPtr((const Vec3*)&direction, (const Vec3*)&kVec3YAxis, 1, 0);
                }
                if (thirtySecondMan)
                    thirtySecondMan->Disable();
                if (hasStartProbe) {
                    point.x = startProbe.center.x;
                    point.z = startProbe.center.z;
                    direction.x = startProbe.direction.x;
                    direction.z = startProbe.direction.z;
                } else {
                    point = position;
                }
                terrain->QueryGround(reinterpret_cast<Vec3*>(&point), reinterpret_cast<Vec3*>(&normal), 0, NULL);
                if (LpGame->mode.raceSettings.eventType == kEventSupercross) {
                    startGate =
                        raceScene->FindEntryByFileName("StartGate.slb", &startGateEntry);
                    if (startGate) {
                        raceScene->RestartEntry(startGateEntry, 0, 0, 0);
                        if (startGate->collisionObject) {
                            startGate->collisionObject->Release();
                            startGate->collisionObject = NULL;
                        }
                    }
                    if (LpGame->mode.raceSettings.raceMode != kRaceModePractice &&
                        LpGame->mode.raceSettings.raceMode != kRaceModeGhostRace) {
                        if (startGate) {
                            startGate->modelNode->SetPositionVec3(point);
                            startGate->modelNode->SetAxesPtr((const Vec3*)&direction, (const Vec3*)&kVec3YAxis, 1, 0);
                        }
                    } else if (startGate) {
                        startGate->Disable();
                    }
                }
            }
            if (hasFinishProbe) {
                point.x = finishProbe.center.x;
                point.z = finishProbe.center.z;
                terrain->QueryGround(reinterpret_cast<Vec3*>(&point), NULL, 0, NULL);
                direction.x = finishProbe.direction.x;
                direction.y = 0.0f;
                direction.z = finishProbe.direction.z;
            }

            sprintf(name, "%s\\%s", "Res", "MetalArch.slt");
            ArcadeObject* arch = new(__FILE__, 583) ArcadeObject(1);
            arch = arch->Create(renderContext, lights, textures, name, kVec3Zero, 0, NULL,
                                               2.0f, 0.5f, 0.5f, 0);
            AppendChild(arch, -1);
            arch->arcadeModel->SetUseLighting(1);
            float scale = (finishProbe.width / arch->modelWidth) * 1.111f;
            arch->arcadeModel->Scale(scale, scale, scale);
            arch->arcadeModel->ResetLocalMatrices();
            arch->SetPosition(&point);
            arch->SetAxes(&direction, &kVec3YAxis, 1, 0);
            arch->BuildCollision(name, 0x6a, NULL, NULL, 0, 1);  //! codegen: kOwnerCourseObject -> COLLISIONOBJECT.md#owner-types

            Vector3 girlOffset;
            Vector3 boxOffset;
            Vector3 turned;
            Vector3 ground;
            Vector3 girlPosition;
            Vector3 boxPosition;
            float length;
            girlOffset = Vector3(scale * 9.2f, 8.0f, scale * -1.8f);
            boxOffset = Vector3(girlOffset.x - 1.22f, 4.0f, girlOffset.z + 1.2f);
            float angle = (float)atan2(direction.x, direction.z);
            D3DRMVectorRotate(&turned, &girlOffset, (Vector3*)&kVec3YAxis, angle);
            length = VectorLength(girlOffset);
            girlOffset = ScaledVector(turned, length);
            ground = point + girlOffset;
            terrain->QueryGround(reinterpret_cast<Vec3*>(&ground), NULL, 0, NULL);
            float height = ground.y - point.y;
            girlPosition = point + girlOffset;
            D3DRMVectorRotate(&turned, &boxOffset, (Vector3*)&kVec3YAxis, angle);
            length = VectorLength(boxOffset);
            boxOffset = ScaledVector(turned, length);
            boxPosition = point + boxOffset;
            girlPosition.y += height;
            boxPosition.y += height;

            if (LpGame->mode.raceSettings.raceMode != kRaceModePractice &&
                LpGame->mode.raceSettings.raceMode != kRaceModeGhostRace) {
                sprintf(modelName, "%s\\%s", "Res", "FlagGirl.mcf");
                flagGirl = new(__FILE__, 623) D3DIMSoultreeCharacter(1);
                AppendChild(flagGirl->LoadCharacter(renderContext, modelName, lights, textures, 1, 1),
                                      -1);
                ReplaceMeshId(flagGirl, 1, 2);
                reinterpret_cast<D3DIMSoultreeObject*>(flagGirl->modelNode)->SetUseLighting(1);
                flagGirl->modelNode->SetPositionVec3(girlPosition);
                flagGirl->modelNode->SetAxesPtr((const Vec3*)&direction, (const Vec3*)&kVec3YAxis, 1, 0);
                flagGirl->SetMotionByName("Stand");
                flagGirl->AdvanceMotionInterpolated(0.001f, 0, NULL);
            }

            sprintf(name, "%s\\%s", "Res", "GirlBox.slt");
            ArcadeObject* box = new(__FILE__, 636) ArcadeObject(1);
            box = box->Create(renderContext, lights, textures, name, kVec3Zero, 0, NULL, 2.0f,
                                             0.5f, 0.5f, 0);
            AppendChild(box, -1);
            box->arcadeModel->SetUseLighting(1);
            box->SetPosition(&boxPosition);
            box->SetAxes(&direction, &kVec3YAxis, 1, 0);
            box->BuildCollision(name, 0x6a, NULL, NULL, 0, 1);  //! codegen: kOwnerCourseObject -> COLLISIONOBJECT.md#owner-types
            LpGame->eventManager->RemoveVegetationInRect(girlPosition.x - 4.0f, girlPosition.z - 4.0f,
                                                                       girlPosition.x + 4.0f, girlPosition.z + 4.0f);
        }
    } else if (mode == 0 || (mode == 4 && LpGame->mode.raceSettings.stuntMode)) {
        BonusObjectManager* bonus = new(__FILE__, 654) BonusObjectManager(1);
        scoreBoard = bonus->SetupCounter(renderContext, lights, textures,
                                               this, raceCamera);
        if (!AppendChild(scoreBoard, -1))
            return NULL;
    }
    LpGame->ui->StepProgressBar();

    SetSceneTime(0.0f);
    raceScene->holdAnimations = 1;
    if (LpGame->mode.raceSettings.raceMode) {
        NumberObjectManager* numbers = new(__FILE__, 667) NumberObjectManager(1);
        digitCounter = (int)numbers->SetupDigits(renderContext, textures, this, 0x1e,
                                                raceCamera, 3.0f);
        if (!AppendChild((GameObject*)digitCounter, -1))
            return NULL;
    }
    if (LpGame->mode.raceSettings.eventType != kEventTag &&
        LpGame->mode.raceSettings.raceMode != kRaceModeGhostRace &&
        (LpGame->playerCount > 1 || LpGame->mode.raceSettings.aiRacerCount > 0)) {
        sprintf(name, "%s\\%s", "Res", "youind.slt");
        ArcadeObject* marker = new(__FILE__, 681) ArcadeObject(LpGame->mode.playerIndicator);
        youIndicator = marker->Create(renderContext, lights, textures, name, position, 0, NULL,
                                                    2.0f, 0.5f, 0.5f, 0);
        AppendChild(youIndicator, -1);
        Vector3 axis(0.0f, 1.0f, 0.0f);
        ((ArcadeObject*)youIndicator)->StartSpin(axis, 75.0f);
        ((ArcadeObject*)youIndicator)->arcadeModel->Scale(0.6f, 0.6f, 0.6f);
    }
    if (LpGame->mode.raceSettings.raceMode == kRaceModeGhostRace) {
        vcrFile = new(__FILE__, 694) VCRFile(1, 2);
        if (LpGame->mode.ghostFile[0]) {
            vcrFile->Load(LpGame->mode.ghostFile, "VCRgtemp.dat");
            ghostVcr = new(__FILE__, 697) KrustyVCR;
        }
        replayVcr = new(__FILE__, 701) KrustyVCR;
        ghostLap = 0;
    } else if (LpGame->useReplayTape) {
        vcrFile = new(__FILE__, 706) VCRFile(0, 1);
        replayVcr = new(__FILE__, 707) KrustyVCR;
        if (LpGame->playingReplay) {
            if (LpGame->ui->playingDemo) {
                replayVcr->OpenRecording(RecorderCallback, 1, "ui\\demo.rpl", vcrFile);
                AppendChild(replayVcr, -1);
            } else {
                replayVcr->OpenRecording(RecorderCallback, 1, LpGame->mode.replayFile,
                                                   vcrFile);
                AppendChild(replayVcr, -1);
            }
            savedCameraState = raceCamera->cameraState;
            raceCamera->SetCameraState(kCameraSlot);
        }
    }
    LpGame->ui->StepProgressBar();

    if (!CreateRacers(owner, lights, textures, terrain, event))
        return NULL;
    LpGame->ui->StepProgressBar();

    if (thirtySecondMan) {
        if (hasStartProbe) {
            localRacer->modelNode->GetPosition((Vec3*)&point);
            point.x += localRacer->bodyForward.x * 15.0f;
            point.z += localRacer->bodyForward.z * 15.0f;
        }
        terrain->QueryGround(reinterpret_cast<Vec3*>(&point), NULL, 0, NULL);
        thirtySecondMan->modelNode->SetPositionVec3(point);
    }
    if (LpGame->playingReplay && LpGame->mode.raceSettings.raceMode != kRaceModeGhostRace &&
        LpGame->useReplayTape) {
        if (LpGame->ui->playingDemo) {
            DemoDlg* dialog = new(__FILE__, 763) DemoDlg;
            LpGame->ui->gui->ShowDialog(dialog, 0, 1, NULL, NULL, 0, NULL, 1);
        } else {
            LpGame->ui->gui->ShowCursors(1);
            VCRDlg* dialog = new(__FILE__, 767) VCRDlg(1, "VCR.dtm");
            LpGame->ui->gui->ShowDialog(dialog, 0, 1, NULL, NULL, 0, NULL, 1);
        }
    }
    if (replayVcr && !LpGame->playingReplay) {
        LpGame->ui->StepProgressBar();
        if (LpGame->mode.raceSettings.raceMode == kRaceModeGhostRace) {
            COPY_TEXT(ghostFileRecorded, "VCRghost.dat", 0x104);
            replayVcr->OpenRecording(RecorderCallback, 0, ghostFileRecorded, vcrFile);
            if (ghostVcr) {
                COPY_TEXT(ghostFilePlayed, "VCRgtemp.dat", 0x104);
                ghostVcr->OpenRecording(RecorderCallback, 1, ghostFilePlayed, vcrFile);
                bestGhostLength = ghostVcr->RecordedLength();
                aiRacers[0]->SetNetRecorder(reinterpret_cast<KbRecorder*>(ghostVcr));
                if (startBeforeFinish)
                    aiRacers[0]->Disable();
                else
                    aiRacers[0]->Enable();
                AppendChild(ghostVcr, -1);
            }
        } else {
            replayVcr->OpenRecording(RecorderCallback, 0, "VCRtape.dat", vcrFile);
        }
        AppendChild(replayVcr, -1);
        isRecording = 1;
    }
    if (LpGame->playerCount == 1 && LpGame->mode.raceSettings.raceMode != kRaceModeGhostRace) {
        int count = LpGame->mode.raceSettings.aiRacerCount;
        localRacer->SetSpawnProtection(1, localRacer->GetSpawnProtectionDuration(), 0);
        for (int i = 0; i < count; i++)
            aiRacers[i]->SetSpawnProtection(1, aiRacers[i]->GetSpawnProtectionDuration(), 0);
    }
    LpGame->ui->StepProgressBar();

    g_MemTagStack->Push("Audio");
    RaceSound* sound = new(__FILE__, 839) RaceSound(1);
    raceSound = sound->Create(renderContext, this, raceCamera, 6);
    AppendChild((GameObject*)raceSound, -1);
    g_MemTagStack->Push("BikeRace");
    if (LpGame->mode.forceFeedback) {
        LpGame->controlInterface->activeJoystick->SetAcquired(0);
        LpGame->controlInterface->activeJoystick->SetAutoCenter(LpGame->mode.forceFeedback);
        localRacer->InitForceFeedback();
        LpGame->controlInterface->activeJoystick->SetAcquired(1);
    }
    if (LpGame->mode.raceSettings.eventType)
        BuildStatusList(&statusList, this);
    if (ghostVcr)
        localRacer->fastestLap = bestGhostLength;
    LpGame->ui->StepProgressBar();

    BikeNumberPainter* painter = new(__FILE__, 871) BikeNumberPainter(textures->manager);
    if (LpGame->playingReplay) {
        painter->PaintNumber(reinterpret_cast<D3DIMSoultreeObject*>(localRacer->modelNode), localRacer->plateNumber);
        for (int i = 0; i < CountRaceRacers() - 1; i++)
            painter->PaintNumber(reinterpret_cast<D3DIMSoultreeObject*>(aiRacers[i]->modelNode), aiRacers[i]->plateNumber);
    } else if (LpGame->playerCount > 1) {
        for (int i = 0; i < CountRaceRacers(); i++) {
            for (int j = 0; j < CountRaceRacers(); j++) {
                KrustyBike* racer = racerSlots[i];
                RacerSlot* slot = &LpGame->mode.racers[j];
                if (racer->netId == slot->networkPlayerId && (char)racer->loaderKind == slot->racerIndex)
                    painter->PaintNumber(reinterpret_cast<D3DIMSoultreeObject*>(racer->modelNode), slot->plateNumber);
            }
        }
    } else {
        painter->PaintNumber(reinterpret_cast<D3DIMSoultreeObject*>(localRacer->modelNode), LpGame->mode.plateNumber);
        if (LpGame->mode.raceSettings.raceMode == kRaceModeGhostRace) {
            painter->PaintNumber(reinterpret_cast<D3DIMSoultreeObject*>(aiRacers[0]->modelNode), LpGame->mode.plateNumber);
        } else {
            for (int i = 0; i < LpGame->mode.raceSettings.aiRacerCount; i++)
                painter->PaintNumber(reinterpret_cast<D3DIMSoultreeObject*>(aiRacers[i]->modelNode), aiRacers[i]->plateNumber);
        }
    }
    delete painter;
    LpGame->ui->StepProgressBar();
    return this;
}

// A racer's skill, written into `skill`: `base` moved up or down by at most
// `range`, closer to `base` more often.
static inline void RandomSkill(float& skill, const float& base, const float& range)
{
    float r = rand() * (1.0f / 32768.0f);
    skill = (float)((1.0 - exp(-r * r)) * range);
    if (rand() * (1.0f / 32768.0f) > 0.5f)
        skill = -skill;
    skill += base;
}

// Start grid entry i (a nonzero racerIndex marks an AI racer of that
// player's host).
//! codegen: read through LpGame at each use -> BIKERACE.md#createracers
static inline GridEntry& GridPlayer(int i)
{
    return LpGame->mode.raceSettings.gridOrder[i];
}

// Event AI racer n's record in the event manager.
//! codegen: read through LpGame at each use -> BIKERACE.md#createracers
static inline EventAiRacerRecord& EventAi(int n)
{
    return LpGame->eventManager->aiRacers[n];
}

// The front end's bike, manufacturer and rider tables.
//! codegen: these three read through LpGame at each use -> BIKERACE.md#createracers
static inline BikeRaceBikeRecord& UiBike(int i)
{
    return ((BikeRaceBikeRecord*)LpGame->ui->bikes)[i];
}

static inline BikeRaceManufacturerRecord& UiManufacturer(int i)
{
    return ((BikeRaceManufacturerRecord*)LpGame->ui->manufacturers)[i];
}

static inline BikeRaceManufacturerRecord& UiRider(int i)
{
    return ((BikeRaceManufacturerRecord*)LpGame->ui->riders)[i];
}

//! nonmatching -> BIKERACE.md#createracers
int BikeRace::CreateRacers(RenderTarget* owner, LightManager* lights, TextureContext* textures,
                                    Terrain* terrain, RaceGateEvent* event)
{
    const char* const resources = "Res";
    char path[0x104];
    char message[0x184];
    char bikeFile[0x104];
    char riderFile[0x104];
    char bikeTexture[0x40];
    char riderTexture[0x40];
    char name[0x10];
    char ownBikeTexture[0x40];
    char ownRiderTexture[0x40];
    char recordedBike[0x40];
    char recordedRider[0x40];
    char empty[0x104];
    int order[11];
    int ranking[11];
    Vector3 position;
    Vector3 direction;
    BikeEngineSetup setup;
    int playerId = 0x7fffffff;
    int recordIndex = 0;
    int id = 0;
    int i;
    float skill = aiSettings[0];
    Vector3 up(0.0f, 1.0f, 0.0f);
    empty[0] = 0;

    FileStream* stream = new(__FILE__, 950) FileStream(g_ResourceManager);
    sprintf(path, "%s\\rider.mcf", resources);
    if (!LpGame->sceneObject->OpenArchiveFile(stream, path, "rb", (int)riderFile)) {
        sprintf(message, "No Rider MCF found in resources.  Aborting.\n");
        delete stream;
        Release();
        return 0;
    }

    if (LpGame->playingReplay) {
        if (LpGame->mode.raceSettings.networkPlayerCount) {
            racerCount = LpGame->mode.raceSettings.networkPlayerCount +
                          LpGame->mode.raceSettings.multiplayerAiRacerCount;
            LpGame->mode.raceSettings.aiRacerCount = racerCount - 1;
            LpGame->mode.raceSettings.networkPlayerCount = 0;
        } else {
            racerCount = LpGame->mode.raceSettings.aiRacerCount + LpGame->playerCount;
        }
    } else {
        if (LpGame->mode.raceSettings.raceMode == kRaceModeGhostRace)
            racerCount = 1;
        else
            racerCount = CountRaceRacers();
        recordIndex = 0;
        if (replayVcr)
            replayVcr->header.racerCount = racerCount;
    }
    if (LpGame->playingReplay || LpGame->playerCount == 1) {
        if (LpGame->mode.raceSettings.raceMode == kRaceModeTournament) {
            RankByPoints(ranking);
            for (int i = 0; i < racerCount; i++) {
                for (int j = 0; j < racerCount; j++) {
                    if (ranking[j] == i + 1) {
                        order[i] = j + 1;
                        break;
                    }
                }
            }
        } else {
            for (int i = 0; i < racerCount; i++)
                order[i] = i + 1;
        }
    }

    if (LpGame->InProCircuitCareer()) {
        // The pro circuit: the player's racer, then the computer racers of
        // the career.
        TrackGame* game = LpGame;
        ProCircuit* circuit = game->proCircuit;
        setup = *(BikeEngineSetup*)game->mode.garageOptions;
        setup.engineSize = circuit->racers[0].engineSize;
        setup.fourStroke = circuit->racers[0].fourStroke;
        int bikeClass = BikeClassOf(setup.engineSize);
        setup.rpmLowerLimit = game->ui->rpmLowerLimit[bikeClass];
        setup.rpmUpperLimit = game->ui->rpmUpperLimit[bikeClass];
        setup.rpmStep = (setup.rpmUpperLimit - setup.rpmLowerLimit) / 10;
        setup.weight = game->ui->weight[bikeClass];
        WriteRelativePositions(&position, &direction, event, order[0]);
        sprintf(path, "%s\\%s", resources, circuit->racers[0].bikeModel);
        if (!LpGame->sceneObject->OpenArchiveFile(stream, path, "rb", (int)bikeFile)) {
            sprintf(message, "No PC Rider MCF found in resources.  Aborting.\n");
            delete stream;
            Release();
            return 0;
        }
        char riderPath[0x104];
        char circuitRiderFile[0x104];
        if (circuit->careerFlags & 2) {
            sprintf(riderPath, "%s\\%s", resources, "riderd.mcf");
        } else {
            COPY_TEXT(riderPath, riderFile, 0x104);
        }
        if (!LpGame->sceneObject->OpenArchiveFile(stream, riderPath, "rb",
                                                                       (int)circuitRiderFile)) {
            sprintf(message, "No PC Rider MCF found in resources.  Aborting.\n");
            delete stream;
            Release();
            return 0;
        }
        localRacer = new(__FILE__, 1066) KrustyBike(1);
        localRacer->Load(owner, "", bikeFile, circuitRiderFile, lights, textures, position,
                                           direction, up, terrain, LpGame->controlInterface, 0, 0, this,
                                           LpGame->mode.profileName, 0, 0, (const KbBikeSetup*)&setup,
                                           LpGame->mode.gasGyro,
                                           LpGame->mode.brakeGyro, particleManager, raceScene,
                                           replayVcr, 0, !(circuit->careerFlags & 2));
        AppendChild(localRacer, -1);
        LpGame->ui->ResolveBikeFile(circuit->racers[0].bikeName, ownBikeTexture, 0x3f);
        static_cast<D3DIMSoultreeObject*>(localRacer->modelNode)->ReplaceMaterialTexture(0, ownBikeTexture, textures);
        if (!(circuit->careerFlags & 2)) {
            LpGame->ui->ResolveRiderFile(circuit->racers[0].riderModel, ownRiderTexture,
                                                             0x3f);
            static_cast<D3DIMSoultreeObject*>(localRacer->riderCharacter->modelNode)->ReplaceMaterialTexture(0, ownRiderTexture, textures);
        }
        if (LpGame->mode.raceSettings.raceMode == kRaceModeSingleEvent) {
            id = 1;
            aiRacers = (KrustyBike**)DebugMalloc(
                (LpGame->proCircuit->racerCount - 1) * sizeof(KrustyBike*), __FILE__,
                1103);
            for (int i = 0; i < LpGame->proCircuit->racerCount - 1; i++)
                aiRacers[i] = NULL;
            for (int n = 1; n < LpGame->proCircuit->racerCount; n++) {
                ProCircuitRacer* racer = &circuit->racers[n];
                WriteRelativePositions(&position, &direction, event, order[n]);
                sprintf(path, "%s\\%s", resources, racer->bikeModel);
                if (!LpGame->sceneObject->OpenArchiveFile(stream, path, "rb", (int)bikeFile)) {
                    sprintf(message, "No PC Rider MCF found in resources.  Aborting.\n");
                    delete stream;
                    Release();
                    return 0;
                }
                setup = *(BikeEngineSetup*)LpGame->mode.garageOptions;
                setup.engineSize = racer->engineSize;
                setup.fourStroke = racer->fourStroke;
                bikeClass = BikeClassOf(setup.engineSize);
                setup.rpmLowerLimit = LpGame->ui->rpmLowerLimit[bikeClass];
                setup.rpmUpperLimit = LpGame->ui->rpmUpperLimit[bikeClass];
                for (int k = 0; k < 11; k++)
                    setup.presetCurve[k] = LpGame->ui->standardCurves[bikeClass][0][k];
                setup.rpmStep = (setup.rpmUpperLimit - setup.rpmLowerLimit) / 10;
                setup.weight = LpGame->ui->weight[bikeClass];
                RandomSkill(skill, aiSettings[0], aiSettings[1]);
                aiRacers[n - 1] = new(__FILE__, 1148) KrustyBike(1);
                aiRacers[n - 1]->Load(owner, empty, bikeFile, riderFile, lights, textures,
                                                          position, direction, up, terrain, NULL, 1, 0, this,
                                                          racer->racerName, 0, id, (const KbBikeSetup*)&setup, 1, 1, particleManager,
                                                          raceScene, replayVcr, skill, 1);
                AppendChild(aiRacers[n - 1], -1);
                static_cast<D3DIMSoultreeObject*>(aiRacers[n - 1]->modelNode)->ReplaceMaterialTexture(0, racer->bikeName, textures);
                static_cast<D3DIMSoultreeObject*>(aiRacers[n - 1]->riderCharacter->modelNode)->ReplaceMaterialTexture(0, racer->riderModel,
                                                                                     textures);
                id++;
            }
        }
        return 1;
    }

    int used[8];
    if (!LpGame->playingReplay && LpGame->playerCount > 1) {
        racerSlots = new(__FILE__, 1187) KrustyBike*[racerCount];
        memset(used, 0, sizeof(used));
    }
    LpGame->ui->StepProgressBar();
    char ai = 0;
    int* bikes = (int*)DebugCalloc(racerCount, 4, __FILE__, 1199);
    int* riders = (int*)DebugCalloc(racerCount, 4, __FILE__, 1200);
    const char** names = (const char**)DebugMalloc(racerCount * 4, __FILE__, 1201);
    int plate;
    int engineSize;
    int fourStroke;
    if (LpGame->playingReplay) {
        // A replay: the recorded player.
        recordIndex = 1;
        replayVcr->GetRacer(&id, &ai, 0, name, bikeFile, riderFile, recordedBike, recordedRider,
                                           &engineSize, &fourStroke, &plate);
        LpGame->ui->ResolveBikeFile(recordedBike, bikeTexture, 0x3f);
        LpGame->ui->ResolveRiderFile(recordedRider, riderTexture, 0x3f);
    } else {
        sprintf(path, "%s\\%s", resources, LpGame->mode.racerChoice.bikeModel);
        if (!LpGame->sceneObject->OpenArchiveFile(stream, path, "rb", (int)bikeFile)) {
            sprintf(message, "No Rider MCF found in resources.  Aborting.\n");
            delete stream;
            Release();
            return 0;
        }
        LpGame->ui->ResolveBikeFile(LpGame->mode.racerChoice.bikeName,
                                                         bikeTexture, 0x3f);
        LpGame->ui->ResolveRiderFile(LpGame->mode.racerChoice.riderName,
                                                         riderTexture, 0x3f);
        if (!LpGame->mode.raceSettings.multiplayerAiRacerCount) {
            LpGame->ui->PickRandomRacers(bikes, racerCount, riders);
            LpGame->ui->MakeRandomNames(names, racerCount);
        }
        strcpy(name, LpGame->mode.profileName);
        plate = LpGame->mode.plateNumber;
    }

    if (LpGame->playingReplay || LpGame->playerCount == 1) {
        // The player's racer offline (or in a replay).
        WriteRelativePositions(&position, &direction, event, order[0]);
        localRacer = new(__FILE__, 1258) KrustyBike(1);
        if (!AppendChild(
                localRacer->Load(
                    owner, empty, bikeFile, riderFile, lights, textures, position, direction, up, terrain,
                    LpGame->controlInterface, 0, 0, this, name, 0, id,
                    (const KbBikeSetup*)LpGame->mode.garageOptions,
                    LpGame->mode.gasGyro, LpGame->mode.brakeGyro, particleManager,
                    raceScene, replayVcr, 0, 1),
                -1)) {
            sprintf(message, "Player Bike not loaded\n");
            if (riders)
                DebugFree(riders, __FILE__, 1279);
            if (bikes)
                DebugFree(bikes, __FILE__, 1280);
            if (names)
                DebugFree(names, __FILE__, 1281);
            delete stream;
            Release();
            return 0;
        }
        static_cast<D3DIMSoultreeObject*>(localRacer->modelNode)->ReplaceMaterialTexture(0, bikeTexture, textures);
        static_cast<D3DIMSoultreeObject*>(localRacer->riderCharacter->modelNode)->ReplaceMaterialTexture(0, riderTexture, textures);
        if (!LpGame->mode.raceSettings.treeCollision) {
            localRacer->collisionObject->ignoreVegetation = 1;
            ((CollisionObject*)localRacer->frontWheel)->ignoreVegetation = 1;
            ((CollisionObject*)localRacer->rearWheel)->ignoreVegetation = 1;
        }
        localRacer->engineSize = ((BikeEngineSetup*)LpGame->mode.garageOptions)->engineSize;
        localRacer->fourStroke = (char)((BikeEngineSetup*)LpGame->mode.garageOptions)->fourStroke;
        localRacer->plateNumber = plate;
        if ((replayVcr && LpGame->useReplayTape && !LpGame->playingReplay) ||
            LpGame->mode.raceSettings.raceMode == kRaceModeGhostRace) {
            replayVcr->SetRacer(0, 0, recordIndex++, LpGame->mode.profileName, bikeFile,
                                               riderFile, bikeTexture, riderTexture, localRacer->engineSize,
                                               (unsigned char)localRacer->fourStroke, plate);
        }
    } else {
        // A network race: this player's racer, the other players' and the
        // AI racers of other hosts.
        playerId = LpGame->LpNetworkInterface->localPlayer;
        for (i = 0; i < racerCount; i++) {
            if (GridPlayer(i).playerId == playerId && !GridPlayer(i).racerIndex) {
                int j;
                for (j = 0; j < LpGame->mode.racerCount; j++) {
                    if (GridPlayer(i).playerId == LpGame->mode.racers[j].networkPlayerId && LpGame->mode.racers[j].racerIndex == 0) {
                        used[j] = 1;
                        break;
                    }
                }
                WriteRelativePositions(&position, &direction, event, i + 1);
                KrustyBike* racer = new(__FILE__, 1339) KrustyBike(1);
                racerSlots[j] = racer;
                if (!AppendChild(
                        racer->Load(
                            owner, empty, bikeFile, riderFile, lights, textures, position, direction, up, terrain,
                            LpGame->controlInterface, 0, 0, this, LpGame->mode.profileName, 0,
                            playerId, (const KbBikeSetup*)LpGame->mode.garageOptions,
                            LpGame->mode.gasGyro, LpGame->mode.brakeGyro,
                            particleManager, raceScene, replayVcr, 0, 1),
                        -1)) {
                    sprintf(message, "Net Bike%d not loaded\n", j);
                    if (riders)
                        DebugFree(riders, __FILE__, 1360);
                    if (bikes)
                        DebugFree(bikes, __FILE__, 1361);
                    if (names)
                        DebugFree(names, __FILE__, 1362);
                    delete stream;
                    Release();
                    return 0;
                }
                LpGame->ui->ResolveBikeFile(LpGame->mode.racerChoice.bikeName,
                                                                 ownBikeTexture, 0x3f);
                LpGame->ui->ResolveRiderFile(LpGame->mode.racerChoice.riderName,
                                                                 ownRiderTexture, 0x3f);
                if (!LpGame->mode.raceSettings.treeCollision) {
                    racerSlots[j]->collisionObject->ignoreVegetation = 1;
                    ((CollisionObject*)racerSlots[j]->frontWheel)->ignoreVegetation = 1;
                    ((CollisionObject*)racerSlots[j]->rearWheel)->ignoreVegetation = 1;
                }
                static_cast<D3DIMSoultreeObject*>(racerSlots[j]->modelNode)->ReplaceMaterialTexture(0, ownBikeTexture, textures);
                static_cast<D3DIMSoultreeObject*>(racerSlots[j]->riderCharacter->modelNode)->ReplaceMaterialTexture(0, ownRiderTexture, textures);
                racerSlots[j]->plateNumber = LpGame->mode.plateNumber;
                if (replayVcr && LpGame->useReplayTape && !LpGame->playingReplay) {
                    replayVcr->SetRacer(playerId, 0, recordIndex++, LpGame->mode.profileName,
                                                       bikeFile, riderFile, ownBikeTexture, ownRiderTexture,
                                                       racerSlots[j]->engineSize,
                                                       (unsigned char)racerSlots[j]->fourStroke, LpGame->mode.racers[j].plateNumber);
                }
                localRacer = racerSlots[j];
                targetRacer = j;
                break;
            }
        }
        for (i = 0; i < racerCount; i++) {
            if (GridPlayer(i).playerId == playerId || GridPlayer(i).racerIndex)
                continue;
            int j;
            for (j = 0; j < LpGame->mode.racerCount; j++) {
                if (GridPlayer(i).playerId == LpGame->mode.racers[j].networkPlayerId && LpGame->mode.racers[j].racerIndex == 0) {
                    used[j] = 1;
                    break;
                }
            }
            WriteRelativePositions(&position, &direction, event, i + 1);
            setup = *(BikeEngineSetup*)LpGame->mode.garageOptions;
            setup.engineSize = LpGame->mode.racers[j].engineSize;
            setup.fourStroke = LpGame->mode.racers[j].fourStroke;
            int bikeClass = BikeClassOf(setup.engineSize);
            setup.rpmLowerLimit = LpGame->ui->rpmLowerLimit[bikeClass];
            setup.rpmUpperLimit = LpGame->ui->rpmUpperLimit[bikeClass];
            for (int k = 0; k < 11; k++)
                setup.presetCurve[k] = LpGame->ui->standardCurves[bikeClass][0][k];
            setup.rpmStep = (setup.rpmUpperLimit - setup.rpmLowerLimit) / 10;
            setup.weight = LpGame->ui->weight[bikeClass];
            sprintf(path, "%s\\%s", resources, LpGame->mode.racers[j].bikeModelName);
            KrustyBike* racer = new(__FILE__, 1443) KrustyBike(1);
            racerSlots[j] = racer;
            if (!AppendChild(racer->Load(
                                           owner, empty, path, riderFile, lights, textures, position, direction,
                                           up, terrain, NULL, 0, 1, this, LpGame->mode.racers[j].playerName, 0, LpGame->mode.racers[j].networkPlayerId,
                                           (const KbBikeSetup*)&setup, 0, 1, particleManager, raceScene, replayVcr, 0, 1),
                                       -1)) {
                sprintf(message, "Net Bike%d not loaded\n", j);
            }
            LpGame->ui->ResolveBikeFile(LpGame->mode.racers[j].bikeName, bikeTexture, 0x3f);
            static_cast<D3DIMSoultreeObject*>(racerSlots[j]->modelNode)->ReplaceMaterialTexture(0, bikeTexture, textures);
            if (LpGame->GetRegistryInt("MPR", 0) == 123 && LpGame->mode.racers[j].hasMprSkin) {
                static_cast<D3DIMSoultreeObject*>(racerSlots[j]->riderCharacter->modelNode)->ReplaceMaterialTexture(0, "MPR.tga", textures);
            } else {
                LpGame->ui->ResolveRiderFile(LpGame->mode.racers[j].riderName, riderTexture, 0x3f);
                static_cast<D3DIMSoultreeObject*>(racerSlots[j]->riderCharacter->modelNode)->ReplaceMaterialTexture(0, riderTexture, textures);
            }
            if (!LpGame->mode.raceSettings.treeCollision) {
                racerSlots[j]->collisionObject->ignoreVegetation = 1;
                ((CollisionObject*)racerSlots[j]->frontWheel)->ignoreVegetation = 1;
                ((CollisionObject*)racerSlots[j]->rearWheel)->ignoreVegetation = 1;
            }
            racerSlots[j]->Disable();
            racerSlots[j]->clockOffset = LpGame->mode.racers[j].lowestMessageDelay;
            if (replayVcr && LpGame->useReplayTape && !LpGame->playingReplay) {
                replayVcr->SetRacer(LpGame->mode.racers[j].networkPlayerId, 0, recordIndex++, LpGame->mode.racers[j].playerName, path,
                                                   riderFile, bikeTexture, riderTexture, racerSlots[j]->engineSize,
                                                   (unsigned char)racerSlots[j]->fourStroke, LpGame->mode.racers[j].plateNumber);
            }
        }
        for (i = 0; i < racerCount; i++) {
            int other = GridPlayer(i).playerId;
            if (other == playerId || !GridPlayer(i).racerIndex)
                continue;
            int j;
            for (j = 0; j < racerCount; j++) {
                if (other == LpGame->mode.racers[j].networkPlayerId && LpGame->mode.racers[j].racerIndex != 0 && !used[j]) {
                    used[j] = 1;
                    break;
                }
            }
            WriteRelativePositions(&position, &direction, event, i + 1);
            setup = *(BikeEngineSetup*)LpGame->mode.garageOptions;
            setup.engineSize = LpGame->mode.racers[j].engineSize;
            setup.fourStroke = LpGame->mode.racers[j].fourStroke;
            int bikeClass = BikeClassOf(setup.engineSize);
            setup.rpmLowerLimit = LpGame->ui->rpmLowerLimit[bikeClass];
            setup.rpmUpperLimit = LpGame->ui->rpmUpperLimit[bikeClass];
            for (int k = 0; k < 11; k++)
                setup.presetCurve[k] = LpGame->ui->standardCurves[bikeClass][0][k];
            setup.rpmStep = (setup.rpmUpperLimit - setup.rpmLowerLimit) / 10;
            setup.weight = LpGame->ui->weight[bikeClass];
            KrustyBike* racer = new(__FILE__, 1567) KrustyBike(1);
            racerSlots[j] = racer;
            if (!AppendChild(racer->Load(
                                           owner, empty, LpGame->mode.racers[j].bikeModelName, riderFile, lights, textures, position,
                                           direction, up, terrain, NULL, (char)LpGame->mode.racers[j].racerIndex, 1, this,
                                           LpGame->mode.racers[j].playerName, 0, LpGame->mode.racers[j].networkPlayerId, (const KbBikeSetup*)&setup, 0, 1, particleManager,
                                           raceScene, replayVcr, 0, 1),
                                       -1)) {
                sprintf(message, "Net Bike%d not loaded\n", j);
            }
            static_cast<D3DIMSoultreeObject*>(racerSlots[j]->modelNode)->ReplaceMaterialTexture(0, LpGame->mode.racers[j].bikeName, textures);
            static_cast<D3DIMSoultreeObject*>(racerSlots[j]->riderCharacter->modelNode)->ReplaceMaterialTexture(0, LpGame->mode.racers[j].riderName, textures);
            if (!LpGame->mode.raceSettings.treeCollision) {
                racerSlots[j]->collisionObject->ignoreVegetation = 1;
                ((CollisionObject*)racerSlots[j]->frontWheel)->ignoreVegetation = 1;
                ((CollisionObject*)racerSlots[j]->rearWheel)->ignoreVegetation = 1;
            }
            racerSlots[j]->Disable();
            racerSlots[j]->clockOffset = LpGame->mode.racers[j].lowestMessageDelay;
            if (replayVcr && LpGame->useReplayTape && !LpGame->playingReplay) {
                replayVcr->SetRacer(LpGame->mode.racers[j].networkPlayerId, (char)LpGame->mode.racers[j].racerIndex, recordIndex++,
                                                   LpGame->mode.racers[j].playerName, LpGame->mode.racers[j].bikeModelName, riderFile,
                                                   LpGame->mode.racers[j].bikeName, LpGame->mode.racers[j].riderName,
                                                   racerSlots[j]->engineSize,
                                                   (unsigned char)racerSlots[j]->fourStroke, LpGame->mode.racers[j].plateNumber);
            }
        }
    }

    raceCamera->AppendTableEntry(position, 140.0f, 5.0f, 5.0f, 2.5f, 2.3f);
    raceCamera->AppendTableEntry(position, 140.0f, 5.0f, 5.0f, 2.5f, 2.3f);

    int fromEvent = 0;
    if ((LpGame->playingReplay && replayVcr->header.racerCount > 1) || LpGame->playerCount == 1) {
        if (LpGame->mode.raceSettings.raceMode == kRaceModeGhostRace) {
            // The ghost.
            aiRacers = new(__FILE__, 1652) KrustyBike*[1];
            WriteRelativePositions(&position, &direction, event, order[0]);
            sprintf(bikeFile, "%s\\%s", resources, "Ghost.mcf");
            sprintf(riderFile, "%s\\GhostRider.mcf", resources);
            KrustyBike* racer = new(__FILE__, 1660) KrustyBike(1);
            aiRacers[0] = racer;
            if (!AppendChild(
                    racer->Load(
                        owner, empty, bikeFile, riderFile, lights, textures, position, direction, up, terrain, NULL, -1,
                        0, this, "Ghost", 0, 0, (const KbBikeSetup*)LpGame->mode.garageOptions,
                        LpGame->mode.gasGyro, LpGame->mode.brakeGyro,
                        particleManager, raceScene, replayVcr, 0, 1),
                    -1)) {
                sprintf(message, "Ghost Bike not loaded\n");
            }
            replayVcr->SetRacer(0, 0, recordIndex, LpGame->mode.profileName, bikeFile,
                                               riderFile, bikeTexture, riderTexture, aiRacers[0]->engineSize,
                                               (unsigned char)aiRacers[0]->fourStroke,
                                               LpGame->mode.plateNumber);
            aiRacers[0]->SetSpawnProtection(1, 0, 1);
            aiRacers[0]->Disable();
        } else if (LpGame->mode.raceSettings.aiRacerCount > 0) {
            // The AI racers.
            id = 1;
            aiRacers = new(__FILE__, 1701) KrustyBike*[LpGame->mode.raceSettings.aiRacerCount];
            for (int i = 0; i < LpGame->mode.raceSettings.aiRacerCount; i++)
                aiRacers[i] = NULL;
            for (int n = 0; n < LpGame->mode.raceSettings.aiRacerCount; n++) {
                char aiName[0x10];
                if (LpGame->playingReplay) {
                    replayVcr->GetRacer(&id, &ai, recordIndex, aiName, bikeFile, riderFile,
                                                       recordedBike, recordedRider, &engineSize, &fourStroke,
                                                       &plate);
                    setup = *(BikeEngineSetup*)LpGame->mode.garageOptions;
                    LpGame->ui->ResolveBikeFile(recordedBike, bikeTexture, 0x3f);
                    LpGame->ui->ResolveRiderFile(recordedRider, riderTexture, 0x3f);
                } else {
                    if (LpGame->mode.raceSettings.races > 0 &&
                        LpGame->eventManager->racesRun > 0) {
                        fromEvent = 1;
                        COPY_TEXT(aiName, LpGame->eventManager->results[n + 1].name, 0x10);
                        COPY_TEXT(bikeFile, EventAi(n).bikeModelPath, 0x104);
                    } else {
                        COPY_TEXT(aiName, names[n], 0x10);
                        sprintf(bikeFile, "%s\\%s", resources, UiManufacturer(UiBike(bikes[n]).manufacturer).modelFile);
                    }
                    ai = 1;
                    if (!LpGame->sceneObject->OpenArchiveFile(stream, bikeFile, "rb",
                                                                                   (int)bikeFile)) {
                        sprintf(message, "No Net Bike MCF found in resources.  Aborting.\n");
                        delete stream;
                        Release();
                        return 0;
                    }
                    setup = *(BikeEngineSetup*)LpGame->mode.garageOptions;
                    if (fromEvent) {
                        engineSize = EventAi(n).engineSize;
                        fourStroke = EventAi(n).fourStroke;
                        skill = EventAi(n).skill;
                    } else {
                        engineSize = UiBike(bikes[n]).engineSize;
                        fourStroke = UiBike(bikes[n]).fourStroke;
                        if (LpGame->mode.raceSettings.eventType == kEventStunt)
                            RandomSkill(skill, aiSettings[5], aiSettings[6]);
                        else
                            RandomSkill(skill, aiSettings[0], aiSettings[1]);
                    }
                    float r = rand() * (1.0f / 32768.0f);
                    plate = 101 - (int)(r * -898.0f);
                }
                WriteRelativePositions(&position, &direction, event, order[n + 1]);
                setup.engineSize = engineSize;
                setup.fourStroke = fourStroke;
                int bikeClass = BikeClassOf(setup.engineSize);
                setup.rpmLowerLimit = LpGame->ui->rpmLowerLimit[bikeClass];
                setup.rpmUpperLimit = LpGame->ui->rpmUpperLimit[bikeClass];
                for (int k = 0; k < 11; k++)
                    setup.presetCurve[k] = LpGame->ui->standardCurves[bikeClass][0][k];
                setup.rpmStep = (setup.rpmUpperLimit - setup.rpmLowerLimit) / 10;
                setup.weight = LpGame->ui->weight[bikeClass];
                KrustyBike* racer = new(__FILE__, 1816) KrustyBike(1);
                aiRacers[n] = racer;
                if (!AppendChild(racer->Load(
                                               owner, empty, bikeFile, riderFile, lights, textures, position,
                                               direction, up, terrain, NULL, ai, 0, this, aiName, 0, id, (const KbBikeSetup*)&setup, 1, 1,
                                               particleManager, raceScene, replayVcr, skill, 1),
                                           -1)) {
                    sprintf(message, "AI Bike%d not loaded\n", n);
                }
                if (LpGame->playingReplay) {
                    char text[0x40];
                    COPY_TEXT(text, bikeTexture, 0x40);
                    LpGame->ui->ResolveBikeFile(text, bikeTexture, 0x3f);
                    static_cast<D3DIMSoultreeObject*>(aiRacers[n]->modelNode)->ReplaceMaterialTexture(0, bikeTexture, textures);
                    COPY_TEXT(text, riderTexture, 0x40);
                    LpGame->ui->ResolveRiderFile(text, riderTexture, 0x3f);
                    static_cast<D3DIMSoultreeObject*>(aiRacers[n]->riderCharacter->modelNode)->ReplaceMaterialTexture(0, riderTexture, textures);
                    aiRacers[n]->plateNumber = plate;
                    recordIndex++;
                } else if (fromEvent) {
                    LpGame->ui->ResolveBikeFile(EventAi(n).bikeTexture, bikeTexture, 0x3f);
                    static_cast<D3DIMSoultreeObject*>(aiRacers[n]->modelNode)->ReplaceMaterialTexture(0, bikeTexture, textures);
                    LpGame->ui->ResolveRiderFile(EventAi(n).riderTexture, riderTexture, 0x3f);
                    static_cast<D3DIMSoultreeObject*>(aiRacers[n]->riderCharacter->modelNode)->ReplaceMaterialTexture(0, riderTexture, textures);
                    aiRacers[n]->plateNumber = plate;
                } else {
                    LpGame->ui->ResolveBikeFile(UiBike(bikes[n]).texture, bikeTexture, 0x3f);
                    static_cast<D3DIMSoultreeObject*>(aiRacers[n]->modelNode)->ReplaceMaterialTexture(0, bikeTexture, textures);
                    LpGame->ui->ResolveRiderFile(UiRider(riders[n]).modelFile, riderTexture,
                                                                     0x3f);
                    static_cast<D3DIMSoultreeObject*>(aiRacers[n]->riderCharacter->modelNode)->ReplaceMaterialTexture(0, riderTexture, textures);
                    aiRacers[n]->plateNumber = plate;
                }
                if (!LpGame->mode.raceSettings.treeCollision) {
                    aiRacers[n]->collisionObject->ignoreVegetation = 1;
                    ((CollisionObject*)aiRacers[n]->frontWheel)->ignoreVegetation = 1;
                    ((CollisionObject*)aiRacers[n]->rearWheel)->ignoreVegetation = 1;
                }
                if (replayVcr && LpGame->useReplayTape && !LpGame->playingReplay) {
                    replayVcr->SetRacer(id, 1, recordIndex++, aiName, path, riderFile, bikeTexture,
                                                       riderTexture, aiRacers[n]->engineSize,
                                                       (unsigned char)aiRacers[n]->fourStroke, plate);
                }
                id++;
                if (LpGame->mode.raceSettings.raceMode == kRaceModeTournament &&
                    LpGame->mode.raceSettings.races > 0 &&
                    !LpGame->eventManager->racesRun) {
                    strcpy(EventAi(n).bikeTexture, bikeTexture);
                    strcpy(EventAi(n).riderTexture, riderTexture);
                    strcpy(EventAi(n).bikeModelPath, bikeFile);
                    EventAi(n).engineSize = engineSize;
                    EventAi(n).fourStroke = fourStroke;
                    EventAi(n).skill = skill;
                }
            }
        }
    } else {
        // A network race: the AI racers this host runs.
        id = 1;
        if (LpGame->mode.raceSettings.aiRacerCount > 0) {
            aiRacers = new(__FILE__, 1904) KrustyBike*[LpGame->mode.raceSettings.aiRacerCount];
            for (i = 0; i < racerCount; i++) {
                int other = GridPlayer(i).playerId;
                if (other != playerId || !GridPlayer(i).racerIndex)
                    continue;
                int j;
                for (j = 0; j < LpGame->mode.racerCount; j++) {
                    if (other == LpGame->mode.racers[j].networkPlayerId && LpGame->mode.racers[j].racerIndex != 0 && !used[j]) {
                        used[j] = 1;
                        break;
                    }
                }
                WriteRelativePositions(&position, &direction, event, i + 1);
                setup = *(BikeEngineSetup*)LpGame->mode.garageOptions;
                setup.engineSize = LpGame->mode.racers[j].engineSize;
                setup.fourStroke = LpGame->mode.racers[j].fourStroke;
                int bikeClass = BikeClassOf(setup.engineSize);
                setup.rpmLowerLimit = LpGame->ui->rpmLowerLimit[bikeClass];
                setup.rpmUpperLimit = LpGame->ui->rpmUpperLimit[bikeClass];
                for (int k = 0; k < 11; k++)
                    setup.presetCurve[k] = LpGame->ui->standardCurves[bikeClass][0][k];
                setup.rpmStep = (setup.rpmUpperLimit - setup.rpmLowerLimit) / 10;
                setup.weight = LpGame->ui->weight[bikeClass];
                KrustyBike* racer = new(__FILE__, 1935) KrustyBike(1);
                racerSlots[j] = racer;
                if (!AppendChild(racer->Load(
                                               owner, empty, LpGame->mode.racers[j].bikeModelName, riderFile, lights, textures,
                                               position, direction, up, terrain, NULL, (char)LpGame->mode.racers[j].racerIndex, 0,
                                               this, LpGame->mode.racers[j].playerName, 0, LpGame->mode.racers[j].networkPlayerId, (const KbBikeSetup*)&setup, 0, 1,
                                               particleManager, raceScene, replayVcr, 0, 1),
                                           -1)) {
                    sprintf(message, "Net Bike%d not loaded\n", j);
                }
                static_cast<D3DIMSoultreeObject*>(racerSlots[j]->modelNode)->ReplaceMaterialTexture(0, LpGame->mode.racers[j].bikeName, textures);
                static_cast<D3DIMSoultreeObject*>(racerSlots[j]->riderCharacter->modelNode)->ReplaceMaterialTexture(0, LpGame->mode.racers[j].riderName, textures);
                if (!LpGame->mode.raceSettings.treeCollision) {
                    racerSlots[j]->collisionObject->ignoreVegetation = 1;
                    ((CollisionObject*)racerSlots[j]->frontWheel)->ignoreVegetation = 1;
                    ((CollisionObject*)racerSlots[j]->rearWheel)->ignoreVegetation = 1;
                }
                if (replayVcr && LpGame->useReplayTape && !LpGame->playingReplay) {
                    replayVcr->SetRacer(LpGame->mode.racers[j].networkPlayerId, (char)LpGame->mode.racers[j].racerIndex, recordIndex++,
                                                       LpGame->mode.racers[j].playerName, LpGame->mode.racers[j].bikeModelName, riderFile,
                                                       LpGame->mode.racers[j].bikeName, LpGame->mode.racers[j].riderName,
                                                       racerSlots[j]->engineSize,
                                                       (unsigned char)racerSlots[j]->fourStroke,
                                                       LpGame->mode.racers[j].plateNumber);
                }
                aiRacers[id - 1] = racerSlots[j];
                id++;
            }
        }
        // Every racer's collisions against every other racer's.
        for (int a = 0; a < racerCount; a++) {
            if (!racerSlots[a]->isRemote)
                continue;
            for (int b = 0; b < racerCount; b++) {
                if (a == b)
                    continue;
                if (racerSlots[b]->isRemote) {
                    racerSlots[a]->bikeCollision->AddIgnoredOwner(racerSlots[b]->bikeCollision);
                    racerSlots[a]->bikeCollision->AddIgnoredOwner(racerSlots[b]->bikeAndRiderCollision);
                    racerSlots[a]->bikeCollision->AddIgnoredOwner(racerSlots[b]->frontWheel);
                    racerSlots[a]->bikeCollision->AddIgnoredOwner(racerSlots[b]->rearWheel);
                    racerSlots[a]->bikeCollision->AddIgnoredOwner(racerSlots[b]->wrecker->collisionModel);
                    racerSlots[a]->bikeAndRiderCollision->AddIgnoredOwner(racerSlots[b]->bikeCollision);
                    racerSlots[a]->bikeAndRiderCollision->AddIgnoredOwner(racerSlots[b]->bikeAndRiderCollision);
                    racerSlots[a]->bikeAndRiderCollision->AddIgnoredOwner(racerSlots[b]->frontWheel);
                    racerSlots[a]->bikeAndRiderCollision->AddIgnoredOwner(racerSlots[b]->rearWheel);
                    racerSlots[a]->bikeAndRiderCollision->AddIgnoredOwner(racerSlots[b]->wrecker->collisionModel);
                }
                ((CollisionObject*)racerSlots[a]->frontWheel)->AddIgnoredOwner(racerSlots[b]->bikeCollision);
                ((CollisionObject*)racerSlots[a]->frontWheel)->AddIgnoredOwner(racerSlots[b]->bikeAndRiderCollision);
                ((CollisionObject*)racerSlots[a]->frontWheel)->AddIgnoredOwner(racerSlots[b]->frontWheel);
                ((CollisionObject*)racerSlots[a]->frontWheel)->AddIgnoredOwner(racerSlots[b]->rearWheel);
                ((CollisionObject*)racerSlots[a]->frontWheel)->AddIgnoredOwner(racerSlots[b]->wrecker->collisionModel);
                ((CollisionObject*)racerSlots[a]->rearWheel)->AddIgnoredOwner(racerSlots[b]->bikeCollision);
                ((CollisionObject*)racerSlots[a]->rearWheel)->AddIgnoredOwner(racerSlots[b]->bikeAndRiderCollision);
                ((CollisionObject*)racerSlots[a]->rearWheel)->AddIgnoredOwner(racerSlots[b]->frontWheel);
                ((CollisionObject*)racerSlots[a]->rearWheel)->AddIgnoredOwner(racerSlots[b]->rearWheel);
                ((CollisionObject*)racerSlots[a]->rearWheel)->AddIgnoredOwner(racerSlots[b]->wrecker->collisionModel);
                racerSlots[a]->wrecker->collisionModel->AddIgnoredOwner(racerSlots[b]->bikeCollision);
                racerSlots[a]->wrecker->collisionModel->AddIgnoredOwner(racerSlots[b]->bikeAndRiderCollision);
                racerSlots[a]->wrecker->collisionModel->AddIgnoredOwner(racerSlots[b]->frontWheel);
                racerSlots[a]->wrecker->collisionModel->AddIgnoredOwner(racerSlots[b]->rearWheel);
                racerSlots[a]->wrecker->collisionModel->AddIgnoredOwner(
                    racerSlots[b]->wrecker->collisionModel);
            }
        }
    }
    if (riders)
        DebugFree(riders, __FILE__, 2039);
    if (bikes)
        DebugFree(bikes, __FILE__, 2040);
    if (names)
        DebugFree(names, __FILE__, 2041);
    delete stream;
    return 1;
}

BikeRace::~BikeRace()
{
    if (racerSlots != NULL) {
        delete racerSlots;
        racerSlots = NULL;
    }
    if (aiRacers != NULL) {
        if (LpGame->InProCircuitCareer()) {
            DebugFree(aiRacers, __FILE__, 2057);
        } else {
            delete aiRacers;
        }
        aiRacers = NULL;
    }
    Track* track = raceTrack;
    if (track != NULL) {
        if (track->startNode != NULL) {
            track->FreeReachableNodes(&track->startNode);
        }
        delete track;
    }
    FreeGateList();
    if (statusList != NULL) {
        FreeStatusList(statusList);
        statusList = NULL;
    }
    if (vcrFile != NULL) {
        delete vcrFile;
        vcrFile = NULL;
        if (LpGame->playingReplay) {
            raceCamera->cameraState = savedCameraState;
            raceCamera->SaveCameraState();
        }
        LpGame->playingReplay = 0;
        LpGame->useReplayTape = 0;
    }
    while (gateList != NULL) {
        RaceGate* node = gateList;
        gateList = node->nextGate;
        DebugFree(node, __FILE__, 2094);
    }
}

int BikeRace::AppendNode(int index, RaceGatePose* source,
                         RaceGate*** tail, float scale, float height)
{
    RaceGate* node =
        (RaceGate*)DebugCalloc(1, sizeof(RaceGate), __FILE__, 2112);
    if (node == NULL) {
        return 0;
    }
    RaceGatePose* record = &source[index];
    node->center.x = record->center.x;
    node->center.y = record->center.y;
    node->center.z = record->center.z;
    node->direction.x = record->direction.x;
    node->direction.y = record->direction.y;
    node->direction.z = record->direction.z;
    node->width = scale;
    node->height = height;
    node->halfExtents.y = 0.0f;
    node->halfExtents.x = scale * node->direction.z * 0.5f;
    node->halfExtents.z = scale * node->direction.x * -0.5f;
    **tail = node;
    *tail = &node->nextGate;
    return 1;
}

int BikeRace::BuildNodeList(RaceGateEvent* owner)
{
    int count = owner->gateCount;
    RaceGatePose* sources = owner->gateSources;
    RaceGate** tail = &gateList;
    for (int i = 0; i < count; i++) {
        RaceGateObject* entry = owner->gateEntries[i];
        if (!AppendNode(i, sources, &tail, entry->width, entry->height)) {
            return 0;
        }
    }
    return 1;
}

int BikeRace::UpdateTrackSeparation()
{
    if (raceTrack != NULL && raceTrack->DistanceAlong(finishProbe.trackPos, startProbe.trackPos) > 0.0f) {
        startBeforeFinish = 0;
    } else {
        startBeforeFinish = 1;
    }
    return startBeforeFinish;
}

int BikeRace::SetPaused(int value)
{
    GameObject::SetPaused(value);
    JoystickDevice* joystick = LpGame->controlInterface->activeJoystick;
    if (joystick != NULL && LpGame->mode.forceFeedback) {
        joystick->PauseForceFeedback(value);
    }
    return 1;
}

void BikeRace::SetSceneTime(float time)
{
    raceScene->RestartAllEntries(time);
}

static inline float MaxFloat(float a, float b)
{
    return max(a, b);
}

int BikeRace::Tick(float frameTime)
{
    if (!LpGame->uiInteractionBlocked) {
        if (raceCamera->vehicleMode &&
            raceCamera->bike->outOfRace != 0) {
            NextCameraTarget(0, 1, 0);
        }
        if (!LpGame->paused) {
            if (LpGame->mode.forceFeedback) {
                localRacer->UpdateForceFeedback();
            }
            if (LpGame->mode.raceSettings.raceMode == kRaceModeGhostRace) {
                unsigned short lap = (unsigned short)localRacer->lapCount;
                if (ghostLap != lap && (!startBeforeFinish || lap > 0)) {
                    RestartReplay();
                    ghostLap = (unsigned short)localRacer->lapCount;
                    replayTime = 0;
                    replayFrames = 0;
                    replayLength = 0;
                    replayLengthFrames = 0;
                    recordTickTime = 0;
                    recordTickCount = 0;
                    recordTickRecordCount = 0;
                    localRacer->recordState.timer = FLT_MAX / 2;
                } else {
                    replayTime += LpGame->frameTime;
                    replayFrames++;
                    if (replayLength != ghostTimeLimit) {
                        replayLength += LpGame->frameTime;
                        replayLengthFrames++;
                    }
                    if (replayLength > ghostTimeLimit) {
                        replayLength = ghostTimeLimit;
                        TextQueueOverlay* overlay = LpGame->eventManager->FindTextQueue();
                        char text[0x100];
                        LpGame->LoadResourceString(0x14de, text, 0x80);
                        TextQueueMessage* message = new (__FILE__, 2239) TextQueueMessage(text, 3.25f);
                        if (message != NULL) {
                            overlay->ReplaceHeadMessage(message);
                            delete message;
                        }
                    } else {
                        recorderTickElapsed += LpGame->frameTime;
                        recorderTickDue = recorderTickElapsed >= LpGame->shortRecordPacketIntervalSeconds;
                        if (recorderTickDue) {
                            recorderTickElapsed -= LpGame->shortRecordPacketIntervalSeconds;
                            recordTickTime = replayLength;
                            recordTickCount++;
                            recordTickRecordCount = 1;
                            if (replayVcr != NULL) {
                                replayVcr->QueueRecord(-1, 0, &recordTickTime, 0xc);
                            }
                        }
                    }
                }
            }
            if (LpGame->useReplayTape) {
                if (!replayPaused) {
                    if (replayMode == 8) {
                        replayTime += LpGame->frameTime * LpGame->replaySpeed;
                        replayFrames += (int)LpGame->replaySpeed;
                    } else if (replayMode == 9) {
                        replayTime += LpGame->frameTime * LpGame->replaySpeed;
                        replayFrames += (int)LpGame->replaySpeed;
                    } else if (replayMode != 11) {
                        replayTime += LpGame->frameTime;
                        replayFrames++;
                        if (replayLength != recordTimeLimit) {
                            replayLength += LpGame->frameTime;
                            replayLengthFrames++;
                        }
                    }
                    replayVcr->SetReplayLength(replayLength, 0);
                    if (replayMode == 4) {
                        if (appliedReplayMode != 4) {
                            appliedReplayMode = 4;
                            if (LpGame->mode.soundOn) {
                                if (LpGame->eventManager->FindRaceMode()->auralScape != NULL) {
                                    LpGame->eventManager->FindRaceMode()->auralScape->Enable();
                                }
                                LpGame->childRoot->EnableByClassName("SoundGroup");
                            }
                            if (LpGame->mode.particlesOn) {
                                LpGame->childRoot->EnableByClassName("ParticleManager");
                                LpGame->childRoot->EnableByClassName("DirtParticleEmitter");
                                LpGame->childRoot->EnableByClassName("DustParticleEmitter");
                                LpGame->childRoot->EnableByClassName("DirtChunkParticleEmitter");
                                LpGame->childRoot->EnableByClassName("SteamParticleEmitter");
                            }
                            if (LpGame->mode.shadowsOn) {
                                LpGame->childRoot->EnableByClassName("ProjectedShadow");
                                LpGame->childRoot->EnableByClassName("TerrainShadow");
                                LpGame->childRoot->EnableByClassName("D3DIMSoultreeShadow");
                            }
                        }
                    } else if (appliedReplayMode != replayMode) {
                        appliedReplayMode = replayMode;
                        if (LpGame->eventManager->FindRaceMode()->auralScape != NULL) {
                            LpGame->eventManager->FindRaceMode()->auralScape->Disable();
                        }
                        LpGame->childRoot->DisableByClassName("SoundGroup");
                        LpGame->childRoot->DisableByClassName("ParticleManager");
                        LpGame->childRoot->DisableByClassName("DirtParticleEmitter");
                        LpGame->childRoot->DisableByClassName("DustParticleEmitter");
                        LpGame->childRoot->DisableByClassName("DirtChunkParticleEmitter");
                        LpGame->childRoot->DisableByClassName("SteamParticleEmitter");
                        LpGame->childRoot->DisableByClassName("ProjectedShadow");
                        LpGame->childRoot->DisableByClassName("TerrainShadow");
                        LpGame->childRoot->DisableByClassName("D3DIMSoultreeShadow");
                    }
                }
                if (!LpGame->playingReplay && isRacing) {
                    if (replayLength > recordTimeLimit) {
                        replayLength = recordTimeLimit;
                        TextQueueOverlay* overlay = LpGame->eventManager->FindTextQueue();
                        char text[0x100];
                        LpGame->LoadResourceString(0x14dd, text, 0x80);
                        TextQueueMessage* message = new (__FILE__, 2322) TextQueueMessage(text, 3.25f);
                        if (message != NULL) {
                            overlay->ReplaceHeadMessage(message);
                            delete message;
                        }
                    } else {
                        recorderTickElapsed += LpGame->frameTime;
                        recorderTickDue = recorderTickElapsed >= LpGame->shortRecordPacketIntervalSeconds;
                        if (recorderTickDue) {
                            recorderTickElapsed -= LpGame->shortRecordPacketIntervalSeconds;
                            recordTickTime = replayLength;
                            recordTickCount++;
                            TrackGameViewOwner* owner = LpGame->tagEvent;
                            if (owner != NULL && owner->ball != NULL && owner->followedRacer == NULL) {
                                recordTickRecordCount = CountRaceRacers() + 1;
                            } else {
                                recordTickRecordCount = CountRaceRacers();
                            }
                            int camera = LpGame->mode.raceSettings.eventType;
                            if (camera == 0 || (camera == 4 && LpGame->mode.raceSettings.stuntMode)) {
                                if (recordTickCount % 20 == 0) {
                                    scoreRecordDue = true;
                                    recordTickRecordCount *= 2;
                                } else {
                                    scoreRecordDue = false;
                                }
                            }
                            if (replayVcr != NULL) {
                                replayVcr->QueueRecord(-1, 0, &recordTickTime, 0xc);
                            }
                        }
                    }
                }
                if (replayVcr != NULL && replayVcr->sceneTimePending) {
                    SetSceneTime(replayVcr->pendingSceneTime);
                    replayVcr->sceneTimePending = 0;
                }
            }
            if (networkStartPending) {
                if (!startStampSent) {
                    TimeStampMessage stamp;
                    stamp.timeStamp = ReadClock();
                    LpGame->LpNetworkInterface->Send(
                        0x84, &stamp, 8, LpGame->LpNetworkInterface->localPlayer, 0);
                    startStampSent = true;
                }
            }
            if (networkStartPending) {
                int ready = 1;
                int self = LpGame->LpNetworkInterface->localPlayer;
                for (int i = 0; i < LpGame->mode.racerCount; i++) {
                    int id = LpGame->mode.racers[i].networkPlayerId;
                    if (id != self) {
                        NetPlayer* player = LpGame->LpNetworkInterface->FindPlayer(id);
                        if (!LpGame->mode.racers[i].hasLeft && player != NULL) {
                            ready = 0;
                        } else {
                            racerSlots[i]->Enable();
                            for (int j = 0; j < LpGame->networkAiRacerCount + LpGame->playerCount; j++) {
                                if (racerSlots[j]->netId == id) {
                                    racerSlots[j]->Enable();
                                }
                            }
                        }
                        if (player == NULL) {
                            racerSlots[i]->Disable();
                            for (int j = 0; j < LpGame->networkAiRacerCount + LpGame->playerCount; j++) {
                                if (racerSlots[j]->netId == id) {
                                    racerSlots[j]->Disable();
                                }
                            }
                        }
                    }
                }
                if (ready) {
                    ResetStartCountdown();
                    networkStartPending = false;
                    LpGame->LpNetworkInterface->StopKeepAlive();
                    if (LpGame->playerCount > 1) {
                        int count = LpGame->mode.raceSettings.multiplayerAiRacerCount + LpGame->playerCount;
                        for (int k = 0; k < count; k++) {
                            racerSlots[k]->SetSpawnProtection(1, racerSlots[k]->GetSpawnProtectionDuration(), 0);
                        }
                    }
                }
            } else {
                Vector3 position;
                if (isRacing) {
                    if (startGate != NULL && startGate->isEnabled &&
                        startGateTimer > 0.0f) {
                        startGateTimer -= LpGame->frameTime;
                        if (startGateTimer <= 0.0f) {
                            startGateTimer = 0;
                            raceScene->RestartEntry(startGateEntry, 0.0f, 0, 0);
                            startGate->Disable();
                            if (!raceCamera->vehicleMode && targetEntry == startGateEntry) {
                                NextCameraTarget(1, 1, 0);
                            }
                            if (startGate->collisionObject != NULL) {
                                startGate->collisionObject->Release();
                                startGate->collisionObject = NULL;
                            }
                        }
                    }
                } else {
                    startCountdown -= LpGame->frameTime;
                    if (startCountdown <= 0.0f || AnyRacerRemote()) {
                        startCountdown = 0;
                        isRacing = true;
                        raceScene->holdAnimations = 0;
                        if (startGate != NULL) {
                            raceScene->EnableAutomaticSequence(startGateEntry);
                            startGateTimer = 5.0f;
                        }
                        if (LpGame->playerCount > 1) {
                            int self = LpGame->LpNetworkInterface->localPlayer;
                            int count = LpGame->mode.raceSettings.multiplayerAiRacerCount + LpGame->playerCount;
                            for (int i = 0; i < count; i++) {
                                if (LpGame->mode.racers[i].networkPlayerId == self) {
                                    (Vector3&)racerSlots[i]->velocity = kVec3Zero;
                                    racerSlots[i]->linearSpeed = 0;
                                }
                            }
                        }
                        replayTime = 0;
                        replayFrames = 0;
                        replayLength = 0;
                        replayLengthFrames = 0;
                        if (thirtySecondMan != NULL) {
                            raceScene->RestartEntry(thirtySecondManEntry, 0.0f, 0, 0);
                            thirtySecondMan->Disable();
                            if (!raceCamera->vehicleMode && targetEntry == thirtySecondManEntry) {
                                NextCameraTarget(1, 1, 0);
                            }
                            if (thirtySecondMan->collisionObject != NULL) {
                                thirtySecondMan->collisionObject->Release();
                                thirtySecondMan->collisionObject = NULL;
                            }
                        }
                        switch (LpGame->mode.raceSettings.eventType) {
                        case kEventNationals:
                            chatOverlay = (ChatOverlay*)LpGame->nationalEvent->chatOverlay;
                            break;
                        case kEventSupercross:
                            chatOverlay = (ChatOverlay*)LpGame->supercrossEvent->chatOverlay;
                            break;
                        case kEventStunt:
                            chatOverlay = (ChatOverlay*)LpGame->quarryEvent->chatOverlay;
                            break;
                        case kEventBaja:
                        case kEventEnduro:
                            chatOverlay = (ChatOverlay*)LpGame->bajaEnduroEvent->chatOverlay;
                            break;
                        case kEventTag:
                            chatOverlay = (ChatOverlay*)LpGame->tagEvent->chatOverlay;
                            break;
                        }
                    }
                }
                GameObject::Tick(frameTime);
                int camera = LpGame->mode.raceSettings.eventType;
                if (camera == 3 || camera == 2 || camera == 5 || camera == 1 || camera == 0) {
                    Track* track = raceTrack;
                    if ((track != NULL || gateList != NULL || camera == 0) && isRacing && !restartPending &&
                        localRacer != NULL) {
                        int keepRacing = LpGame->mode.raceSettings.raceMode == kRaceModePractice ||
                                         LpGame->mode.raceSettings.raceMode == kRaceModeGhostRace;
                        if (!LpGame->playingReplay) {
                            if (camera == 1 || camera == 5) {
                                UpdateGateRace(&statusList, gateList, LpGame->frameTime,
                                                      LpGame->mode.raceSettings.lapCount, keepRacing);
                            } else if (camera == 0) {
                                RankByScore(keepRacing);
                            } else {
                                UpdateLapRace(&statusList, track, LpGame->frameTime, &startProbe,
                                                      &finishProbe, LpGame->mode.raceSettings.lapCount,
                                                      keepRacing);
                            }
                        }
                    }
                }
                if (isRacing && restartPending) {
                    restartPending = false;
                    isRacing = false;
                }
                if (youIndicator != NULL && youIndicator->isEnabled) {
                    position = (Vector3&)localRacer->centerOfMass;
                    position.y += 4.25f;
                    ((ArcadeObject*)youIndicator)->SetPosition(&position);
                }
                if (chatHideTimer > 0.0f && LpGame->mode.chatInputLine != 1) {
                    chatHideTimer -= LpGame->frameTime;
                    if (chatHideTimer <= 0.0f) {
                        chatHideTimer = 0;
                        if (chatOverlay != NULL) {
                            chatOverlay->typingEnabled = 0;
                            chatOverlay->HideInputLine();
                        }
                        chatOpen = false;
                    }
                }
                if (flagGirl != NULL && localRacer->statusNode->progressPos.node != NULL) {
                    int laps = LpGame->mode.raceSettings.lapCount;
                    int lap = (unsigned short)localRacer->lapCount;
                    int last = lap == laps - 1;
                    int previous = lap == laps - 2;
                    if (previous || last) {
                        float toFinish = raceTrack->DistanceAlong(localRacer->statusNode->progressPos,
                                                                            finishProbe.trackPos);
                        float fromFinish = raceTrack->DistanceAlong(finishProbe.trackPos,
                                                                              localRacer->statusNode->progressPos);
                        if (flagGirlState && localRacer->hasFinished && fromFinish > 100.0f) {
                            ReplaceMeshId(flagGirl, 1, 2);
                            flagGirl->SetMotionByName("Stand");
                            flagGirlState = 0;
                        } else if ((previous && toFinish < 300.0f) || (last && fromFinish < 100.0f)) {
                            if (flagGirlState != 1) {
                                ReplaceMeshId(flagGirl, 1, 2);
                                flagGirlState = 1;
                                flagGirl->SetMotionByName("FlagStart");
                            } else if (flagGirl->motionStopped) {
                                flagGirl->SetMotionByName("FlagLoop");
                            }
                        } else if (flagGirlState && flagGirlState < 3 &&
                                   ((previous && toFinish > 100.0f) || (last && fromFinish > 100.0f))) {
                            flagGirl->SetMotionByName("Stand");
                            flagGirlState = 0;
                        } else if ((last && toFinish < 300.0f) || (localRacer->hasFinished && fromFinish < 100.0f)) {
                            if (flagGirlState < 3) {
                                ReplaceMeshId(flagGirl, 2, 1);
                                flagGirlState = 3;
                                flagGirl->SetMotionByName("FlagStart");
                            } else if (flagGirl->motionStopped) {
                                flagGirl->SetMotionByName("FlagLoop");
                                flagGirlState = 4;
                            }
                        }
                    }
                    flagGirl->AdvanceMotionInterpolated(frameTime, 0, NULL);
                }
            }
        } else if (replayVcr != NULL) {
            replayVcr->Tick(frameTime);
        }
    }
    if (LpGame->testKey && LpGame->debugOverlay != NULL) {
        if (lodDebugPage < 0) {
            lodDebugPage = LpGame->debugOverlay->NewPage();
        }
        if (LpGame->debugOverlay->shownPage == lodDebugPage) {
            char name[0x20];
            D3DIMSoultreeObject* model;
            int pass = 0;
            if ((signed char)targetKind < 0) {
                strncpy(name,
                        ((BikeRaceManufacturerRecord*)LpGame->ui->manufacturers)
                            [((BikeRaceBikeRecord*)LpGame->ui->bikes)
                                 [LpGame->mode.racerChoice.bikeIndex].manufacturer].modelFile,
                        0x14);
                name[0x14] = 0;
                raceScene->ResolveSltPath(name);
                model = static_cast<D3DIMSoultreeObject*>(localRacer->modelNode);
            } else if (targetKind == 0) {
                strncpy(name, raceScene->staticModels->casters[targetIndex].fileName, 0x14);
                name[0x14] = 0;
                model = raceScene->staticModels->casters[targetIndex].model;
            } else {
                strncpy(name, raceScene->animationTable->entries[targetIndex].fileName, 0x14);
                name[0x14] = 0;
                SceneAnimation* entry = &raceScene->animationTable->entries[targetIndex];
                if (entry->keyFramed) {
                    model = static_cast<D3DIMSoultreeObject*>(entry->character->modelNode);
                } else {
                    model = entry->proceduralObject->carModel;
                }
            }
            do {
                int faces = 0;
                SoultreeLod* group = &model->lodTable[model->currentLod];
                for (int i = 0; i < group->surfaceCount; i++) {
                    faces += group->surfaces[i].faceCount;
                }
                LpGame->debugOverlay->Title(lodDebugPage, "Soultree LOD (%s)", name);
                LpGame->debugOverlay->Print(lodDebugPage, "Current LOD %d out of %d",
                                                                        model->currentLod + 1, model->lodCount);
                LpGame->debugOverlay->Print(lodDebugPage, "Number of Faces = %d", faces);
                if ((signed char)targetKind < 0) {
                    if (g_LodDebugSelectedRow > 5) {
                        if ((pass == 1 && g_LodDebugSelectedRow - 7 > model->lodCount) || g_LodDebugSelectedRow < 2) {
                            LpGame->debugOverlay->SetRowHighlight(lodDebugPage, g_LodDebugSelectedRow + 1, 0);
                            g_LodDebugSelectedRow = 2;
                        }
                    } else if ((pass == 0 && g_LodDebugSelectedRow > model->lodCount) || g_LodDebugSelectedRow < 2) {
                        LpGame->debugOverlay->SetRowHighlight(lodDebugPage, g_LodDebugSelectedRow + 1, 0);
                        g_LodDebugSelectedRow = 9;
                    }
                } else if (g_LodDebugSelectedRow > model->lodCount || g_LodDebugSelectedRow < 2) {
                    LpGame->debugOverlay->SetRowHighlight(lodDebugPage, g_LodDebugSelectedRow + 1, 0);
                    g_LodDebugSelectedRow = 2;
                }
                if (model->lodCount > 1) {
                    int up = LpGame->controlInterface->IsDeviceButtonDown(DIK_DOWN, 0, 0x80, 0);
                    int down = LpGame->controlInterface->IsDeviceButtonDown(DIK_UP, 0, 0x80, 0);
                    int row = g_LodDebugSelectedRow - 1;
                    if (down || up) {
                        if ((signed char)targetKind < 0) {
                            if (g_LodDebugSelectedRow > 5) {
                                if (pass == 1) {
                                    row = g_LodDebugSelectedRow - 8;
                                } else {
                                    row = 99;
                                }
                            } else if (pass == 1) {
                                row = 99;
                            }
                        }
                        switch (row) {
                        case 1:
                            if (model->lodCount > 1) {
                                if (down) {
                                    model->autoLodDistances[0] += 0.05f;
                                } else {
                                    model->autoLodDistances[0] -= 0.05f;
                                    model->autoLodDistances[0] = MaxFloat(model->autoLodDistances[0], 0.0f);
                                }
                            }
                            break;
                        case 2:
                            if (model->lodCount > 2) {
                                if (down) {
                                    model->autoLodDistances[1] += 0.05f;
                                } else {
                                    model->autoLodDistances[1] -= 0.05f;
                                    model->autoLodDistances[1] = MaxFloat(model->autoLodDistances[1], 0.0f);
                                }
                            }
                            break;
                        case 3:
                            if (model->lodCount > 3) {
                                if (down) {
                                    model->autoLodDistances[2] += 0.05f;
                                } else {
                                    model->autoLodDistances[2] -= 0.05f;
                                    model->autoLodDistances[2] = MaxFloat(model->autoLodDistances[2], 0.0f);
                                }
                            }
                            break;
                        case 4:
                            if (model->lodCount > 4) {
                                if (down) {
                                    model->autoLodDistances[3] += 0.05f;
                                } else {
                                    model->autoLodDistances[3] -= 0.05f;
                                    model->autoLodDistances[3] = MaxFloat(model->autoLodDistances[3], 0.0f);
                                }
                            }
                            break;
                        }
                    }
                    LpGame->debugOverlay->Print(
                        lodDebugPage, "AutoLOD#0 %.2f", model->lodCount > 1 ? model->autoLodDistances[0] : 0.0f);
                    LpGame->debugOverlay->Print(
                        lodDebugPage, "AutoLOD#1 %.2f", model->lodCount > 2 ? model->autoLodDistances[1] : 0.0f);
                    LpGame->debugOverlay->Print(
                        lodDebugPage, "AutoLOD#2 %.2f", model->lodCount > 3 ? model->autoLodDistances[2] : 0.0f);
                    LpGame->debugOverlay->Print(
                        lodDebugPage, "AutoLOD#3 %.2f", model->lodCount > 4 ? model->autoLodDistances[3] : 0.0f);
                    LpGame->debugOverlay->SetRowHighlight(lodDebugPage, g_LodDebugSelectedRow + 1, 1);
                }
                if ((signed char)targetKind >= 0) {
                    break;
                }
                COPY_TEXT(name, "rider.slt", 0x20);
                model = static_cast<D3DIMSoultreeObject*>(localRacer->riderCharacter->modelNode);
            } while (++pass < 2);
        }
    }
    return 1;
}

int BikeRace::AnyRacerRemote()
{
    if (LpGame->playerCount > 1) {
        for (int i = 0; i < LpGame->mode.racerCount; i++) {
            if (racerSlots[i]->ReceivedPositionChanged()) {
                return 1;
            }
        }
    }
    return 0;
}

void BikeRace::ReplaceMeshId(D3DIMSoultreeCharacter* character, int from, int to)
{
    for (int i = 0; i < reinterpret_cast<D3DIMSoultreeObject*>(character->modelNode)->lodCount; i++) {
        for (int j = 0; j < reinterpret_cast<D3DIMSoultreeObject*>(character->modelNode)->lodTable[i].surfaceCount; j++) {
            for (int k = 0; k < reinterpret_cast<D3DIMSoultreeObject*>(character->modelNode)->lodTable[i].surfaces[j].materials.count; k++) {
                if (reinterpret_cast<D3DIMSoultreeObject*>(character->modelNode)->lodTable[i].surfaces[j].materials.indices[k] == from) {
                    reinterpret_cast<D3DIMSoultreeObject*>(character->modelNode)->lodTable[i].surfaces[j].materials.indices[k] = to;
                }
            }
        }
    }
}

int BikeRace::AimCamera(int caster)
{
    if (raceCamera->vehicleMode) {
        targetKind = 0xff;
        targetIndex = 0;
        if (LpGame->playerCount > 1) {
            raceCamera->bike->modelNode->ClearFlag14c();
            raceCamera->bike->riderCharacter->modelNode->ClearFlag14c();
            raceCamera->StartFollowing(racerSlots[targetRacer]);
            if (raceShadow != NULL) {
                raceShadow->ClearCasters();
                raceShadow->AddCaster(static_cast<D3DIMSoultreeObject*>(racerSlots[targetRacer]->modelNode));
                raceShadow->AddCaster(static_cast<D3DIMSoultreeObject*>(racerSlots[targetRacer]->riderCharacter->modelNode));
            }
            if (LpGame->bajaEnduroEvent != NULL) {
                KrustyBike* racer = racerSlots[targetRacer];
                LpGame->bajaEnduroEvent->SelectLapGates(racer->lapGate,
                                                                          racer->nextLapGate, racer);
            }
        } else if (targetRacer == 0) {
            raceCamera->bike->modelNode->ClearFlag14c();
            raceCamera->bike->riderCharacter->modelNode->ClearFlag14c();
            raceCamera->StartFollowing(localRacer);
            if (raceShadow != NULL) {
                raceShadow->ClearCasters();
                raceShadow->AddCaster(static_cast<D3DIMSoultreeObject*>(localRacer->modelNode));
                raceShadow->AddCaster(static_cast<D3DIMSoultreeObject*>(localRacer->riderCharacter->modelNode));
            }
            if (LpGame->bajaEnduroEvent != NULL) {
                KrustyBike* racer = localRacer;
                LpGame->bajaEnduroEvent->SelectLapGates(racer->lapGate,
                                                                          racer->nextLapGate, racer);
            }
        } else {
            raceCamera->bike->modelNode->ClearFlag14c();
            raceCamera->bike->riderCharacter->modelNode->ClearFlag14c();
            int index = targetRacer - 1;
            raceCamera->StartFollowing(aiRacers[index]);
            if (raceShadow != NULL) {
                raceShadow->ClearCasters();
                raceShadow->AddCaster(static_cast<D3DIMSoultreeObject*>(aiRacers[index]->modelNode));
                raceShadow->AddCaster(static_cast<D3DIMSoultreeObject*>(aiRacers[index]->riderCharacter->modelNode));
            }
            if (LpGame->bajaEnduroEvent != NULL) {
                KrustyBike* racer = aiRacers[index];
                LpGame->bajaEnduroEvent->SelectLapGates(racer->lapGate,
                                                                          racer->nextLapGate, racer);
            }
        }
    } else {
    if (caster) {
        targetKind = 0;
        targetIndex = targetCaster;
        if (raceScene->staticModels != NULL && raceScene->staticModels->casterCount > 0) {
            if (raceShadow != NULL) {
                raceShadow->ClearCasters();
            }
            raceCamera->TargetShadowCaster(
                raceScene->staticModels->casters[targetCaster].model);
        } else {
            raceCamera->vehicleMode = 1;
        }
    } else {
        targetKind = 1;
        targetIndex = targetEntry;
        if (raceScene->animationTable != NULL && raceScene->animationTable->entryCount != 0) {
            if (raceShadow != NULL) {
                raceShadow->ClearCasters();
            }
            SceneAnimation* entry = &raceScene->animationTable->entries[targetEntry];
            if (entry->keyFramed) {
                CollisionCharacter* character = entry->character;
                if (character->isEnabled) {
                    raceCamera->TargetSceneCharacter(character);
                } else {
                    return 0;
                }
            } else {
                CarProcedural* object = entry->proceduralObject;
                if (object->isEnabled) {
                    raceCamera->TargetSceneObject(object);
                } else {
                    return 0;
                }
            }
        } else {
            raceCamera->vehicleMode = 1;
        }
    }
    if (raceCamera->vehicleMode) {
        targetKind = 0xff;
        targetIndex = 0;
    }
    }
    return 1;
}

// Racer `index` in camera order (own racer first, then the AI or remote
// racers).
//! codegen: the player count read at each test -> BIKERACE.md#nextcameratarget
inline KrustyBike* BikeRace::RacerAtIndex(int index)
{
    if (LpGame->playerCount == 1 && index == 0) {
        return localRacer;
    }
    if (LpGame->playerCount > 1 || index < LpGame->playerCount) {
        return racerSlots[index];
    }
    return aiRacers[index - LpGame->playerCount];
}

//! nonmatching -> BIKERACE.md#nextcameratarget
void BikeRace::NextCameraTarget(int forward, int racers, int objects)
{
    int caster;
    if (LpGame->uiInteractionBlocked) {
        return;
    }
    KrustyBikeCamera* camera = raceCamera;
    if ((camera->overrideActive || camera->cameraState == kCameraLookAtTarget) &&
        (camera->cameraState != kCameraLookAtTarget || racers || objects)) {
        return;
    }
    if (camera->vehicleMode != racers) {
        camera->vehicleMode = racers;
        if (AimCamera(objects == 0)) {
            return;
        }
    }
    if (racers) {
        caster = 0;
        int others;
        if (LpGame->playerCount > 1) {
            others = LpGame->networkAiRacerCount;
        } else if (LpGame->mode.raceSettings.raceMode == kRaceModeGhostRace) {
            others = 1;
        } else {
            others = LpGame->mode.raceSettings.aiRacerCount;
        }
        if (LpGame->playerCount == 1 && others == 0) {
            return;
        }
        int old = targetRacer;
        do {
            if (forward) {
                targetRacer++;
            } else {
                targetRacer--;
            }
            if (targetRacer < 0) {
                targetRacer = LpGame->playerCount + others - 1;
            }
            if (targetRacer >= LpGame->playerCount + others) {
                targetRacer = 0;
            }
            if (old == targetRacer) {
                raceCamera->vehicleMode = 1;
                return;
            }
        } while (RacerAtIndex(targetRacer)->outOfRace != 0);
    } else if (objects) {
        caster = 0;
        Scene* scene = raceScene;
        if (scene->animationTable == NULL || scene->animationTable->entryCount <= 0) {
            raceCamera->vehicleMode = 1;
            return;
        }
        int hidden = 1;
        int old = targetEntry;
        do {
            if (forward) {
                targetEntry++;
            } else {
                targetEntry--;
            }
            if (targetEntry < 0) {
                targetEntry = scene->animationTable->entryCount - 1;
            }
            if (targetEntry >= scene->animationTable->entryCount) {
                targetEntry = 0;
            }
            SceneAnimation* entry = &scene->animationTable->entries[targetEntry];
            if (entry->keyFramed) {
                if (entry->character->isEnabled) {
                    hidden = entry->excludeFromCameraIteration;
                } else {
                    hidden = 1;
                }
            } else if (entry->proceduralObject->isEnabled) {
                hidden = entry->excludeFromCameraIteration;
            } else {
                hidden = 1;
            }
            if (old == targetEntry) {
                KrustyBikeCamera* view = raceCamera;
                if (view->targetCharacter != NULL || view->targetCar != NULL) {
                    return;
                }
                entry = &scene->animationTable->entries[targetEntry];
                if (entry->keyFramed) {
                    if (!entry->character->isEnabled) {
                        view->vehicleMode = 1;
                        return;
                    }
                } else if (!entry->proceduralObject->isEnabled) {
                    view->vehicleMode = 1;
                    return;
                }
                AimCamera(caster);
                return;
            }
        } while (hidden);
    } else {
        caster = 1;
        SceneStaticModels* casters = raceScene->staticModels;
        if (casters == NULL || casters->casterCount <= 0) {
            raceCamera->vehicleMode = 1;
            return;
        }
        int old = targetCaster;
        targetCaster = forward ? old + 1 : old - 1;
        if (targetCaster < 0) {
            targetCaster = raceScene->staticModels->casterCount - 1;
        }
        if (targetCaster >= raceScene->staticModels->casterCount) {
            targetCaster = 0;
        }
        if (old == targetCaster && raceCamera->targetCaster != NULL) {
            return;
        }
    }
    AimCamera(caster);
}

void BikeRace::ToggleReplayPause(int pauseOnly)
{
    if (pauseOnly) {
        if (replayPaused) {
            return;
        }
        replayPaused = true;
    } else {
        replayPaused = !replayPaused;
    }
    LpGame->paused = replayPaused;
}

int BikeRace::OnChar(int character)
{
    if (chatOpen && chatOverlay != NULL && chatOverlay->HandleChatKey(character, &character)) {
        if (character == 0) {
            chatHideTimer = 10.0f;
        }
        return 1;
    }
    return 0;
}

int BikeRace::OnControlPress(ControlEvent* event, InputButtonState* entry)
{
    int result;
    if (LpGame->LpNetworkInterface != NULL && event->kind == 0) {
        LpGame->controlInterface->keyboard->ModifierHolds(0xc);
    }
    if (chatOpen && chatOverlay != NULL) {
        if (event->control == DIK_ESCAPE && event->kind == 0) {
            chatHideTimer = 0.1f;
            chatOverlay->typingEnabled = 0;
            chatOpen = false;
            return 1;
        }
        if (chatOverlay->HandleChatInput(event, entry, &result)) {
            return 1;
        }
    }
    if (GameObject::OnControlPress(event, entry)) {
        return 1;
    }
    if (!chatOpen && LpGame->uiInteractionBlocked) {
        return 0;
    }
    if (event->kind == 0) {
        switch (event->control) {
        case DIK_SLASH:
            if (LpGame->playerCount > 1) {
                KeyboardDevice* keyboard = LpGame->controlInterface->keyboard;
                if (!keyboard->IsButtonDown(DIK_LSHIFT, 0x3f, NULL) &&
                    !LpGame->controlInterface->keyboard->IsButtonDown(DIK_RSHIFT, 0x3f, NULL)) {
                    if (LpGame->mode.chatInputLine == 2) {
                        break;
                    }
                    if (chatOverlay != NULL) {
                        chatOverlay->ShowInputLine();
                        chatOverlay->typingEnabled = 1;
                    }
                    chatHideTimer = 10.0f;
                    chatOpen = true;
                    return 1;
                }
                LpGame->mode.chatInputLine++;
                if (LpGame->mode.chatInputLine == 3) {
                    LpGame->mode.chatInputLine = 0;
                }
                if (LpGame->mode.chatInputLine == 1 && chatOverlay != NULL) {
                    chatOverlay->ShowInputLine();
                    chatOverlay->typingEnabled = 1;
                    chatOpen = true;
                }
                char title[0x80];
                char value[0x80];
                char text[0x100];
                LpGame->LoadResourceString(0x1428, title, 0x80);
                if (LpGame->mode.chatInputLine == 0) {
                    LpGame->LoadResourceString(0x140b, value, 0x80);
                } else if (LpGame->mode.chatInputLine == 1) {
                    LpGame->LoadResourceString(0x140a, value, 0x80);
                } else if (LpGame->mode.chatInputLine == 2) {
                    LpGame->LoadResourceString(0x140c, value, 0x80);
                }
                sprintf(text, "%s : %s", title, value);
                TextQueueMessage* message = new (__FILE__, 3293) TextQueueMessage(text, 3.25f);
                TextQueueOverlay* overlay;
                switch (LpGame->mode.raceSettings.eventType) {
                case kEventNationals:
                    overlay = LpGame->nationalEvent->textQueue;
                    if (overlay != NULL && message != NULL) {
                        overlay->ReplaceHeadMessage(message);
                    }
                    break;
                case kEventStunt:
                    overlay = LpGame->quarryEvent->textQueue;
                    if (overlay != NULL && message != NULL) {
                        overlay->ReplaceHeadMessage(message);
                    }
                    break;
                case kEventBaja:
                case kEventEnduro:
                    overlay = LpGame->bajaEnduroEvent->textQueue;
                    if (overlay != NULL && message != NULL) {
                        overlay->ReplaceHeadMessage(message);
                    }
                    break;
                case kEventTag:
                    overlay = LpGame->tagEvent->textQueue;
                    if (overlay != NULL && message != NULL) {
                        overlay->ReplaceHeadMessage(message);
                    }
                    break;
                }
                if (message != NULL) {
                    delete message;
                }
            }
            break;
        case DIK_RBRACKET:
            if ((LpGame->testKey) &&
                TestInputEvent(DIK_RBRACKET, 0, event, 3)) {
                NextCameraTarget(1, 0, 0);
                return 1;
            }
            if (!TestInputEvent(DIK_RBRACKET, 0, event, 0x80)) {
                NextCameraTarget(1, 0, 1);
            }
            return 1;
        case DIK_LBRACKET:
            if ((LpGame->testKey) &&
                TestInputEvent(DIK_LBRACKET, 0, event, 3)) {
                NextCameraTarget(0, 0, 0);
                return 1;
            }
            if (!TestInputEvent(DIK_LBRACKET, 0, event, 0x80)) {
                NextCameraTarget(0, 0, 1);
            }
            return 1;

        case DIK_PRIOR:
            if (TestInputEvent(DIK_PRIOR, 0, event, 0x80000000)) {
                NextCameraTarget(1, 1, 0);
                return 1;
            }
            break;
        case DIK_NEXT:
            if (TestInputEvent(DIK_NEXT, 0, event, 0x80000000)) {
                NextCameraTarget(0, 1, 0);
                return 1;
            }
            break;
        case DIK_G:
            if (TestInputEvent(DIK_G, 0, event, 0xc)) {
                LpGame->mode.gasGyro = 1 - LpGame->mode.gasGyro;
                localRacer->gasGyro = LpGame->mode.gasGyro;
                TextQueueOverlay* overlay = LpGame->eventManager->FindTextQueue();
                if (overlay == NULL) {
                    return 1;
                }
                char title[0x80];
                char value[0x80];
                char text[0x80];
                LpGame->LoadResourceString(0x140d, title, 0x80);
                if (localRacer->gasGyro) {
                    LpGame->LoadResourceString(0x1407, value, 0x80);
                } else {
                    LpGame->LoadResourceString(0x1408, value, 0x80);
                }
                sprintf(text, "%s %s", title, value);
                TextQueueMessage message(text, 1.5f);
                overlay->ReplaceHeadMessage(&message);
                return 1;
            }
            break;
        case DIK_B:
            if (TestInputEvent(DIK_B, 0, event, 0xc)) {
                LpGame->mode.brakeGyro = 1 - LpGame->mode.brakeGyro;
                localRacer->brakeGyro = LpGame->mode.brakeGyro;
                TextQueueOverlay* overlay = LpGame->eventManager->FindTextQueue();
                if (overlay == NULL) {
                    return 1;
                }
                char title[0x80];
                char value[0x80];
                char text[0x80];
                LpGame->LoadResourceString(0x142d, title, 0x80);
                if (localRacer->brakeGyro) {
                    LpGame->LoadResourceString(0x1407, value, 0x80);
                } else {
                    LpGame->LoadResourceString(0x1408, value, 0x80);
                }
                sprintf(text, "%s %s", title, value);
                TextQueueMessage message(text, 1.5f);
                overlay->ReplaceHeadMessage(&message);
                return 1;
            }
            break;
        case DIK_S:
            if (TestInputEvent(DIK_S, 0, event, 0x80)) {
                debugDraw = 1 - debugDraw;
            }
            break;
        }
    }
    if (LpGame->testKey && LpGame->debugOverlay != NULL) {
        if (lodDebugPage < 0) {
            lodDebugPage = LpGame->debugOverlay->NewPage();
        }
        int shown = LpGame->debugOverlay->shownPage;
        if (shown == lodDebugPage) {

            if (TestInputEvent(DIK_RETURN, 0, event, 0x80)) {
                if (LpGame->ui->gui->GetUser(0)->userCursor == NULL) {
                    LpGame->ui->gui->CreateCursors("ui\\cursor.tga", 0);
                }
                if (!LpGame->ui->gui->GetUser(0)->userCursor->isEnabled) {
                    if (objectPicker == NULL) {
                        ObjectPicker* picker = new (__FILE__, 3794) ObjectPicker(1);
                        objectPicker = picker;
                        picker->Create(
                            LpGame->renderTarget, NULL, PickerHitCallback,
                            LpGame->ui->gui->GetUser(0)->userCursor);
                        if (AppendChild(objectPicker, -1)) {
                            LpGame->ui->ShowCursors();
                        }
                    } else {
                        LpGame->ui->ShowCursors();
                    }
                } else {
                    LpGame->debugOverlay->SetRowHighlight(
                        lodDebugPage, g_LodDebugSelectedRow + 1, 0);
                    g_LodDebugSelectedRow++;
                    if ((signed char)targetKind < 0) {
                        if (g_LodDebugSelectedRow > 12) {
                            g_LodDebugSelectedRow = 2;
                        } else if (g_LodDebugSelectedRow > 5 && g_LodDebugSelectedRow < 9) {
                            g_LodDebugSelectedRow = 9;
                        }
                    } else if (g_LodDebugSelectedRow > 5) {
                        g_LodDebugSelectedRow = 2;
                    }
                }
            }
            if (TestInputEvent(0, 1, event, 0x80000000)) {
                int picked = objectPicker->PickAtCursor();
                if (picked != 0) {
                    if (raceScene->staticModels != NULL) {
                        for (int i = 0; i < raceScene->staticModels->casterCount; i++) {
                            SceneStaticModel* caster = &raceScene->staticModels->casters[i];
                            if (caster->physics) {
                                if (picked == (int)caster->physicsObject->collisionObject) {
                                    raceCamera->vehicleMode = 1;
                                    targetCaster = i;
                                    NextCameraTarget(1, 0, 0);
                                    return 1;
                                }
                            } else if (picked == (int)caster->collisionObject) {
                                raceCamera->vehicleMode = 1;
                                targetCaster = i;
                                NextCameraTarget(1, 0, 0);
                                return 1;
                            }
                        }
                    }
                    if (raceScene->animationTable != NULL) {
                        for (int i = 0; i < raceScene->animationTable->entryCount; i++) {
                            SceneAnimation* entry = &raceScene->animationTable->entries[i];
                            if (entry->keyFramed) {
                                if (picked == (int)entry->character->collisionObject) {
                                    raceCamera->vehicleMode = 1;
                                    targetEntry = i;
                                    NextCameraTarget(1, 0, 1);
                                    return 1;
                                }
                            } else if (picked == (int)entry->proceduralObject->bodyCollider) {
                                raceCamera->vehicleMode = 1;
                                targetEntry = i;
                                NextCameraTarget(1, 0, 1);
                                return 1;
                            }
                        }
                    }
                }
            }
        }
    }
    return 0;
}

int BikeRace::OnNetworkMessage(int type, void* data, int from, int to, int flags)
{
    int count;
    if (GameObject::OnNetworkMessage(type, data, from, to, flags)) {
        return 1;
    }
    if (LpGame->uiInteractionBlocked) {
        return 1;
    }
    if (from == 0) {
        return 0;
    }
    if (type == 1) {
        RacerStateMessage* state = (RacerStateMessage*)data;
        int self = LpGame->LpNetworkInterface->localPlayer;
        count = LpGame->mode.racerCount;
        for (int i = 0; i < count; i++) {
            int id = LpGame->mode.racers[i].networkPlayerId;
            if (id != self && id == from) {
                KrustyBike* racer = racerSlots[i];
                if (racer != NULL && (unsigned char)racer->aiKind == state->racerIndex) {
                    racerSlots[i]->hasFullState = 1;
                    KbBikeNetState* oldest = racerSlots[i]->states[2];
                    racerSlots[i]->states[2] = racerSlots[i]->states[1];
                    racerSlots[i]->states[1] = racerSlots[i]->states[0];
                    racerSlots[i]->states[0] = oldest;
                    racerSlots[i]->states[0]->timeReceived = flags;
                    (RacerStateMessage&)*racerSlots[i]->states[0] = *state;
                    racerSlots[i]->states[0]->fullState = 1;
                    (Vector3&)racerSlots[i]->deltaBaseVelocity = state->velocity;
                    (Vector3&)racerSlots[i]->deltaBasePosition = state->position;
                    (Vector3&)racerSlots[i]->deltaBaseAngularVelocity = state->angularVelocity;
                    (int&)racerSlots[i]->deltaBaseRoll = state->roll;
                    (int&)racerSlots[i]->deltaBasePitch = state->pitch;
                    (int&)racerSlots[i]->deltaBaseYaw = state->yaw;
                    racerSlots[i]->deltaBaseTime = replayMode == 11 ? flags : state->time;
                    return 1;
                }
            }
        }
    } else if (type == 13) {
        RacerDeltaMessage* message = (RacerDeltaMessage*)data;
        int self = LpGame->LpNetworkInterface->localPlayer;
        for (int i = 0; i < LpGame->mode.racerCount; i++) {
            int id = LpGame->mode.racers[i].networkPlayerId;
            if (id != self && id == from && racerSlots[i] != NULL &&
                (unsigned char)racerSlots[i]->aiKind == message->racerIndex) {
                if (!racerSlots[i]->hasFullState) {
                    return 1;
                }
                KbBikeNetState* oldest = racerSlots[i]->states[2];
                racerSlots[i]->states[2] = racerSlots[i]->states[1];
                racerSlots[i]->states[1] = racerSlots[i]->states[0];
                racerSlots[i]->states[0] = oldest;
                racerSlots[i]->states[0]->timeReceived = flags;
                racerSlots[i]->ApplyStateDelta(
                    reinterpret_cast<const KbNetDelta*>(message),
                    reinterpret_cast<KbNetState*>(racerSlots[i]->states[0]));
                racerSlots[i]->states[0]->fullState = 0;
                return 1;
            }
        }
    } else if (type == 10) {
        RacerScoreMessage* score = (RacerScoreMessage*)data;
        count = LpGame->mode.racerCount;
        int self = LpGame->LpNetworkInterface->localPlayer;
        for (int i = 0; i < count; i++) {
            int id = LpGame->mode.racers[i].networkPlayerId;
            if (id != self && id == from) {
                KrustyBike* racer = racerSlots[i];
                if (racer != NULL && (unsigned char)racer->aiKind == score->racerIndex) {
                    racerSlots[i]->score = score->racerScore;
                    return 1;
                }
            }
        }
    } else if (type == 0x85) {
        char name[0x14];
        if (LpGame->LpNetworkInterface->GetPlayerName(from, name)) {
            if (LpGame->mode.chatInputLine != 2) {
                if (chatOverlay != NULL) {
                    chatOverlay->ShowInputLine();
                }
                chatHideTimer = 10.0f;
                chatOpen = true;
            }
            if (chatOverlay != NULL) {
                chatOverlay->AddMessage(name, (int)&((TimeStampMessage*)data)->timeStamp, 1);
            }
        }
        return 1;
    } else if (type == 0x84) {
        TimeStampMessage* stamp = (TimeStampMessage*)data;
        for (int i = 0; i < LpGame->mode.racerCount; i++) {
            if (LpGame->mode.racers[i].networkPlayerId == from) {
                float delay = (float)(unsigned int)flags - (float)stamp->timeStamp;
                if (delay < LpGame->mode.racers[i].lowestMessageDelay) {
                    LpGame->mode.racers[i].lowestMessageDelay = delay;
                }
                LpGame->mode.racers[i].hasLeft = 1;
            }
        }
    }
    return 0;
}

KrustyBike* BikeRace::NextBike(int* iterator)
{
    KrustyBike* racer = NULL;
    if (LpGame->uiInteractionBlocked) {
        return NULL;
    }
    int players = LpGame->playerCount;
    if (players == 1 && *iterator == 0) {
        racer = localRacer;
    } else {
        int index = *iterator;
        if (players > 1) {
            racer = racerSlots[index];
        } else if (index >= players && aiRacers != NULL) {
            racer = aiRacers[index - players];
        }
    }
    (*iterator)++;
    if (LpGame->playerCount > 1) {
        if (*iterator > LpGame->mode.raceSettings.multiplayerAiRacerCount + LpGame->playerCount) {
            *iterator = 0;
            return NULL;
        }
    } else {
        int count = LpGame->mode.raceSettings.raceMode == kRaceModeGhostRace ? 1 : LpGame->mode.raceSettings.aiRacerCount;
        if (*iterator > count + 1) {
            *iterator = 0;
            return NULL;
        }
    }
    return racer;
}

void BikeRace::HandlePlayerLeft(int player)
{
    if (LpGame->uiInteractionBlocked) {
        return;
    }
    int self = LpGame->LpNetworkInterface->localPlayer;
    for (int i = 0; i < LpGame->mode.racerCount; i++) {
        int id = LpGame->mode.racers[i].networkPlayerId;
        if (id != self && id == player && racerSlots[i] != NULL) {
            racerSlots[i]->RemoveFromRace();
            TrackGameViewOwner* owner = LpGame->tagEvent;
            if (owner != NULL && owner->followedRacer == racerSlots[i]) {
                if (LpGame->mode.raceSettings.tagBall) {
                    owner->followedRacer = NULL;
                } else if (LpGame->LpNetworkInterface->isHost) {
                    owner->PickFollowedRacer();
                }
            }
        }
    }
}

void BikeRace::RestartRace(int mode, char* path, char* description)
{
    if (LpGame->LpNetworkInterface != NULL) {
        return;
    }
    if (LpGame->uiInteractionBlocked) {
        return;
    }
    restartPending = true;
    gridReady = false;
    ResetStartCountdown();
    int iterator = 0;
    Vector3 position;
    Vector3 direction;
    if (startGate != NULL && LpGame->mode.raceSettings.raceMode != kRaceModePractice &&
        LpGame->mode.raceSettings.raceMode != kRaceModeGhostRace) {
        startGate->Enable();
    }
    int positions[11];
    int order[11];
    if (LpGame->mode.raceSettings.raceMode == kRaceModeTournament) {
        RankByPoints(order);
        for (int i = 0; i < racerCount; i++) {
            for (int j = 0; j < racerCount; j++) {
                if (order[j] == i + 1) {
                    positions[i] = j + 1;
                    break;
                }
            }
        }
    } else {
        for (int i = 0; i < racerCount; i++) {
            positions[i] = i + 1;
        }
    }
    if (LpGame->useReplayTape) {
        SaveReplay(path, description);
        replayTime = 0;
        replayFrames = 0;
        replayLength = 0;
        replayLengthFrames = 0;
        replayMode = 4;
        replayPaused = false;
        replayStepFrame = false;
        isRecording = mode;
        LpGame->replaySpeed = 1.0f;
        LpGame->paused = 0;
        raceSound->engineGroup->SetPaused(0);
        if (raceSound->field_0x40 != NULL) {
            raceSound->field_0x40->SetPaused(0);
        }
        raceSound->effectsGroup->SetPaused(0);
        replayVcr = new (__FILE__, 4200) KrustyVCR;
        if (replayVcr != NULL) {
            if (mode == 0) {
                LpGame->playingReplay = 1;
                if (!replayVcr->OpenRecording(RecorderCallback, 1, "VCRtape.dat",
                                                        vcrFile)) {
                    delete replayVcr;
                    replayVcr = NULL;
                }
                LpGame->ui->gui->ShowCursors(1);
                LpGame->ui->gui->ShowDialog(new (__FILE__, 4211) VCRDlg(1, "VCR.dtm"), 0, 1, NULL, NULL, 0, NULL, 1);
            } else {
                LpGame->playingReplay = 0;
                if (!replayVcr->OpenRecording(RecorderCallback, 0, "VCRtape.dat",
                                                        vcrFile)) {
                    delete replayVcr;
                    replayVcr = NULL;
                }
            }
            if (replayVcr != NULL) {
                AppendChild(replayVcr, -1);
            }
        }
    }
    if (flagGirl != NULL) {
        ReplaceMeshId(flagGirl, 1, 2);
        flagGirl->SetMotionByName("Stand");
        flagGirlState = 0;
    }
    SetSceneTime(0.0001f);
    raceScene->holdAnimations = 1;
    for (KrustyBike* racer = NextBike(&iterator); racer != NULL;
         racer = NextBike(&iterator)) {
        racer->SnapshotRespawnPose();
        racer->respawnPending = 1;
        WriteRelativePositions(&position, &direction, LpGame->bajaEnduroEvent,
                              positions[iterator - 1]);
        (Vector3&)racer->respawnPosition = position;
        (Vector3&)racer->respawnHeading = direction;
        racer->SetNetRecorder(reinterpret_cast<KbRecorder*>(replayVcr));
        replayPaused = false;
    }
    if (LpGame->tagEvent != NULL &&
        LpGame->tagEvent->ball != NULL) {
        LpGame->tagEvent->ball->SetRecorder(replayVcr);
    }
    if (LpGame->quarryEvent != NULL) {
        reinterpret_cast<BaseQuarryEvent*>(LpGame->quarryEvent)->ResetClock();
    }
    if (LpGame->tagEvent != NULL) {
        reinterpret_cast<BaseQuarryEvent*>(LpGame->tagEvent)->ResetClock();
    }
    if (LpGame->bajaEnduroEvent != NULL) {
        LpGame->bajaEnduroEvent->SelectLapGates(0, 1, raceCamera->krustyBike);
    }
}

void BikeRace::SaveReplay(char* path, char* description)
{
    LpGame->ui->replayAvailable = 0;
    if (replayVcr != NULL) {
        char text[0x80];
        LpGame->LoadResourceString(0x1437, text, sizeof(text));
        if (isRecording) {
            replayVcr->SaveRecording(replayLength, description ? description : text,
                                               path != NULL);
        }
        if (path != NULL) {
            CopyFileA("VCRtape.dat", path, TRUE);
        }
        replayVcr->Unlink();
        replayVcr->Release();
        replayVcr = NULL;
        LpGame->ui->replayAvailable = 1;
    }
}

void BikeRace::RestartReplay()
{
    if (ghostVcr != NULL) {
        ghostVcr->Unlink();
        ghostVcr->Release();
        ghostVcr = NULL;
    }
    if (replayVcr == NULL) {
        return;
    }
    if ((unsigned short)localRacer->lapCount == 1 && startBeforeFinish) {
        replayVcr->Unlink();
        replayVcr->Release();
        replayLength = 0;
    } else {
        char date[0x20];
        char time[0x20];
        char description[0x20];
        GetDateFormatA(0, 0, NULL, "M/d/yyyy", date, sizeof(date));
        GetTimeFormatA(0, 0, NULL, "h:mm tt", time, sizeof(time));
        sprintf(description, "%s %s", date, time);
        replayVcr->SaveRecording(localRacer->lastLapTime, description, 0);
        replayVcr->Unlink();
        replayVcr->Release();
        if (replayLength <= bestGhostLength) {
            bestGhostLength = replayLength;
            COPY_TEXT(ghostFilePlayed, ghostFileRecorded, 0x104);
            if (strcmp(ghostFileRecorded, "VCRghost.dat") == 0) {
                COPY_TEXT(ghostFileRecorded, "VCRgtemp.dat", 0x104);
            } else {
                COPY_TEXT(ghostFileRecorded, "VCRghost.dat", 0x104);
            }
        }
    }
    replayVcr = new (__FILE__, 4327) KrustyVCR;
    if (replayVcr == NULL) {
        return;
    }
    if (!replayVcr->OpenRecording(RecorderCallback, 0, ghostFileRecorded, vcrFile)) {
        return;
    }
    char model[0x104];
    char rider[0x104];
    char riderName[0x40];
    char bikeName[0x40];
    sprintf(model, "%s\\%s", "Res", "Ghost.mcf");
    sprintf(rider, "%s\\GhostRider.mcf", "Res");
    LpGame->ui->ResolveBikeFile(LpGame->mode.racerChoice.bikeName,
                                                     riderName, 0x3f);
    LpGame->ui->ResolveRiderFile(LpGame->mode.racerChoice.riderName,
                                                     bikeName, 0x3f);
    replayVcr->SetRacer(0, 0, 0, LpGame->mode.profileName, model, rider,
                                       riderName, bikeName, aiRacers[0]->engineSize,
                                       (unsigned char)aiRacers[0]->fourStroke,
                                       LpGame->mode.plateNumber);
    AppendChild(replayVcr, -1);
    localRacer->SetNetRecorder(reinterpret_cast<KbRecorder*>(replayVcr));
    if (startBeforeFinish && (unsigned short)localRacer->lapCount == 1 && ghostFilePlayed[0] == 0) {
        return;
    }
    ghostVcr = new (__FILE__, 4355) KrustyVCR;
    if (ghostVcr == NULL) {
        return;
    }
    if (!ghostVcr->OpenRecording(RecorderCallback, 1, ghostFilePlayed, vcrFile)) {
        return;
    }
    localRacer->fastestLap = bestGhostLength = ghostVcr->RecordedLength();
    aiRacers[0]->SetNetRecorder(reinterpret_cast<KbRecorder*>(ghostVcr));
    aiRacers[0]->Enable();
    aiRacers[0]->hasFullState = 0;
    ClearAiRacerParts(0);
    AppendChild(ghostVcr, -1);
}

void BikeRace::ResetStartCountdown()
{
    if (LpGame->playingReplay) {
        startCountdown = 0.0f;
        return;
    }
    int mode = LpGame->mode.raceSettings.raceMode;
    if (mode != kRaceModePractice && mode != kRaceModeGhostRace) {
        if (thirtySecondMan != NULL) {
            startCountdown = 8.2f;
            thirtySecondMan->Enable();
            raceScene->RestartEntry(thirtySecondManEntry, 0.0f, 0, 0);
            if (thirtySecondMan->collisionObject != NULL) {
                thirtySecondMan->collisionObject->Release();
                thirtySecondMan->collisionObject = NULL;
            }
            raceScene->EnableAutomaticSequence(thirtySecondManEntry);
        } else {
            startCountdown = 5.2f;
        }
    }
}

static inline float DotProduct(const Vector3& a, const Vector3& b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

float FastInvSqrt(float x); // FastMath.cpp

static inline Vector3& operator-=(Vector3& v, const Vector3& o)
{
    v.x -= o.x;
    v.y -= o.y;
    v.z -= o.z;
    return v;
}

static inline float SquareMagnitude(const Vector3& v)
{
    return DotProduct(v, v);
}

static inline Vector3 Scale(const Vector3& v, float s)
{
    return Vector3(s * v.x, s * v.y, s * v.z);
}

float Vec3Dot(const Vector3* a, const Vector3* b); // (a.y*b.y + a.x*b.x) + a.z*b.z
Vector3 Vec3ScaleCall(const Vector3& v, float s); // v * s

// A Vector3 built by Vector3's out-of-line constructor.
#include "Vector3Call.h"

// v scaled to unit length (v itself when it already has unit length).
//! codegen: the dot product and the scale called -> BIKERACE.md#writerelativepositions
static inline Vector3 Normalize(const Vector3& v)
{
    float length = Vec3Dot(&v, &v);
    if (length == 1.0f) {
        return v;
    }
    float inv = FastInvSqrt(length);
    return Vec3ScaleCall(v, inv);
}

// A scale, a sum and a difference built through Vector3Call.
//! codegen: these three round through the constructor -> BIKERACE.md#writerelativepositions
static inline Vector3 ScaleCall(const Vector3& v, float s)
{
    return Vector3Call(s * v.x, s * v.y, s * v.z);
}

static inline Vector3 AddCall(const Vector3& a, const Vector3& b)
{
    return Vector3Call(a.x + b.x, a.y + b.y, a.z + b.z);
}

static inline Vector3 SubCall(const Vector3& a, const Vector3& b)
{
    return Vector3Call(a.x - b.x, a.y - b.y, a.z - b.z);
}

// Vector3's out-of-line sum and difference, for the Tag event's grid.
//! codegen: these two called, not expanded -> BIKERACE.md#writerelativepositions
Vector3 BikeRaceAddCall(const Vector3& a, const Vector3& b);
Vector3 BikeRaceSubtractCall(const Vector3& a, const Vector3& b);

//! nonmatching -> BIKERACE.md#writerelativepositions
void BikeRace::WriteRelativePositions(Vector3* a, Vector3* b, void* reference, int count)
{
    if (gridReady && count != 0) {
        *a = Scale(gridSlotStep, (float)count) + gridFirstSlot;
        *b = gridDirection;
        return;
    }
    switch (LpGame->mode.raceSettings.eventType) {
    case kEventNationals:
    case kEventSupercross: {
        if (hasStartProbe) {
            a->x = startProbe.center.x;
            a->z = startProbe.center.z;
            a->y = 0.0f;
            b->x = startProbe.direction.x;
            b->z = startProbe.direction.z;
            b->y = 0.0f;
        } else {
            *a = raceScene->defaultStartPosition;
            *b = Normalize(raceScene->defaultStartDirection);
        }
        if (count <= 0) {
            return;
        }
        float side;
        if (raceTrack->startNode != NULL && raceTrack->startNode->firstSegment != NULL &&
            raceTrack->startNode->firstSegment->next != NULL &&
            raceTrack->startNode->firstSegment->next->next != NULL) {
            Vec3 p0;
            Vec3 p1;
            raceTrack->SegmentDirection(raceTrack->startNode->firstSegment, &p0);
            raceTrack->SegmentDirection(raceTrack->startNode->firstSegment->next, &p1);
            if (p1.x * p0.z - p0.x * p1.z <= 0.0f) {
                side = 1.0f;
            } else {
                side = -1.0f;
            }
        } else {
            side = -1.0f;
        }
        gridDirection = *b;
        *a -= Scale(*b, 4.66f);
        gridSlotStep = Vector3(b->z, 0.0f, -b->x);
        gridFirstSlot = *a - Scale(Scale(Scale(gridSlotStep, 6.75f), raceTerrain->gridCellSize), side);
        {
            // The racers share 15.5 grid cells across the track.
            float step = raceTerrain->gridCellSize * 15.5f / (racerCount + 1) * side;
            Vector3& slotStep = gridSlotStep;
            slotStep.x *= step;
            slotStep.y *= step;
            slotStep.z *= step;
        }
        *a = AddCall(ScaleCall(gridSlotStep, (float)count), gridFirstSlot);
        break;
    }
    case kEventStunt:
        *a = raceScene->defaultStartPosition;
        *b = Normalize(raceScene->defaultStartDirection);
        if (count <= 0) {
            return;
        }
        gridDirection = *b;
        *a -= ScaleCall(*b, 4.66f);
        gridSlotStep = Vector3(b->z, 0.0f, -b->x);
        gridFirstSlot = SubCall(*a, ScaleCall(gridSlotStep, 20.0f));
        gridSlotStep = ScaleCall(Vector3(b->z, 0.0f, -b->x), 20.0f);
        *a = AddCall(ScaleCall(gridSlotStep, (float)count), gridFirstSlot);
        break;
    case kEventBaja:
    case kEventEnduro: {
        RaceGateEvent* owner = (RaceGateEvent*)reference;
        Vector3 direction = owner->gateSources[owner->gateCount - 1].direction;
        direction.y = 0.0f;
        *b = Normalize(direction);
        *a = owner->gateSources[owner->gateCount - 1].center;
        *a += ScaleCall(*b, 8.0f);
        a->y = 0.0f;
        if (count <= 0) {
            return;
        }
        float width = owner->gateEntries[owner->gateCount - 1]->width * 1.05f;
        float spacing = MaxFloat(3.4f, width / (racerCount + 1));
        gridDirection = *b;
        gridSlotStep = Vector3(b->z, 0.0f, -b->x);
        gridFirstSlot = SubCall(*a, ScaleCall(gridSlotStep, width * 0.48f));
        gridSlotStep = ScaleCall(Vector3(b->z, 0.0f, -b->x), spacing);
        *a = AddCall(ScaleCall(gridSlotStep, (float)count), gridFirstSlot);
        break;
    }
    case kEventTag:
        *a = raceScene->defaultStartPosition;
        *b = Normalize(raceScene->defaultStartDirection);
        if (count <= 0) {
            return;
        }
        gridDirection = *b;
        *a -= ScaleCall(*b, 4.66f);
        gridSlotStep = Vector3(b->z, 0.0f, -b->x);
        gridFirstSlot = BikeRaceSubtractCall(*a, ScaleCall(gridSlotStep, 20.0f));
        gridSlotStep = Vec3ScaleCall(Vector3Call(b->z, 0.0f, -b->x), 20.0f);
        *a = BikeRaceAddCall(gridFirstSlot, Vec3ScaleCall(gridSlotStep, (float)count));
        break;
    default:
        return;
    }
    gridReady = true;
}

// The Tag event's ball, read through LpGame at each use.
static inline TagBall* Ball()
{
    return LpGame->tagEvent->ball;
}

int BikeRace::RecordFrame(int kind, void* data, int flag, int recorderId, int* keep, int time)
{
    *keep = 0;
    lastRecordKind = kind;
    if (replayPaused && kind == -1) {
        replayTime = ((VcrTickRecord*)data)->time;
        replayStepFrame = false;
        return 5;
    }
    if (LpGame->uiInteractionBlocked) {
        return 0;
    }
    if (kind == -2) {
        ClearRacerParts();
        LpGame->replaySpeed = 1.0f;
        if (LpGame->ui->playingDemo) {
            LpGame->ui->demoEnded = 1;
            return 1;
        }
        if (LpGame->mode.raceSettings.raceMode == kRaceModeGhostRace) {
            return 1;
        }
        replayTime = replayVcr->header.lengthSeconds;
        if (replaySeekTarget != -1.0f && replayTime > replaySeekTarget) {
            replayMode = 11;
            ToggleReplayPause(0);
            return 11;
        }
        if (replayMode == 12) {
            replayMode = 4;
            replayTime = 0;
            ToggleReplayPause(0);
            return 12;
        }
        ToggleReplayPause(1);
        if (replayMode == 11) {
            ToggleReplayPause(0);
            return 11;
        }
        return 1;
    } else if (kind == -3) {
        ClearRacerParts();
        LpGame->replaySpeed = 1.0f;
        if (replayMode == 14) {
            ToggleReplayPause(1);
            replayMode = 4;
            return 1;
        }
        if (replaySeekTarget != -1.0f && replaySeekTarget > replayTime) {
            replayMode = 9;
            LpGame->replaySpeed = 15.0f;
            ToggleReplayPause(0);
            return 1;
        }
        if (replaySeekTarget != -1.0f) {
            LpGame->replaySpeed = 1.0f;
            replaySeekTarget = -1.0f;
        }
        replayTime = 0;
        replayMode = 4;
        return 1;
    } else if (kind == -1) {
        VcrTickRecord* tick = (VcrTickRecord*)data;
        if (replayStepFrame) {
            replayTime = tick->time;
            ToggleReplayPause(0);
            return 7;
        }
        float step = replayTime / (float)replayFrames;
        float tickStep = tick->time / (float)tick->tickCount;
        if (replaySeekTarget != -1.0f) {
            if ((replayMode == 9 && replaySeekTarget < replayTime) ||
                (replayMode == 11 && replaySeekTarget > replayTime)) {
                ClearRacerParts();
                replayMode = 4;
                LpGame->replaySpeed = 1.0f;
                replaySeekTarget = -1.0f;
            } else if (replaySeekTarget > replayTime) {
                replayMode = 9;
                LpGame->replaySpeed = 15.0f;
            } else {
                replayMode = 11;
                replayTime = tick->time;
                return 11;
            }
        }
        if (replayMode == 11) {
            replayTime = tick->time;
            return 11;
        }
        if (replayMode == 12) {
            replayTime = 0;
            replayMode = 14;
            return 12;
        }
        if (replayMode == 14) {
            if (replayTime > 0.5f) {
                ToggleReplayPause(0);
                ClearRacerParts();
                return 5;
            }
            return 1;
        }
        if (appliedReplayMode != replayMode) {
            replayTime = s_UnknownStatic578e8c = tick->time;
            ClearRacerParts();
        }
        if (tick->time > replayTime) {
            s_UnknownStatic578e8c = tick->time;
            return 3;
        }
        if (replayTime - step > s_UnknownStatic578e8c && tickStep + tick->time < replayTime) {
            s_UnknownStatic578e8c = tick->time;
            return 2;
        }
        s_UnknownStatic578e8c = tick->time;
        return 1;
    } else if (kind == 6) {
        if (replayPaused) {
            ToggleReplayPause(0);
        }
        return replayMode == 11 ? 11 : 1;
    } else if (kind == 1) {
        RacerStateMessage* state = (RacerStateMessage*)data;
        KrustyBike* racer = localRacer;
        if (recorderId == racer->netId && (unsigned char)racer->aiKind == state->racerIndex) {
            if (LpGame->mode.raceSettings.raceMode == kRaceModeGhostRace) {
                racer = aiRacers[0];
            }
            if (racer == NULL) {
                return 0;
            }
            racer->hasFullState = 1;
            KbBikeNetState* oldest;
            if (LpGame->mode.raceSettings.raceMode == kRaceModeGhostRace) {
                oldest = racer->states[2];
            } else {
                oldest = racer->states[3];
                racer->states[3] = racer->states[2];
            }
            racer->states[2] = racer->states[1];
            racer->states[1] = racer->states[0];
            racer->states[0] = oldest;
            oldest->timeReceived = time;
            (RacerStateMessage&)*racer->states[0] = *state;
            racer->states[0]->time = (int)(s_UnknownStatic578e8c * 1000.0f);
            racer->states[0]->fullState = 1;
            (Vector3&)racer->deltaBaseVelocity = state->velocity;
            (Vector3&)racer->deltaBasePosition = state->position;
            (Vector3&)racer->deltaBaseAngularVelocity = state->angularVelocity;
            (int&)racer->deltaBaseRoll = state->roll;
            (int&)racer->deltaBasePitch = state->pitch;
            (int&)racer->deltaBaseYaw = state->yaw;
            racer->deltaBaseTime = replayMode == 11 ? time : state->time;
            if (ghostVcr == NULL) {
                racer->fastestLap = state->fastestLap;
                (int&)racer->timeBehindLeader = state->timeBehindLeader;
            }
            *keep = 1;
            if (replayMode == 11) {
                (KbBikeMessage&)*racer->states[1] = *racer->states[0];
                (KbBikeMessage&)*racer->states[2] = *racer->states[1];
                (KbBikeMessage&)*racer->states[3] = *racer->states[2];
                racer->states[1]->timeReceived = racer->states[0]->timeReceived;
                racer->states[2]->timeReceived = racer->states[1]->timeReceived;
                racer->states[3]->timeReceived = racer->states[2]->timeReceived;
                racer->states[1]->fullState = 1;
                racer->states[2]->fullState = 1;
                racer->states[3]->fullState = 1;
                return 11;
            }
            return 1;
        }
        for (int i = 0; i < LpGame->mode.raceSettings.aiRacerCount; i++) {
            if (aiRacers[i] != NULL && recorderId == aiRacers[i]->netId &&
                (unsigned char)aiRacers[i]->aiKind == state->racerIndex) {
                aiRacers[i]->hasFullState = 1;
                KbBikeNetState* oldest;
                if (LpGame->mode.raceSettings.raceMode == kRaceModeGhostRace) {
                    oldest = aiRacers[i]->states[2];
                } else {
                    oldest = aiRacers[i]->states[3];
                    aiRacers[i]->states[3] = aiRacers[i]->states[2];
                }
                aiRacers[i]->states[2] = aiRacers[i]->states[1];
                aiRacers[i]->states[1] = aiRacers[i]->states[0];
                aiRacers[i]->states[0] = oldest;
                aiRacers[i]->states[0]->timeReceived = time;
                (RacerStateMessage&)*aiRacers[i]->states[0] = *state;
                aiRacers[i]->states[0]->time = (int)(s_UnknownStatic578e8c * 1000.0f);
                aiRacers[i]->states[0]->fullState = 1;
                (Vector3&)aiRacers[i]->deltaBaseVelocity = state->velocity;
                (Vector3&)aiRacers[i]->deltaBasePosition = state->position;
                (Vector3&)aiRacers[i]->deltaBaseAngularVelocity = state->angularVelocity;
                (int&)aiRacers[i]->deltaBaseRoll = state->roll;
                (int&)aiRacers[i]->deltaBasePitch = state->pitch;
                (int&)aiRacers[i]->deltaBaseYaw = state->yaw;
                aiRacers[i]->deltaBaseTime = replayMode == 11 ? time : state->time;
                if (ghostVcr == NULL) {
                    aiRacers[i]->fastestLap = state->fastestLap;
                    (int&)aiRacers[i]->timeBehindLeader = state->timeBehindLeader;
                }
                *keep = 1;
                if (replayMode == 11) {
                    (KbBikeMessage&)*aiRacers[i]->states[1] = *aiRacers[i]->states[0];
                    (KbBikeMessage&)*aiRacers[i]->states[2] = *aiRacers[i]->states[1];
                    (KbBikeMessage&)*aiRacers[i]->states[3] = *aiRacers[i]->states[2];
                    aiRacers[i]->states[1]->timeReceived = aiRacers[i]->states[0]->timeReceived;
                    aiRacers[i]->states[2]->timeReceived = aiRacers[i]->states[1]->timeReceived;
                    aiRacers[i]->states[3]->timeReceived = aiRacers[i]->states[2]->timeReceived;
                    aiRacers[i]->states[1]->fullState = 1;
                    aiRacers[i]->states[2]->fullState = 1;
                    aiRacers[i]->states[3]->fullState = 1;
                    return 11;
                }
                return 1;
            }
        }
    } else if (kind == 13) {
        RacerDeltaMessage* message = (RacerDeltaMessage*)data;
        if (flag) {
            return 1;
        }
        KrustyBike* racer = localRacer;
        if (recorderId == racer->netId && (unsigned char)racer->aiKind == message->racerIndex) {
            if (LpGame->mode.raceSettings.raceMode == kRaceModeGhostRace) {
                racer = aiRacers[0];
            }
            if (racer == NULL || !racer->hasFullState) {
                return 0;
            }
            KbBikeNetState* oldest;
            if (LpGame->mode.raceSettings.raceMode == kRaceModeGhostRace) {
                oldest = racer->states[2];
            } else {
                oldest = racer->states[3];
                racer->states[3] = racer->states[2];
            }
            racer->states[2] = racer->states[1];
            racer->states[1] = racer->states[0];
            racer->states[0] = oldest;
            oldest->timeReceived = time;
            racer->ApplyStateDelta(
                    reinterpret_cast<const KbNetDelta*>(message),
                    reinterpret_cast<KbNetState*>(racer->states[0]));
            racer->states[0]->time = (int)(s_UnknownStatic578e8c * 1000.0f);
            racer->states[0]->fullState = 0;
            return 1;
        }
        int i = 0;
        if (LpGame->mode.raceSettings.raceMode == kRaceModeGhostRace) {
            return 1;
        }
        for (; i < LpGame->mode.raceSettings.aiRacerCount; i++) {
            if (aiRacers[i] != NULL && recorderId == aiRacers[i]->netId &&
                (unsigned char)aiRacers[i]->aiKind == message->racerIndex) {
                if (!aiRacers[i]->hasFullState) {
                    return 0;
                }
                KbBikeNetState* oldest = aiRacers[i]->states[3];
                aiRacers[i]->states[3] = aiRacers[i]->states[2];
                aiRacers[i]->states[2] = aiRacers[i]->states[1];
                aiRacers[i]->states[1] = aiRacers[i]->states[0];
                aiRacers[i]->states[0] = oldest;
                aiRacers[i]->states[0]->timeReceived = time;
                aiRacers[i]->ApplyStateDelta(
                    reinterpret_cast<const KbNetDelta*>(message),
                    reinterpret_cast<KbNetState*>(aiRacers[i]->states[0]));
                aiRacers[i]->states[0]->time = (int)(s_UnknownStatic578e8c * 1000.0f);
                aiRacers[i]->states[0]->fullState = 0;
                return 1;
            }
        }
    } else if (kind == 10) {
        RacerScoreMessage* score = (RacerScoreMessage*)data;
        KrustyBike* racer = localRacer;
        if (recorderId == racer->netId && (unsigned char)racer->aiKind == score->racerIndex) {
            if (racer == NULL) {
                return 0;
            }
            racer->score = score->racerScore;
            *keep = 1;
            return 1;
        }
        for (int i = 0; i < LpGame->mode.raceSettings.aiRacerCount; i++) {
            if (aiRacers[i] != NULL && recorderId == aiRacers[i]->netId &&
                (unsigned char)aiRacers[i]->aiKind == score->racerIndex) {
                aiRacers[i]->score = score->racerScore;
                *keep = 1;
                return 1;
            }
        }
    } else if (kind == 0x11) {
        TagBallState* record = (TagBallState*)data;
        if (LpGame->tagEvent != NULL && LpGame->tagEvent->ball != NULL) {
            Ball()->hasState = 1;
            TagBallReceivedState* oldest = Ball()->receivedStates[3];
            Ball()->receivedStates[3] = Ball()->receivedStates[2];
            Ball()->receivedStates[2] = Ball()->receivedStates[1];
            Ball()->receivedStates[1] = Ball()->receivedStates[0];
            Ball()->receivedStates[0] = oldest;
            Ball()->receivedStates[0]->recordTime = time;
            Ball()->receivedStates[0]->record = *record;
            Ball()->receivedStates[0]->record.runningTime = (int)(s_UnknownStatic578e8c * 1000.0f);
            Ball()->receivedStates[0]->fresh = 1;
            Ball()->velocity = record->velocity;
            Ball()->position = record->position;
            Ball()->angularVelocity = record->angularVelocity;
            Ball()->roll = record->roll;
            Ball()->pitch = record->pitch;
            Ball()->yaw = record->yaw;
            Ball()->runningTime = replayMode == 11 ? time : record->runningTime;
            *keep = 1;
            if (replayMode == 11) {
                Ball()->receivedStates[1]->record = Ball()->receivedStates[0]->record;
                Ball()->receivedStates[2]->record = Ball()->receivedStates[1]->record;
                Ball()->receivedStates[3]->record = Ball()->receivedStates[2]->record;
                Ball()->receivedStates[1]->recordTime = Ball()->receivedStates[0]->recordTime;
                Ball()->receivedStates[2]->recordTime = Ball()->receivedStates[1]->recordTime;
                Ball()->receivedStates[3]->recordTime = Ball()->receivedStates[2]->recordTime;
                Ball()->receivedStates[1]->fresh = 1;
                Ball()->receivedStates[2]->fresh = 1;
                Ball()->receivedStates[3]->fresh = 1;
                return 11;
            }
            return 1;
        }
    } else if (kind == 0x10) {
        if (flag) {
            return 1;
        }
        if (LpGame->tagEvent != NULL && LpGame->tagEvent->ball != NULL &&
            Ball()->hasState) {
            TagBallReceivedState* oldest = Ball()->receivedStates[3];
            Ball()->receivedStates[3] = Ball()->receivedStates[2];
            Ball()->receivedStates[2] = Ball()->receivedStates[1];
            Ball()->receivedStates[1] = Ball()->receivedStates[0];
            Ball()->receivedStates[0] = oldest;
            Ball()->receivedStates[0]->recordTime = time;
            Ball()->ApplyReplayDelta((TagBallStateDelta*)data,
                                                          Ball()->receivedStates[0]);
            Ball()->receivedStates[0]->record.runningTime = (int)(s_UnknownStatic578e8c * 1000.0f);
            Ball()->receivedStates[0]->fresh = 0;
            return 1;
        }
    } else if (kind == 0x87) {
        VcrFollowRecord* follow = (VcrFollowRecord*)data;
        if (LpGame->tagEvent != NULL) {
            LpGame->tagEvent->followedRacer = NULL;
            if (follow->followedRacerId != 0) {
                int iterator = 0;
                for (KrustyBike* racer = NextBike(&iterator); racer != NULL;
                     racer = NextBike(&iterator)) {
                    if (racer->netId == follow->followedRacerId) {
                        LpGame->tagEvent->followedRacer = racer;
                        break;
                    }
                }
            }
        }
    }
    return 0;
}

void BikeRace::ClearRacerParts()
{
    KrustyBike* racer = localRacer;
    (Vector3&)racer->states[0]->position = kVec3Zero;
    (Vector3&)racer->states[1]->position = kVec3Zero;
    (Vector3&)racer->states[2]->position = kVec3Zero;
    (Vector3&)racer->states[3]->position = kVec3Zero;
    for (int i = 0; i < CountRaceRacers() - 1; i++) {
        racer = aiRacers[i];
        if (racer != NULL) {
            (Vector3&)racer->states[0]->position = kVec3Zero;
            (Vector3&)racer->states[1]->position = kVec3Zero;
            (Vector3&)racer->states[2]->position = kVec3Zero;
            (Vector3&)racer->states[3]->position = kVec3Zero;
        }
    }
}

void BikeRace::ClearAiRacerParts(int index)
{
    KrustyBike* racer = aiRacers[index];
    if (racer != NULL) {
        (Vector3&)racer->states[0]->position = kVec3Zero;
        (Vector3&)racer->states[1]->position = kVec3Zero;
        (Vector3&)racer->states[2]->position = kVec3Zero;
        (Vector3&)racer->states[3]->position = kVec3Zero;
    }
}

int RecorderCallback(int kind, void* data, int flag, int recorderId, int* keep, int time,
                     int* milliseconds)
{
    BikeRace* race = LpGame->eventManager->FindRaceView();
    *milliseconds = (int)(race->replayTime * 1000.0f);
    return race->RecordFrame(kind, data, flag, recorderId, keep, time);
}

void BikeRace::DrawTrack(Track* track)
{
    TrackListItem* list = NULL;
    TrackListItem* item =
        (TrackListItem*)DebugCalloc(1, sizeof(TrackListItem), __FILE__, 5021);
    if (item == NULL) {
        return;
    }
    item->node = track->startNode;
    item->next = list;
    list = item;
    while (list != NULL) {
        if (list->node->flags & 4) {
            item = list;
            list = list->next;
            item->node->flags &= ~4;
            DebugFree(item, __FILE__, 5032);
        } else {
            TrackSegment* segment = list->node->firstSegment;
            while (segment != NULL && segment->next != NULL) {
                Vector3 a;
                Vector3 b;
                SetDrawColor(0, 0xff, 0);
                a = *(Vector3*)&segment->edgeA;
                b = *(Vector3*)&segment->next->edgeA;
                raceTerrain->QueryGround(reinterpret_cast<Vec3*>(&a), NULL, 0, NULL);
                raceTerrain->QueryGround(reinterpret_cast<Vec3*>(&b), NULL, 0, NULL);
                a.y += 5.0f;
                b.y += 5.0f;
                DrawLine((const Vec3*)&a, (const Vec3*)&b);
                a = *(Vector3*)&segment->edgeB;
                b = *(Vector3*)&segment->next->edgeB;
                raceTerrain->QueryGround(reinterpret_cast<Vec3*>(&a), NULL, 0, NULL);
                raceTerrain->QueryGround(reinterpret_cast<Vec3*>(&b), NULL, 0, NULL);
                a.y += 5.0f;
                b.y += 5.0f;
                DrawLine((const Vec3*)&a, (const Vec3*)&b);
                SetDrawColor(0, 0, 0xff);
                a = *(Vector3*)&segment->point;
                b = *(Vector3*)&segment->next->point;
                raceTerrain->QueryGround(reinterpret_cast<Vec3*>(&a), NULL, 0, NULL);
                raceTerrain->QueryGround(reinterpret_cast<Vec3*>(&b), NULL, 0, NULL);
                a.y += 5.0f;
                b.y += 5.0f;
                DrawLine((const Vec3*)&a, (const Vec3*)&b);
                segment = segment->next;
            }
            item = list;
            item->node->flags |= 4;
            for (int i = 0; i < item->node->linkCount; i++) {
                TrackNode* link = item->node->links[i];
                if (!(link->flags & 4)) {
                    TrackListItem* next =
                        (TrackListItem*)DebugCalloc(1, sizeof(TrackListItem), __FILE__, 5065);
                    if (next == NULL) {
                        track->FreeWorkList(&list, 0);
                        return;
                    }
                    next->node = item->node->links[i];
                    next->next = list;
                    list = next;
                }
            }
        }
    }
}

int BikeRace::Render3D()
{
    Vector3 a;
    Vector3 b;
    if (drawChildren) {
        GameObject::Render3D();
    }
    if (debugDraw) {
        if (raceTrack != NULL) {
            DrawTrack(raceTrack);
            if (hasStartProbe) {
                SetDrawColor(0xff, 0, 0xff);
                a = startProbe.center - startProbe.halfExtents;
                b = startProbe.center + startProbe.halfExtents;
                a.y += 2.5f;
                b.y += 2.5f;
                DrawLine((const Vec3*)&a, (const Vec3*)&b);
            }
            if (hasFinishProbe) {
                SetDrawColor(0, 0xff, 0xff);
                a = finishProbe.center - finishProbe.halfExtents;
                b = finishProbe.center + finishProbe.halfExtents;
                a.y += 2.5f;
                b.y += 2.5f;
                DrawLine((const Vec3*)&a, (const Vec3*)&b);
            }
        }
        if (debugDraw) {
            if (g_ObstacleDebugUpperHit) {
                SetDrawColor(0xff, 0, 0);
            } else {
                SetDrawColor(0, 0xff, 0);
            }
            DrawLine((const Vec3*)&g_ObstacleDebugUpperLine[0], (const Vec3*)&g_ObstacleDebugUpperLine[1]);
            if (g_ObstacleDebugHit) {
                SetDrawColor(0xff, 0, 0x80);
            } else {
                SetDrawColor(0, 0xff, 0x80);
            }
            DrawLine((const Vec3*)&g_ObstacleDebugLine[0], (const Vec3*)&g_ObstacleDebugLine[1]);
            if (g_ObstacleDebugLowerHit) {
                SetDrawColor(0xff, 0, 0xff);
            } else {
                SetDrawColor(0, 0xff, 0xff);
            }
            DrawLine((const Vec3*)&g_ObstacleDebugLowerLine[0], (const Vec3*)&g_ObstacleDebugLowerLine[1]);
            if (g_ObstacleDebugLeftHit) {
                SetDrawColor(0xff, 0, 0xff);
            } else {
                SetDrawColor(0, 0xff, 0xff);
            }
            DrawLine((const Vec3*)&g_ObstacleDebugLeftLine[0], (const Vec3*)&g_ObstacleDebugLeftLine[1]);
            if (g_ObstacleDebugRightHit) {
                SetDrawColor(0xff, 0, 0xff);
            } else {
                SetDrawColor(0, 0xff, 0xff);
            }
            DrawLine((const Vec3*)&g_ObstacleDebugRightLine[0], (const Vec3*)&g_ObstacleDebugRightLine[1]);
            SetDrawColor(0, 0, 0xff);
            DrawLine((const Vec3*)&g_GateDebugBoxLine[0], (const Vec3*)&g_GateDebugBoxLine[1]);
            SetDrawColor(0xff, 0, 0xff);
            DrawLine((const Vec3*)&g_GateDebugDirectionLine[0], (const Vec3*)&g_GateDebugDirectionLine[1]);
            SetDrawColor(0xff, 0, 0);
            DrawLine((const Vec3*)&g_PathTargetDebugLine[0], (const Vec3*)&g_PathTargetDebugLine[1]);
        }
    }
    return 1;
}

void BikeRace::SetDetailLevel(int level)
{
    g_ActiveLodSettings = LpGame->bladeRenderer ? g_BladeLodSettings : g_NonBladeLodSettings;
    static_cast<D3DIMSoultreeObject*>(localRacer->modelNode)->ApplyLodSettings(level);
    static_cast<D3DIMSoultreeObject*>(localRacer->riderCharacter->modelNode)->ApplyLodSettings(level);
    if (LpGame->mode.raceSettings.raceMode != kRaceModeGhostRace) {
        for (int i = 0; i < LpGame->mode.raceSettings.aiRacerCount; i++) {
            static_cast<D3DIMSoultreeObject*>(aiRacers[i]->modelNode)->ApplyLodSettings(level);
            static_cast<D3DIMSoultreeObject*>(aiRacers[i]->riderCharacter->modelNode)->ApplyLodSettings(level);
        }
    }
    for (int j = 0; j < LpGame->mode.raceSettings.networkPlayerCount; j++) {
        static_cast<D3DIMSoultreeObject*>(racerSlots[j]->modelNode)->ApplyLodSettings(level);
        static_cast<D3DIMSoultreeObject*>(racerSlots[j]->riderCharacter->modelNode)->ApplyLodSettings(level);
    }
}

int BikeRace::OnControlRelease(ControlEvent* event, InputButtonState* entry)
{
    if (TestInputEvent(DIK_5, 0, event, 0x80)) {
        drawChildren = 1 - drawChildren;
        return 1;
    }
    return 0;
}
