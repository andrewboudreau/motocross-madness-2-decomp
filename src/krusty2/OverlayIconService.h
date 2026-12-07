// OverlayIconService.h
//
// The icons of an overlay, a list each overlay makes for itself.
#ifndef OVERLAY_ICON_SERVICE_H
#define OVERLAY_ICON_SERVICE_H

#include "ContainerList.h"
#include "DebugAlloc.h"

// An overlay's list of icons.
class OverlayIconService {
public:
    // A list with room for (and growing by) `capacity`; overlay.cpp defines
    // it.
    OverlayIconService(int capacity);
    virtual ~OverlayIconService() {}

    int field_0x04;                           // not touched here
    ContainerList<void*> field_0x08;
};

// An overlay's list, as Overlay::Attach makes it.
inline OverlayIconService* CreateOverlayIconService()
{
    return new(__FILE__, 90) OverlayIconService(10);
}

#endif
