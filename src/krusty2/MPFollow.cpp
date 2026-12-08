// MPFollow.cpp
//
// The tag event's followed racer, the racer who is IT, and its ball. The
// host picks the racer to follow; the switch banks the previous racer's run
// and tells the others; the ball replays its recorded state deltas.

#include <stdlib.h>

#include "BikeRace.h"
#include "TrackGame.h"
#include "KrustyBikeCore.h"
#include "RaceSound.h"
#include "Krusty3DObjects.h"   // BonusObjectManager (the score board)

// The replay's angle delta step: pi / 64, with pi written 3.14159f.
#define GHOST_ANGLE_STEP (3.14159f / 64.0f)

// Applies a kind-0x10 replay delta to the ball's state and
// copies the state into `part` (the same shape as KrustyBike's
// ApplyStateDelta).
void TagBall::ApplyReplayDelta(const TagBallStateDelta* delta,
                               TagBallReceivedState* part)
{
    Vector3 d0(delta->velocity[0] * 0.234375f, delta->velocity[1] * 0.234375f, delta->velocity[2] * 0.234375f);
    Vector3 d1(delta->position[0] * 0.234375f, delta->position[1] * 0.234375f, delta->position[2] * 0.234375f);
    Vector3 d2(delta->angularVelocity[0] * GHOST_ANGLE_STEP, delta->angularVelocity[1] * GHOST_ANGLE_STEP, delta->angularVelocity[2] * GHOST_ANGLE_STEP);
    velocity += d0;
    position += d1;
    angularVelocity += d2;
    roll += delta->angles[0] * GHOST_ANGLE_STEP;
    pitch += delta->angles[1] * GHOST_ANGLE_STEP;
    yaw += delta->angles[2] * GHOST_ANGLE_STEP;
    int step;
    if (delta->step & 1)
        step = (delta->step >> 1) * 8;
    else
        step = delta->step >> 1;
    part->record.timeStep = step;
    runningTime += part->record.timeStep;
    part->record.runningTime = runningTime;
    part->record.velocity = velocity;
    part->record.position = position;
    part->record.angularVelocity = angularVelocity;
    part->record.roll = roll;
    part->record.pitch = pitch;
    part->record.yaw = yaw;
}

void TagBall::SetRecorder(KrustyVCR* vcr)
{
    recorder = vcr;
}

// The host picks the racer to follow: the only one still racing, or a
// random still-racing one, or its own racer when none is; then tells the
// players and the replay recorder.
//! codegen: tries declared in its branch, the scale parenthesised, the id stored first -> FOLLOWRACER.md#trackgameviewownerpickfollowedracer
void TrackGameViewOwner::PickFollowedRacer()
{
    if (!LpGame->LpNetworkInterface || !LpGame->LpNetworkInterface->isHost)
        return;
    int racing = 0;
    int iterator = 0;
    KrustyBike* last = NULL;
    KrustyBike* racer = raceView->NextBike(&iterator);
    while (racer) {
        if (racer->outOfRace == 0) {
            last = racer;
            racing++;
        }
        racer = raceView->NextBike(&iterator);
    }
    if (racing == 0) {
        followedRacer = raceView->localRacer;
    } else if (racing == 1) {
        followedRacer = last;
    } else {
        int tries = 0;
        BikeRace* selectionView = raceView;
        int count = selectionView->racerCount;
        // A random slot, then the next one still racing.
        int index = (int)((rand() * (1.0f / 32768.0f)) * count);
        while (selectionView->racerSlots[index]->outOfRace == 1 && tries < count) {
            index++;
            if (index >= count)
                index = 0;
            tries++;
        }
        followedRacer = selectionView->racerSlots[index];
    }
    VcrFollowRecord follow;
    follow.followedRacerId = followedRacer->netId;
    follow.request = 0;
    LpGame->LpNetworkInterface->Send(0x87, &follow, sizeof(follow), LpGame->LpNetworkInterface->localPlayer, 0);
    if (raceView->replayVcr && LpGame->mode.saveReplay && !LpGame->playingReplay)
        raceView->replayVcr->QueueRecord(0x87, followedRacer->netId, &follow, 1);
}

// Switches the followed racer from `previous` to `racer`. The
// previous racer banks its run (tagRun into totalTagRun, the best into
// bestTagRun), both racers get their spawn protection for five seconds and
// every other racer hears of it; the view's own racer taking over scores 2500.
//! nonmatching -> FOLLOWRACER.md#trackgameviewownersetfollowedracer
void TrackGameViewOwner::SetFollowedRacer(KrustyBike* racer, KrustyBike* previous, int tell)
{
    if (previous) {
        previous->totalTagRun += previous->tagRun;
        // The best run, compared through locals as EventManager keeps it.
        float best = previous->bestTagRun;
        float run = previous->tagRun;
        previous->bestTagRun = best > run ? previous->bestTagRun : previous->tagRun;
        previous->tagRun = 0.0f;
        previous->SetSpawnProtection(1, 5.0f, 0);
        if (ball)
            ball->asleep = 0;
    }
    // The tag event keeps a float in gateCount (TrackGame.h).
    *(float*)&gateCount = 5.0f;
    if (tell)
        raceView->localRacer->SendFollowedRacer(racer, false);
    if (racer) {
        raceView->raceSound->PlayItSound();
        racer->SetSpawnProtection(1, 5.0f, 0);
    }
    AnnounceFollowedRacer(racer, previous);
    if (racer == raceView->localRacer && previous && previous != racer) {
        racer->score += 2500.0f;
        if (raceView->scoreBoard)
            raceView->scoreBoard->ShowValue(2500.0f, 1.0f);
    }
    followedRacer = racer;
}

// Every other racer hears about the new and the previous racer,
// and the new racer hears about each of them.
void TrackGameViewOwner::AnnounceFollowedRacer(KrustyBike* racer, KrustyBike* previous)
{
    int iterator = 0;
    for (KrustyBike* other = raceView->NextBike(&iterator); other;
         other = raceView->NextBike(&iterator)) {
        if (other == racer)
            continue;
        if (racer)
            racer->IgnoreCollisionsWith(other);
        if (previous && previous != other)
            other->IgnoreCollisionsWith(previous);
        if (racer)
            other->IgnoreCollisionsWith(racer);
    }
}
