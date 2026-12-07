// KrustyVCRHeader.h
//
// The header of a ghost or replay file. KrustyVCR keeps the one it records
// (header) and hands it whole to the recorder (OpenRecording, SaveRecording);
// GhostFilesDlg and ReplayFilesDlg read the files' headers, SPRaceInfoDlg
// reads VCRtape.dat's, and KrustyUI keeps the header of the ghost raced
// against (ghostHeader).
#ifndef KRUSTY_VCR_HEADER_H
#define KRUSTY_VCR_HEADER_H

#include "RaceSettings.h"

// One racer of a recording (KrustyVCRHeader's racers): SetRacer writes one and
// GetRacer reads it back. The strings are copied with their lengths clamped to
// the array size less one.
struct KrustyVcrRacerRecord {
    int networkId;
    char aiIndex;
    char name[0x10];
    char bikeFile[0x40];  // SetRacer's model argument (Res\Ghost.mcf); the loader reads it back into bikeFile
    char riderFile[0x40];  // SetRacer's rider argument (Res\GhostRider.mcf); the loader reads it back into riderFile
    char bikeName[0x40];  // the loader passes it back to KrustyUI::ResolveBikeFile
    char riderName[0x40];  // the loader passes it back to KrustyUI::ResolveRiderFile
    int engineSize;
    int fourStroke;                           // KrustyUI's "BikeFourStroke_%02d"
    int plateNumber;  // SetRacer's last argument is TrackGameMode plateNumber / slots[j].plateNumber; read back into plate
};

struct KrustyVCRHeader {
    char magic[8];                            // "MCMVCR", stamped for a new recording
    char version[8];                          // "2.0" plus 0x1a
    char description[0x20];                   // SaveRecording's
    float lengthSeconds;                      // SaveRecording stores it, RecordedLength returns it; the menus show it as a time
    RaceSettings raceSettings;                // the race's settings, stamped for a new recording; a ghost race copies them back
    int racerCount;                           // racers recorded (the loader)
    KrustyVcrRacerRecord racers[11];          // SetRacer / GetRacer; the menus show racers[0]'s name, engine size and four-stroke flag
};

#endif
