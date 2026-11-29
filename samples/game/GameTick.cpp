// Game::Tick 0x004685d0/683 and HiResMeter::SetRenderContext 0x00488440/196.
// Both are exact under VC6 SP3 /O2. All four retail RDTSC instructions are in
// these two bodies; they are inline assembly in the original (docs/INLINE_ASM.md):
// VC6 has no RDTSC intrinsic, both functions have the ebp frame that an __asm
// block forces, and the stamps pass through [ebp-0xc]/[ebp-8] stack words.
// Simulation time comes from ReadClock, including unsigned wraparound and the
// 0.2-second clamp; the time-stamp counter feeds only the profiling meter.
#include <windows.h>
#include <string.h>
#include "../../src/reconstructed/Game.h"
#include "../../src/reconstructed/ControlInterface.h"
#include "../../src/reconstructed/HiResMeter.h"

extern int g_TickTime, g_PrepFrameTime, g_UpdateScreenTime, g_NetTime;

// Retail registers the profiling timer through what is a function-local static
// with a dynamic initialiser in VC6's expansion: guard byte 0x0065b488 (bit 0
// tested, then or-ed in) and value 0x0065b4b0. The value is the first timer
// with the name, else a new entry, else 49 once all 50 are taken; a found or
// new timer becomes the meter's selected one (+0x38). The guard and value are
// written out as file statics so tests/fixtures/game_tick_compare.cpp can
// reset them between scenarios.
static unsigned char gameTickTimerRegistered;
static int gameTickTimer;

static inline int RegisterHiResTimer(HiResMeter* meter, const char* name) {
    int i;
    for (i = 0; i < meter->timerCount; ++i)
        if (!strcmp(meter->timers[i].name, name)) {
            meter->field_0x38 = i;
            return i;
        }
    if (meter->timerCount >= 50)
        return 49;
    strncat(meter->timers[meter->timerCount].name, name, 31);
    meter->field_0x38 = meter->timerCount;
    meter->timerCount++;
    return meter->timerCount - 1;
}

// Inline profiling helpers. Their arguments (the meter and the timer index)
// are loaded before the RDTSC, which is how VC6 expands an inline function
// that contains __asm; the stamp is the raw 64-bit counter.
static inline void StopHiResTimer(HiResMeter* meter, int timer) {
    __int64 stamp;
    __asm {
        rdtsc
        mov dword ptr stamp, eax
        mov dword ptr stamp+4, edx
    }
    HiResMeterTimer* entry = &meter->timers[timer];
    float elapsed = (stamp - *(__int64*)&entry->startStampLow) * meter->millisecondsPerCounterTick;
    entry->calls += 1.0f;
    entry->totalMs = (float)(elapsed + entry->totalMs);
    entry->callsThisTick += 1.0f;
    entry->msThisTick = (float)(elapsed + entry->msThisTick);
    if (elapsed > entry->peakMs)
        entry->peakMs = (float)elapsed;
}

static inline void StartHiResTimer(HiResMeter* meter, int timer) {
    __int64 stamp;
    __asm {
        rdtsc
        mov dword ptr stamp, eax
        mov dword ptr stamp+4, edx
    }
    *(__int64*)&meter->timers[timer].startStampLow = stamp;
}

int Game::Tick() {
    if (!(gameTickTimerRegistered & 1)) {
        gameTickTimerRegistered |= 1;
        gameTickTimer = RegisterHiResTimer((HiResMeter*)g_HiResMeter, "Game::Tick");
    }

    StopHiResTimer((HiResMeter*)g_HiResMeter, gameTickTimer);
    StartHiResTimer((HiResMeter*)g_HiResMeter, gameTickTimer);

    if (!previousFrameClock)
        ResetClock();
    else
        frameClock = ReadClock();
    float delta = (frameClock - previousFrameClock) * 0.001f;
    // Retail overwrites the profiling peak with the unclamped frame duration.
    ((HiResMeter*)g_HiResMeter)->timers[gameTickTimer].peakMs = delta * 1000.0f;
    frameTime = delta;
    if (delta > 0.2f)
        delta = 0.2f;

    // ControlInterface's provisional declaration carries an opaque DWORD
    // argument. The caller passes float bits, not a numeric float-to-int
    // conversion.
    if (controlInterface)
        controlInterface->DispatchInput(*(int*)&delta);
    if (!inputSuspended) {
        unsigned int start = ReadClock();
        if (network)
            network->Update(delta);
        unsigned int now = ReadClock();
        g_NetTime = now - start;
        start = now;
        rootObject->Tick(delta);
        now = ReadClock();
        g_TickTime = now - start;
        ((HiResMeter*)g_HiResMeter)->ClearTickTimes();
        start = now;
        RenderFrame();
        now = ReadClock();
        g_PrepFrameTime = now - start;
        start = now;
        PresentFrame();
        now = ReadClock();
        g_UpdateScreenTime = now - start;
        rootObject->ReleaseDetached();
        renderTarget->AdvanceFrame();
    }
    previousFrameClock = frameClock;
    if (stepOneFrame) {
        paused = 1;
        stepOneFrame = 0;
    }
    return 1;
}

// Calibration: wait one second of QueryPerformanceCounter time (the accumulated
// interval is compared signed against the frequency) and scale the time-stamp
// counter cycles that passed meanwhile to milliseconds per cycle.
GameObject* HiResMeter::SetRenderContext(void* context) {
    GameObject::SetRenderContext(context);
    LARGE_INTEGER frequency;
    if (QueryPerformanceFrequency(&frequency)) {
        LARGE_INTEGER previous, current;
        __int64 start, end;
        unsigned __int64 accumulated = 0;
        QueryPerformanceCounter(&previous);
        __asm {
            rdtsc
            mov dword ptr start, eax
            mov dword ptr start+4, edx
        }
        while ((__int64)accumulated < frequency.QuadPart) {
            QueryPerformanceCounter(&current);
            accumulated += (unsigned __int64)current.QuadPart - previous.QuadPart;
            previous = current;
        }
        __asm {
            rdtsc
            mov dword ptr end, eax
            mov dword ptr end+4, edx
        }
        start = end - start;
        millisecondsPerCounterTick = 1000.0f / start;
        return this;
    }
    return 0;
}
