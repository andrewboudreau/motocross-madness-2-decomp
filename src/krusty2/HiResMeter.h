// HiResMeter.h
//
// The "MS Timers" debug meter: named timers that count calls and time with
// the processor's time stamp counter and print their rows on a debug overlay
// page. Its methods are in GUIManager.cpp.
#ifndef HI_RES_METER_H
#define HI_RES_METER_H

#include "GameObject.h"

// One named timer.
struct HiResMeterTimer {
    unsigned long startStampLow;              // time stamp counter at the start, low word
    unsigned long startStampHigh;             // high word, subtracted with borrow
    // Named after the "MS Timers [CallsThisTick-->TotMSThisTick
    // (AvgMSPerTick)] : (Per-call Peak/Avg)" columns Tick prints.
    float calls;
    float totalMs;                            // total time (per-call average = totalMs / calls)
    float callsThisTick;
    float msThisTick;
    float msAllTicks;                         // msThisTick summed each tick
    float ticks;
    float peakMs;                             // per-call peak
    char name[0x24];
};

class HiResMeter : public GameObject {
public:
    explicit HiResMeter(int flags);
    virtual ~HiResMeter();
    // Calibrates the time stamp counter against one second of
    // QueryPerformanceCounter time.
    virtual GameObject* SetRenderContext(RenderTarget* context);
    virtual int Tick(float frameTime);

    void ClearTickTimes();                    // per-tick counts (each game tick)
    void ResetTimerStats();                   // all counts of the used timers (page not shown)
    void ClearTimers();                       // all 50 entries and their names (constructor)

    unsigned char counterUsable;              // SetRenderContext calibrated the time stamp counter
    float millisecondsPerCounterTick;        // 1000 / signed counter delta
    int timerCount;                           // entries in use
    int field_0x38;                           // last selected timer; cleared by resets
    int overlayPage;                          // debug overlay page, -1 until assigned
    HiResMeterTimer timers[50];
};

#endif
