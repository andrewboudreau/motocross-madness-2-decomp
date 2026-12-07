// KrustyVCR.cpp
//
// KrustyVCR's methods: they start a recording or playback, keep the
// recording's length and description in its header, and store and read back
// the racers it holds.

#include <string.h>

#include "KrustyVCR.h"
#include "BikeRace.h"
#include "TrackGame.h"

// Copies at most sizeof(destination) - 1 characters of `source` into the
// character array `destination` and terminates the copy.
//! codegen: a macro, so each copy addresses the array afresh -> KRUSTYVCR.md#copy_truncated
#define COPY_TRUNCATED(destination, source)                                   \
    {                                                                         \
        int length = strlen(source);                                          \
        int count = length > (int)sizeof(destination) - 1                     \
                        ? (int)sizeof(destination) - 1                        \
                        : length;                                             \
        strncpy(destination, source, count);                                  \
        destination[count] = 0;                                               \
    }

// Starts the recorder on `file` (mode 0 records, 1 plays back).
// A new recording first stamps the "MCMVCR" signature, the version string and
// the current race settings into the block it hands over.
int KrustyVCR::OpenRecording(RecorderCallbackProc callback, int mode, char* name,
                                     VCRFile* file)
{
    replayLength = 0;
    if (mode == 0) {
        COPY_TRUNCATED(header.magic, "MCMVCR")
        COPY_TRUNCATED(header.version, "2.0\x1a")
        header.lengthSeconds = 0;
        memcpy(&header.raceSettings, &g_TrackGame->mode.raceSettings, sizeof(RaceSettings));
    }
    return Start((int)callback, (int)&header, sizeof(header), mode, (int)name, 0x58,
                 file);
}

void KrustyVCR::SetReplayLength(float time, int flag)
{
    replayLength = time;
}

float KrustyVCR::RecordedLength()
{
    return header.lengthSeconds;
}

void KrustyVCR::SaveRecording(float duration, char* description, int flag)
{
    COPY_TRUNCATED(header.description, description)
    header.lengthSeconds = duration;
    CloseFile((int)&header, sizeof(header), flag);
}

void KrustyVCR::SetRacer(int id, char ai, int slot, char* name, char* model,
                                      char* rider, char* bikeName, char* riderName,
                                      int engineSize, int fourStroke, int value)
{
    header.racers[slot].networkId = id;
    header.racers[slot].aiIndex = ai;
    COPY_TRUNCATED(header.racers[slot].name, name)
    COPY_TRUNCATED(header.racers[slot].bikeFile, model)
    COPY_TRUNCATED(header.racers[slot].riderFile, rider)
    COPY_TRUNCATED(header.racers[slot].bikeName, bikeName)
    COPY_TRUNCATED(header.racers[slot].riderName, riderName)
    header.racers[slot].engineSize = engineSize;
    header.racers[slot].fourStroke = fourStroke;
    header.racers[slot].plateNumber = value;
}

void KrustyVCR::GetRacer(int* id, char* ai, int index, char* name, char* model,
                                      char* rider, char* bikeName, char* riderName,
                                      int* engineSize, int* fourStroke, int* value)
{
    *id = header.racers[index].networkId;
    *ai = header.racers[index].aiIndex;
    strcpy(name, header.racers[index].name);
    strcpy(model, header.racers[index].bikeFile);
    strcpy(rider, header.racers[index].riderFile);
    strcpy(bikeName, header.racers[index].bikeName);
    strcpy(riderName, header.racers[index].riderName);
    *engineSize = header.racers[index].engineSize;
    *fourStroke = header.racers[index].fourStroke;
    *value = header.racers[index].plateNumber;
}
