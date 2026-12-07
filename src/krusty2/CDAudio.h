// The CD-audio player TrackGame keeps at +0x3340 (trkgame.cpp line 343
// allocates 0x10 bytes, calls Initialize, and its destructor deletes it;
// 0x00521a40 calls Stop). No RTTI and no __FILE__: the code at
// 0x00431050..0x004312a8 opens the MCI "cdaudio" device (literal 0x00568460)
// and drives the CD mixer line through the aux* API. The class and member
// names are provisional; the file name CDAudio.cpp is ours.
#ifndef CD_AUDIO_H
#define CD_AUDIO_H

class CDAudio {
public:
    CDAudio();                                // finds the CD aux device
    ~CDAudio();                               // closes an open device
    int Initialize();                         // opens the device
    void Stop();                              // MCI_STOP while playing
    int IsPlaying();                          // MCI_STATUS_MODE == MCI_MODE_PLAY
    int SetVolume(float percent);             // 0x00431140 (ret 4)
    int GetVolume(float* percent);            // 0x00431180 (ret 4)
    int Open();                               // MCI_OPEN "cdaudio", TMSF time format
    void Close();                             // restores the volume, MCI_CLOSE

    unsigned int device;                      // MCI device id
    unsigned int auxDevice;                   // aux device with AUXCAPS_CDAUDIO
    int opened;
    float savedVolume;                        // volume found by Open, restored by Close
};

#endif
