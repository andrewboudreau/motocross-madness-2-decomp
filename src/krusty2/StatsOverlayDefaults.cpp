// StatsOverlayDefaults.cpp
//
// The stats overlay's cue handler, which does nothing.
#include "TrackOverlay.h"

// The quarry event passes its cue index to its stats overlay; the overlay
// ignores it.
//! order: an identical-code fold, so its place is unknown -> ORIGINAL_UNITS.md#definition-order
void StatsOverlay::SetCueIndex(int)
{
}
