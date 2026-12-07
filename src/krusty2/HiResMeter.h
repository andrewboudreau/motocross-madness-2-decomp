#ifndef HI_RES_METER_H
#define HI_RES_METER_H

#include "GameObject.h"

// RTTI: HiResMeter : GameObject (vtable 0x00554170). A global instance at
// 0x0067b468 (initializer 0x00488340) prints timer rows on a DebugOverlay
// page.
struct HiResMeterTimer {
    unsigned long startStampLow;              // raw counter low word (0x00468712)
    unsigned long startStampHigh;             // high word, subtracted with borrow
    // Named after slot 10's "MS Timers [CallsThisTick-->TotMSThisTick
    // (AvgMSPerTick)] : (Per-call Peak/Avg)" columns.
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
    virtual ~HiResMeter();                    // 0x00488430 (deleting wrapper 0x00488410)
    // Retail calibrates RDTSC. The functional candidate uses
    // the same calibration algorithm with a QPC profiling counter.
    virtual GameObject* SetRenderContext(void* context);
    virtual int Tick(float frameTime);

    void ClearTickTimes();                    // per-tick counts (each game tick, 0x00468807)
    void ResetTimerStats();                   // all counts of the used timers (page not shown)
    void ClearTimers();                       // all 50 entries and their names (constructor)

    unsigned char counterUsable;              // slot 8 calibrated the time stamp counter
    float millisecondsPerCounterTick;        // 1000 / signed counter delta
    int timerCount;                           // entries in use
    int field_0x38;                           // last selected timer; cleared by resets
    int overlayPage;                          // debug overlay page, -1 until assigned
    HiResMeterTimer timers[50];
};

#endif
