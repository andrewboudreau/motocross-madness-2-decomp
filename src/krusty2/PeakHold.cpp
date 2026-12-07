// PeakHold.cpp
//
// Values that hold their peak for a time.

#include "PeakHold.h"

// The current time in milliseconds.
unsigned int ReadClock();

PeakHold::PeakHold(unsigned int hold)
{
    peak = 0;
    peakTime = ReadClock();
    holdTime = hold;
}

int PeakHold::Peak()
{
    if (ReadClock() - peakTime > holdTime)
        return 0;
    return peak;
}

void PeakHold::Record(int value)
{
    unsigned int now = ReadClock();
    if (value > peak || now - peakTime > holdTime) {
        peak = value;
        peakTime = now;
    }
}
