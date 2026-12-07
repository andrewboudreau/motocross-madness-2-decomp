// 36-byte display-mode record. Tables of these sit at +0x10 of the display
// object, with the current index at +0x0c: Camera 0x0042e550 reads the
// current mode's size through RenderTarget+0x04, and Game slot 8 prints
// "%d x %d %d bit" from the object at Game+0x0c.
#ifndef DISPLAY_MODE_H
#define DISPLAY_MODE_H

struct DisplayMode {
    int width;
    int height;
    int bitDepth;
    int refreshRate;          // the field PCGame slot 34's duplicate test ignores
    int bufferCount;          // front plus back buffers: CreateModeSurfaces (0x004ca520) budgets w*h*bpp/8 per buffer and passes it - 1 to CreateFlipChain (DDSD_BACKBUFFERCOUNT); enumeration stores 2
    int hardwareUsable;       // listed for the Direct3D renderer (OptGraphicsDlg, ChooseDisplayMode); FilterDisplayModes and 0x004c0760 clear it
    int bladeUsable;          // listed when bladeRenderer is set; FilterDisplayModes clears it when two surfaces exceed video memory
    int textureMemory;        // PCGame slot 31 copies it to Display textureMemory (+0x58)
    int nonLocalTextureMemory; // +0x20 and this to nonLocalTextureMemory (+0x5c)
};

#endif
