// CDAudio.h
//
// The CD-audio player TrackGame keeps (TrackGame::cdAudio): it opens the MCI
// "cdaudio" device and sets the CD's volume through the aux mixer line.
#ifndef CD_AUDIO_H
#define CD_AUDIO_H

class CDAudio {
public:
    CDAudio();                                // finds the CD aux device
    ~CDAudio();                               // closes an open device
    int Initialize();                         // opens the device
    void Stop();                              // MCI_STOP while playing
    int IsPlaying();                          // MCI_STATUS_MODE == MCI_MODE_PLAY
    int SetVolume(float percent);
    int GetVolume(float* percent);
    int Open();                               // MCI_OPEN "cdaudio", TMSF time format
    void Close();                             // restores the volume, MCI_CLOSE

    unsigned int device;                      // MCI device id
    unsigned int auxDevice;                   // aux device with AUXCAPS_CDAUDIO
    int opened;
    float savedVolume;                        // volume found by Open, restored by Close
};

#endif
