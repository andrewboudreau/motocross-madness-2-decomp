// Followed-racer picker; original TU ownership is unknown.
// See docs/FOLLOWED_RACER_PICKER.md for the bounded functional review.
#include <stdlib.h>
#include "../../src/reconstructed/BikeRace.h"
#include "../../src/reconstructed/TrackGame.h"
#include "../../src/krusty2/vehicle/KrustyBikeCore.h"

#ifndef UNKNOWN_RANDOM_UNIT
#define UNKNOWN_RANDOM_UNIT() (rand() * (1.0f / 32768.0f))
#endif

// 0x004a9d20: the host picks the racer to follow: the only one still racing
// (+0x4a0 clear), or a random still-racing one, or its own racer when none
// is; then tells the players (message 0x87) and the replay recorder.
// Status: exact (340/340). `tries` is declared in the random-pick branch,
// ahead of rand(): with it at the top VC6 coalesces `last` instead of `tries`
// with the zero register (67/342); after the index computation it scores
// 147. The record's id is stored before its request byte (329 the other way
// round). Both are inferred from the bytes.
void TrackGameViewOwner::PickFollowedRacer()
{
    if (!g_TrackGame->network || !g_TrackGame->network->isHost)
        return;
    int racing = 0;
    int iterator = 0;
    KrustyBike* last = 0;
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
        // Retail keeps this view across rand(), then reads its slot array.
        BikeRace* selectionView = raceView;
        int count = selectionView->racerCount;
        int index = (int)(UNKNOWN_RANDOM_UNIT() * count);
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
    g_TrackGame->network->Send(0x87, &follow, sizeof(follow), g_TrackGame->network->localPlayer, 0);
    if (raceView->replayVcr && g_TrackGame->mode.saveReplay && !g_TrackGame->playingReplay)
        raceView->replayVcr->QueueRecord(0x87, followedRacer->netId, &follow, 1);
}
