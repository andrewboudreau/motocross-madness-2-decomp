// BackgroundImageHooks.cpp
//
// The background image's default background drawing, which draws nothing.
#include "BackgroundImage.h"

//! codegen: defined apart from BackgroundImage.cpp, so that its caller keeps the call -> BACKGROUNDIMAGE.md#drawbackground
int BackgroundImage::DrawBackground(DirectDrawSurface* surface)
{
    return 1;
}
