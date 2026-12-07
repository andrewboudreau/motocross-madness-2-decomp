// OverlayRect.h
//
// A screen rectangle as the overlays keep it: Overlay's screen and source
// rectangles, and TextQueueOverlay's.
#ifndef OVERLAY_RECT_H
#define OVERLAY_RECT_H

struct OverlayRect {
    int left;
    int top;
    int right;
    int bottom;
};

inline OverlayRect MakeOverlayRect(int left, int top, int right, int bottom)
{
    OverlayRect rect;
    rect.left = left;
    rect.top = top;
    rect.right = right;
    rect.bottom = bottom;
    return rect;
}

#endif
