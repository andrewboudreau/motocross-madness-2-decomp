// HiResMeterStorage.cpp
//
// Game's pointer to the debug meter.

#include "HiResMeter.h"

class GameHiResMeterView;
extern HiResMeter g_HiResMeterInstance;

// The meter itself, seen through Game's smaller declaration, which shares
// its GameObject base and counterUsable; the cast makes no second meter.
GameHiResMeterView* g_HiResMeter =
    reinterpret_cast<GameHiResMeterView*>(&g_HiResMeterInstance);
