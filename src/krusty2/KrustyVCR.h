// KrustyVCR.h
//
// KrustyVCR, the race's recorder: bikerace.cpp keeps one for the replay being
// recorded or played (replayVcr) and one for the ghost (ghostVcr), and
// InGameProcs.cpp reads the replay's recorded length. Only the members used
// here are declared.
#ifndef KRUSTY_VCR_H
#define KRUSTY_VCR_H

#include "KrustyVCRHeader.h"
#include "Recorder.h"

class VCRFile;

class KrustyVCR : public VCRInterface {
public:
    KrustyVCR() {}

    // Opens `name` in `file` through `callback` for recording
    // (mode 0) or playback (mode 1); 0 on failure.
    int OpenRecording(RecorderCallbackProc callback, int mode, char* name,
                              VCRFile* file);
    float RecordedLength();            // in seconds
    void SetReplayLength(float time, int flag);
    // Saves the recording with its length and description.
    void SaveRecording(float length, char* description, int flag);
    // Describes a racer of the recording: its network id, AI
    // index (a char), record slot, name, model files, bike and rider names,
    // engine size, four-stroke flag and plate number. GetRacer copies
    // record `index`'s fields back out.
    void SetRacer(int id, char ai, int slot, char* name, char* model,
                               char* rider, char* bikeName, char* riderName, int engineSize,
                               int fourStroke, int value);
    void GetRacer(int* id, char* ai, int index, char* name, char* model, char* rider,
                               char* bikeName, char* riderName, int* engineSize, int* fourStroke,
                               int* value);

    float replayLength;                       // SetReplayLength (BikeRace's Tick, each frame)
    // The header OpenRecording and SaveRecording hand to the
    // recorder as one block.
    KrustyVCRHeader header;
};

#endif
