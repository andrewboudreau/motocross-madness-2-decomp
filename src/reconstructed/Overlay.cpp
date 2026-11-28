#include <string.h>

#include "Overlay.h"

#include "Camera.h"
#include "DebugAlloc.h"
#include "PCTextureMap.h"
#include "Tgafile.h"
#include "TrackGame.h"
#include "D3DConstants.h"

// overlay.cpp (literal __FILE__ "D:\aardvark\VC\krusty2\overlay.cpp" at
// 0x0056f758): 0x004b5e20-0x004b6b20, followed by Palette8.cpp. Names are
// provisional.

// The 256x256 texture every Overlay shares at +0x34 (only overlay.cpp
// references 0x00689110).
static TextureMap* g_UnknownOverlayTexture689110;

// 0x004b5e20
Overlay::Overlay(int flags, int layOutOnRender) : GameObject(flags) {
    overlayTexture = 0;
    backingTexture = 0;
    pixelFormat = 0;
    scaleRect = 1;
    memset(quadVertices, 0, sizeof(quadVertices));
    memset(&sourceRect, 0, sizeof(sourceRect));
    hasSourceRect = 0;
    overlayAlpha = 0xff;
    alphaBlended = 0;
    sharedTexture = 0;
    textService = 0;
    iconService = 0;
    this->layOutOnRender = layOutOnRender;
}

// 0x004b5ec0 (scalar deleting wrapper 0x004b5ea0): the last Overlay to
// release the shared texture forgets it.
Overlay::~Overlay() {
    if (sharedTexture) {
        int count = sharedTexture->Release();
        if (count == 0)
            g_UnknownOverlayTexture689110 = 0;
    }
    if (textService) {
        delete textService;
        textService = 0;
    }
    if (iconService) {
        delete iconService;
        iconService = 0;
    }
}

// Slot 10 runs the GameObject update. Retail's copy of this body was folded
// (/OPT:ICF) into the identical 13-byte 0x00499ae0 in krustyui.cpp's code, so
// its place in overlay.cpp is not known; it follows the destructor, as in the
// class declaration.
int Overlay::Tick(float frameTime) {
    return GameObject::Tick(frameTime);
}

// 0x004b5f50
Overlay* Overlay::Attach(RenderTarget* target, TextureMap* texture,
                                        const OverlayRect* rect, int scaleRect,
                                        const OverlayRect* source, float depth,
                                        char withText, const char* textArchive, const char** fontNames,
                                        int fontCount, int textFormat, TextureContext* textures) {
    GameObject::SetRenderContext(target);
    overlayDepth = depth;
    overlayTexture = texture;
    this->scaleRect = scaleRect;
    // Through the Target() accessor VC6 allocates the registers differently.
    pixelFormat = ((RenderTarget*)renderContext)->surfacePixelFormat;
    screenRect = *rect;
    if (source) {
        sourceRect = *source;
        hasSourceRect = 1;
    }
    LayOutQuad();

    if (withText)
        textService = TextService::Create(
            textArchive, fontNames, fontCount, textFormat, g_TrackGame->textureManager, quadVertices[0].sx, quadVertices[0].sy,
            quadVertices[2].sx - quadVertices[0].sx, quadVertices[2].sy - quadVertices[0].sy, textures);
    else
        textService = 0;

    iconService = CreateOverlayIconService();

    if (!g_UnknownOverlayTexture689110) {
        g_UnknownOverlayTexture689110 =
            new(__FILE__, 107) PCTextureMap(g_TrackGame->textureManager, 1);
        g_UnknownOverlayTexture689110->CreateSurface(0, 0x100, 0x100, 0x100, 0x100,
                                                     Target()->surfacePixelFormat, Target()->surfacePixelFormat,
                                                     0, 8, 0, 1, 0, 5, 6, 0, 0x80, 0xff00ff);
        void* bits = g_UnknownOverlayTexture689110->LockSurface(0, 0, 0);
        memset(bits, 0, PixelFormatBytesPerPixel(g_UnknownOverlayTexture689110->mapFormat) << 16);
        g_UnknownOverlayTexture689110->UnlockSurface(0);
        sharedTexture = g_UnknownOverlayTexture689110;
    } else {
        sharedTexture = g_UnknownOverlayTexture689110;
        g_UnknownOverlayTexture689110->AddRef();
    }
    return this;
}

