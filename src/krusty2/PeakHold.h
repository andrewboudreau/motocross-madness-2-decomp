// PeakHold.h
//
// A value that holds its peak for a time: Game.cpp's frame-time profile
// keeps ten, each held 5000 ms, and each managed texture group three.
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
