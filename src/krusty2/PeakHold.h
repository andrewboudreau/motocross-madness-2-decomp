// Value that holds its peak for a time (0x004cb670..0x004cb6d8; the TU is
// not established). Game.cpp constructs ten as globals with a 5000 hold for
// the slot 8 profile page. PeakHold is descriptive (no string names it).
#ifndef PEAK_HOLD_H
#define PEAK_HOLD_H

class PeakHold {
public:
    explicit PeakHold(unsigned int hold);
    int Peak();                                   // the peak, 0 once stale
    void Record(int value);                       // raise, or restart when stale

    unsigned int peakTime;                        // time stamp of the peak
    int peak;                                     // the largest value since peakTime
    unsigned int holdTime;                        // how long the peak is held
};

#endif