// 0x004b61a0: draws the quad with the overlay texture, saving and restoring
// texture stage 0 state 0xc.
int Overlay::Render3D() {
    int saved;

    overlayTexture->Bind();
    Target()->GetTextureStageState(0, D3DTSS_ADDRESS, &saved);
    Target()->SetTextureStageState(0, D3DTSS_ADDRESS, D3DTADDRESS_CLAMP);
    Target()->SetRenderState(D3DRENDERSTATE_FOGENABLE, 0, 0);
    if (layOutOnRender)
        LayOutQuad();

    int format = overlayTexture->mapFormat;
    if (format != 4444 && format != 8888) {
        Target()->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
        Target()->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        Target()->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
        if (alphaBlended) {
            Target()->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
            Target()->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        } else {
            Target()->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        }
    } else {
        Target()->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
        Target()->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        Target()->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
        if (alphaBlended) {
            Target()->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
            Target()->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            Target()->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
        } else {
            Target()->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
            Target()->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        }
        Target()->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, 1, 0);
    }

    Target()->SetAlphaTest(0);
    Target()->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, 0, 0);
    Target()->SetRenderState(D3DRENDERSTATE_ZENABLE, 0, 0);
    Target()->SetRenderState(D3DRENDERSTATE_TEXTUREPERSPECTIVE, 0, 0);
    if (!Target()->DrawPrimitive(D3DPT_TRIANGLEFAN, D3DFVF_TLVERTEX, (int)quadVertices, 4, 0))
        return 0;
    Target()->SetRenderState(D3DRENDERSTATE_ZWRITEENABLE, 1, 0);
    Target()->SetRenderState(D3DRENDERSTATE_ZENABLE, 1, 0);
    Target()->SetRenderState(D3DRENDERSTATE_ALPHATESTENABLE, 0, 0);
    Target()->SetTextureStageState(0, D3DTSS_ADDRESS, saved);
    return 1;
}

// 0x004b6380. The screen rectangle is in 640x480 units when +0xe4 is set;
// the quad is clipped (with its texture coordinates) to the right and
// bottom of the camera viewport and to the render target.
void Overlay::LayOutQuad() {
    float u0, v0, u1, v1;
    if (hasSourceRect) {
        float width = (float)overlayTexture->textureWidth;
        u0 = (float)sourceRect.left / width;
        float height = (float)overlayTexture->textureHeight;
        v0 = (float)sourceRect.top / height;
        u1 = (float)sourceRect.right / width;
        v1 = (float)sourceRect.bottom / height;
    } else {
        u0 = 0.0f;
        v0 = 0.0f;
        u1 = 1.0f;
        v1 = 1.0f;
    }

    int left, top, maxX, maxY;
    Camera* camera = Target()->currentCamera;
    if (camera) {
        CameraRect viewport;
        camera->GetViewportRect(&viewport);
        maxX = viewport.right - 1;
        maxY = viewport.bottom - 1;
        left = viewport.left;
        top = viewport.top;
    } else {
        maxX = Target()->targetWidth - 1;
        maxY = Target()->targetHeight - 1;
        left = 0;
        top = 0;
    }

    float originX, originY, x0, y0, x1, y1;
    if (scaleRect) {
        float scaleX = (float)maxX * (1.0f / 640.0f);
        originX = (float)left;
        x0 = (float)screenRect.left * scaleX + originX;
        float scaleY = (float)maxY * (1.0f / 480.0f);
        originY = (float)top;
        y0 = (float)screenRect.top * scaleY + originY;
        x1 = (float)screenRect.right * scaleX + originX;
        y1 = (float)screenRect.bottom * scaleY + originY;
    } else {
        originX = (float)left;
        x0 = (float)screenRect.left + originX;
        x1 = (float)screenRect.right + originX;
        originY = (float)top;
        y0 = (float)screenRect.top + originY;
        y1 = (float)screenRect.bottom + originY;
    }

    float limitX = (float)(left + maxX);
    if (x1 >= limitX) {
        u1 = u0 + (u1 - u0) * (1.0f - (x1 - maxX - originX) / (x1 - x0));
        x1 = limitX;
    }
    float limitY = (float)(top + maxY);
    if (y1 >= limitY) {
        v1 = v0 + (v1 - v0) * (1.0f - (y1 - maxY - originY) / (y1 - y0));
        y1 = limitY;
    }
    if (x0 <= 0.0f)
        x0 = 0.0f;
    if (y0 <= 0.0f)
        y0 = 0.0f;
    float targetWidth = (float)Target()->targetWidth;
    if (x1 >= targetWidth)
        x1 = targetWidth;
    float targetHeight = (float)Target()->targetHeight;
    if (y1 >= targetHeight)
        y1 = targetHeight;

    quadVertices[0].sx = x0;
    quadVertices[0].sy = y0;
    quadVertices[0].sz = overlayDepth;
    quadVertices[0].rhw = 1.0f;
    quadVertices[0].specular = 0;
    quadVertices[0].tu = u0;
    quadVertices[0].tv = v0;
    quadVertices[1].sx = x1;
    quadVertices[1].sy = y0;
    quadVertices[1].sz = overlayDepth;
    quadVertices[1].rhw = 1.0f;
    quadVertices[1].specular = 0;
    quadVertices[1].tu = u1;
    quadVertices[1].tv = v0;
    quadVertices[2].sx = x1;
    quadVertices[2].sy = y1;
    quadVertices[2].sz = overlayDepth;
    quadVertices[2].rhw = 1.0f;
    quadVertices[2].specular = 0;
    quadVertices[2].tu = u1;
    quadVertices[2].tv = v1;
    quadVertices[3].sx = x0;
    quadVertices[3].sy = y1;
    quadVertices[3].sz = overlayDepth;
    quadVertices[3].rhw = 1.0f;
    quadVertices[3].specular = 0;
    quadVertices[3].tu = u0;
    quadVertices[3].tv = v1;

    unsigned int color = alphaBlended ? (overlayAlpha << 24) | 0xffffff : 0xffffffff;
    quadVertices[0].color = color;
    quadVertices[1].color = color;
    quadVertices[2].color = color;
    quadVertices[3].color = color;
}

