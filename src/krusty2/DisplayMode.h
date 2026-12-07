// DisplayMode.h
//
// One display mode, as the display's mode table holds them: the camera reads
// the current mode's size, and the debug overlay prints "%d x %d %d bit".
#ifndef DISPLAY_MODE_H
#define DISPLAY_MODE_H

struct DisplayMode {
    int width;
    int height;
    int bitDepth;
    int refreshRate;          // the field FilterDisplayModes' duplicate test ignores
    int bufferCount;          // front plus back buffers: CreateModeSurfaces budgets w*h*bpp/8 per buffer and passes it - 1 to CreateFlipChain (DDSD_BACKBUFFERCOUNT); enumeration stores 2
    int hardwareUsable;       // listed for the Direct3D renderer (OptGraphicsDlg, ChooseDisplayMode); FilterDisplayModes and LimitDisplayModes clear it
    int bladeUsable;          // listed when bladeRenderer is set; FilterDisplayModes clears it when two surfaces exceed video memory
    int textureMemory;        // PCGame's CreateRenderTarget copies it to the display's textureMemory
    int nonLocalTextureMemory; // and this to its nonLocalTextureMemory
};

#endif
