// SkyCube.h
//
// The sky: a sky box kept centred on the camera, a set height above it. The
// quarry event's loader creates it.
#ifndef SKY_CUBE_H
#define SKY_CUBE_H

#include "CubeDraw.h"

class SkyCube : public DrawableCube {
public:
    explicit SkyCube(int flags);
    virtual int Tick(float frameTime);                 // recentres the cube
    // DrawableCube's loader, then the height above the camera.
    SkyCube* Create(RenderTarget* value, FileStream* stream, TextureContext* context,
                                   float height);

    float centerHeight;                       // height of the cube's centre above the camera
};

#endif