// 0x004b6710. A rectangle as wide as the texture is copied in one block.
// Not exact (105 of 365 bytes: the same instructions with other registers;
// docs/OVERLAY_RESTORE_RECT.md).
int Overlay::RestoreRect(const OverlayRect* rect) {
    // Model the decoded left/top/right/bottom access order, including faults,
    // and the two rereads after the lock callbacks. This qualification
    // describes reconstructed behavior, not an original type.
    const volatile OverlayRect* view = rect;
    int left = view->left;
    int initialTop = view->top;
    int width = view->right - left;
    int height = view->bottom - initialTop;
    int whole;
    int bytes;
    if (width == overlayTexture->textureWidth) {
        bytes = PixelFormatBytesPerPixel(overlayTexture->mapFormat) * overlayTexture->textureWidth * height;
        whole = 1;
    } else {
        bytes = PixelFormatBytesPerPixel(overlayTexture->mapFormat) * width;
        whole = 0;
    }

    long sourcePitch, pitch;
    unsigned char* source = (unsigned char*)backingTexture->LockSurface(0, &sourcePitch, DDLOCK_WAIT | DDLOCK_READONLY | DDLOCK_NOSYSLOCK);
    unsigned char* bits = (unsigned char*)overlayTexture->LockSurface(0, &pitch, DDLOCK_WAIT | DDLOCK_NOSYSLOCK);
    if (!source || !bits)
        return 0;

    int top = view->top;
    if (whole) {
        memcpy(bits + top * pitch, source + top * sourcePitch, bytes);
    } else {
        int offset = top * sourcePitch;
        offset += PixelFormatBytesPerPixel(overlayTexture->mapFormat) * view->left;
        source += offset;
        bits += offset;
        for (int y = 0; y < height; y++) {
            memcpy(bits, source, bytes);
            source += sourcePitch;
            bits += pitch;
        }
    }
    backingTexture->UnlockSurface(0);
    overlayTexture->UnlockSurface(0);
    return 1;
}

// 0x004b6880
int Overlay::TintRows(int row, int count, unsigned short color) {
    long sourcePitch, pitch;
    void* source = sharedTexture->LockSurface(0, &sourcePitch, DDLOCK_WAIT | DDLOCK_NOSYSLOCK);
    void* bits = overlayTexture->LockSurface(0, &pitch, DDLOCK_WAIT | DDLOCK_NOSYSLOCK);
    if (!source || !bits)
        return 0;

    if (overlayTexture->mapFormat == 4444) {
        unsigned short* from = (unsigned short*)source + sourcePitch * row / 2;
        unsigned short* to = (unsigned short*)bits + pitch * row / 2;
        for (int y = 0; y < count; y++) {
            unsigned short* s = from;
            unsigned short* d = to;
            for (int x = 0; x < overlayTexture->textureWidth; x++) {
                if ((*s & 0x7fff) == 0x7fff) {
                    *d = (unsigned short)color;
                    *s = 0;
                }
                s++;
                d++;
            }
            to += pitch / 2;
            from += sourcePitch / 2;
        }
    } else if (overlayTexture->mapFormat == 1555) {
        unsigned short* from = (unsigned short*)source + sourcePitch * row / 2;
        unsigned short* to = (unsigned short*)bits + pitch * row / 2;
        unsigned short converted =
            (unsigned short)((((color & 0xff00) | 0xf000) << 3) | ((color & 0xf0) << 2) | ((color & 0xf) << 1));
        for (int y = 0; y < count; y++) {
            unsigned short* s = from;
            unsigned short* d = to;
            for (int x = 0; x < overlayTexture->textureWidth; x++) {
                if ((*s & 0x7fff) == 0x7fff) {
                    *d = converted;
                    *s = 0;
                }
                s++;
                d++;
            }
            to += pitch / 2;
            from += sourcePitch / 2;
        }
    }
    if (overlayTexture->UnlockSurface(0) && sharedTexture->UnlockSurface(0))
        return 1;
    return 0;
}

// 0x004b6a70 (declared in OverlayIconService.h)
OverlayIconService::OverlayIconService(int capacity) {
    field_0x08.Init(capacity, capacity);
}
