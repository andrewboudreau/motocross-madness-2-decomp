// cursor.cpp
//
// The mouse cursor: loads its image and draws it each frame at the mouse's
// position in the game window, or where its control bindings put it.

#include <windows.h>

#include "GameCursor.h"

#include "BackgroundImage.h"
#include "ControlInterface.h"
#include "D3DConstants.h"
#include "DebugAlloc.h"
#include "MatrixUtil.h"
#include "PCRenderTarget.h"
#include "PCTextureMap.h"
#include "Tgafile.h"
#include "TrackGame.h"
#include "ResourceEntry.h"

GameCursor::GameCursor(int flags) : GameObject(flags)
{
    bindingX = NULL;
    bindingY = NULL;
    cursorTexture = NULL;
    currentFrame = 0;
    hotSpotX = 1;
    hotSpotY = 1;
    backgroundImage = NULL;
    backgroundRegion = -1;
    redrawFrames = 0;
    drawScale = 1.0f;
}

GameObject* GameCursor::CreateBound(void* target, ControlBinding* x, ControlBinding* y,
                                              const char* image, TextureMapManager* textures,
                                              BackgroundImage* background, void* palette, Palette8* palette8)
{
    GameObject::SetRenderContext(target);
    hotSpotX = 1;
    hotSpotY = 1;
    cursorTexture = NULL;
    backgroundImage = background;
    if (background)
        backgroundRegion = background->AllocRegion(0);
    bindingX = x;
    bindingY = y;
    if (LoadCursorTexture(image, textures, palette, palette8))
        return this;
    Release();
    return NULL;
}

GameObject* GameCursor::Create(void* target, const char* image, TextureMapManager* textures,
                                              BackgroundImage* background, void* palette, Palette8* palette8)
{
    GameObject::SetRenderContext(target);
    bindingX = NULL;
    bindingY = NULL;
    hotSpotX = 1;
    hotSpotY = 1;
    cursorTexture = NULL;
    backgroundImage = background;
    if (background)
        backgroundRegion = background->AllocRegion(0);
    if (LoadCursorTexture(image, textures, palette, palette8))
        return this;
    Release();
    return NULL;
}

GameCursor::~GameCursor()
{
    if (cursorTexture)
        cursorTexture->Release();
    if (backgroundImage)
        backgroundImage->ReleaseRegion(backgroundRegion);
}

int GameCursor::LoadCursorTexture(const char* image, TextureMapManager* textures, void* palette,
                                      Palette8* palette8)
{
    TgaFile* file = LoadFile(image, NULL, (int)g_ResourceManager);
    if (!file)
        return 0;

    int height = file->height;
    int width = file->width;
    if (cursorTexture)
        cursorTexture->Release();
    cursorTexture = new(__FILE__, 128) PCTextureMap(textures, 1);

    if (file->bitsPerPixel == 32) {
        if (!cursorTexture->CreateSurface(file->bits, width, height, width, width, 0x22b8, 0x115c, NULL, 4, NULL,
                                             0, 0, 2, 1, NULL, 0x80, 0xff00ff))
            goto failed;
    } else {
        if (!cursorTexture->CreateSurface(file->bits, width, height, width, width,
                                             file->bitsPerPixel == 16 ? 0x22b : 0x378,
                                             ((PCRenderTarget*)renderContext)->surfacePixelFormat,
                                             (ColorMapper*)palette, 4,
                                             ((PCRenderTarget*)renderContext)->targetDisplay->surfacePalette, 0, 0, 2, 1, NULL,
                                             0x80, 0xff00ff))
            goto failed;
        cursorTexture->ApplyColorKey(0xff00ff);
    }
    FreeFile(file);
    return 1;

failed:
    FreeFile(file);
    return 0;
}

// A branching absolute value.
//! codegen: not the abs intrinsic -> GAMECURSOR.md#renderpost3d
#define UNKNOWN_ABS(x) ((x) < 0 ? -(x) : (x))

// RenderPost3D's drawing state.
static RECT s_destination;
static int s_bottom;
static RECT s_source;
static int s_right;
static POINT s_mouse;

int GameCursor::RenderPost3D()
{
    GameObject::RenderPost3D();

    int outside = 0;
    if (bindingX && bindingY) {
        cursorX = (int)bindingX->currentValue;
        cursorY = (int)bindingY->currentValue;
    } else {
        RECT window;
        RECT client;
        RECT area;
        RECT frame;

        GetCursorPos(&s_mouse);
        GetWindowRect((HWND)g_TrackGame->windowHandle, &window);
        GetClientRect((HWND)g_TrackGame->windowHandle, &client);
        area = client;
        frame.left = 0;
        frame.top = 0;
        frame.right = 10;
        frame.bottom = 10;
        AdjustWindowRectEx(&frame, GetWindowLongA((HWND)g_TrackGame->windowHandle, GWL_STYLE),
                           GetMenu((HWND)g_TrackGame->windowHandle) != NULL,
                           GetWindowLongA((HWND)g_TrackGame->windowHandle, GWL_EXSTYLE));
        client.left = UNKNOWN_ABS(frame.left) + window.left;
        client.right += UNKNOWN_ABS(frame.left);
        client.top = UNKNOWN_ABS(frame.top) + window.top;
        client.bottom += UNKNOWN_ABS(frame.top);
        cursorX = s_mouse.x - client.left;
        cursorY = s_mouse.y - client.top;

        if (g_TrackGame->fullScreen) {
            cursorX = max(0, min(cursorX, client.right));
            cursorY = max(0, min(cursorY, client.bottom));
        } else if (cursorX < 0 || cursorY < 0 || cursorX > area.right || cursorY > area.bottom) {
            cursorY = 0;
            cursorX = 0;
            outside = 1;
        }

        RenderTarget* target = (RenderTarget*)renderContext;
        cursorX = (int)((float)target->targetWidth / area.right * cursorX);
        cursorY = (int)((float)target->targetHeight / area.bottom * cursorY);
        if (outside)
            return 1;
    }

    if (cursorX < 0)
        cursorX = 0;
    if (cursorY < 0)
        cursorY = 0;
    RenderTarget* target = (RenderTarget*)renderContext;
    if (cursorX >= target->targetWidth)
        cursorX = target->targetWidth - 1;
    if (cursorY >= target->targetHeight)
        cursorY = target->targetHeight - 1;

    s_right = (currentFrame ? ((PCTextureMap*)currentFrame)->textureWidth : cursorTexture->textureWidth) + cursorX;
    s_bottom = (currentFrame ? ((PCTextureMap*)currentFrame)->textureHeight : cursorTexture->textureHeight) + cursorY;
    if (s_right >= ((RenderTarget*)renderContext)->targetWidth)
        s_right = ((RenderTarget*)renderContext)->targetWidth;
    if (s_bottom >= ((RenderTarget*)renderContext)->targetHeight)
        s_bottom = ((RenderTarget*)renderContext)->targetHeight;

    s_destination.left = cursorX;
    s_destination.top = cursorY;
    s_destination.right = (int)(s_right * drawScale);
    s_destination.bottom = (int)(s_bottom * drawScale);
    s_source.top = 0;
    s_source.left = 0;
    s_source.right = s_right - cursorX;
    s_source.bottom = s_bottom - cursorY;

    if (backgroundImage) {
        PCTextureMap* frame = currentFrame ? (PCTextureMap*)currentFrame : cursorTexture;
        backgroundImage->DrawImageRect(frame, s_destination.left, s_destination.top, (CameraRect*)&s_source,
                                          (frame->usesColorKey != 0) + 0x10, backgroundRegion, 0, &redrawFrames, NULL);
    } else if (currentFrame) {
        if (((PCRenderTarget*)renderContext)->renderSurface->Blt(&s_destination, ((PCTextureMap*)currentFrame)->systemSurface, &s_source,
                (((PCTextureMap*)currentFrame)->usesColorKey ? DDBLT_KEYSRC : 0) + DDBLT_WAIT, NULL))
            goto failed;
    } else {
        PCTextureMap* image = cursorTexture;
        if (((PCRenderTarget*)renderContext)->renderSurface->Blt(&s_destination, image->systemSurface, &s_source,
                (image->usesColorKey ? DDBLT_KEYSRC : 0) + DDBLT_WAIT, NULL))
            goto failed;
    }
    return 1;
failed:
    return 0;
}

CursorPixelPosition GameCursor::CursorPosition()
{
    POINT point;
    CursorPixelPosition position;

    if (bindingX && bindingY) {
        point.x = (int)bindingX->currentValue;
        point.y = (int)bindingY->currentValue;
    } else {
        GetCursorPos(&point);
    }
    point.x += hotSpotX;
    point.y += hotSpotY;
    position.x = point.x;
    position.y = point.y;
    return position;
}
