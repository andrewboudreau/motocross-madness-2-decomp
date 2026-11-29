#include "../krusty2/visibility/VisibilityClipper.h"
#include "../krusty2/broadphase/Terrain.h"
#include "BikeRaceCore.h"
#include "../krusty2/vehicle/KrustyBikeCore.h"
#include "GUIManagerCore.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "TrackOverlay.h"
#include "../krusty2/math/FloatToIntFistp.h"
#include "D3DIMSoulTree.h"
#include "DebugAlloc.h"
#include "KrustyBikeCamera.h"
#include "Camera.h"
#include "ControlInterface.h"
#include "FollowCamera.h"
#include "KeyboardDevice.h"
#include "KrustyUI.h"
#include "PCRenderTarget.h"
#include "PCTextureMap.h"
#include "TrackGame.h"
#include "EventManager.h"
#include "Track.h"
#include "D3DConstants.h"
#include "InputModifier.h"
#include "RaceMode.h"
#include "NetMessageType.h"
#include "DIKeyCodes.h"

// GDI32 and USER32 imports (0x00550054..0x00550088, 0x005502e8).
extern "C" __declspec(dllimport) void* __stdcall CreateFontA(int height, int width, int escapement,
                                                             int orientation, int weight,
                                                             unsigned long italic,
                                                             unsigned long underline,
                                                             unsigned long strikeOut,
                                                             unsigned long charSet,
                                                             unsigned long outPrecision,
                                                             unsigned long clipPrecision,
                                                             unsigned long quality,
                                                             unsigned long pitchAndFamily,
                                                             const char* face);
extern "C" __declspec(dllimport) int __stdcall DeleteObject(void* object);
// A GDI LOGFONTA (0x3c bytes).
struct LogFont {
    long lfHeight;
    long lfWidth;
    long lfEscapement;
    long lfOrientation;
    long lfWeight;
    unsigned char lfItalic;
    unsigned char lfUnderline;
    unsigned char lfStrikeOut;
    unsigned char lfCharSet;
    unsigned char lfOutPrecision;
    unsigned char lfClipPrecision;
    unsigned char lfQuality;
    unsigned char lfPitchAndFamily;
    char lfFaceName[32];
};
extern "C" __declspec(dllimport) void* __stdcall CreateFontIndirectA(const LogFont* font);
extern "C" __declspec(dllimport) void* __stdcall SelectObject(void* dc, void* object);
extern "C" __declspec(dllimport) unsigned long __stdcall SetBkColor(void* dc, unsigned long color);
extern "C" __declspec(dllimport) int __stdcall SetBkMode(void* dc, int mode);
extern "C" __declspec(dllimport) unsigned long __stdcall SetTextColor(void* dc, unsigned long color);
extern "C" __declspec(dllimport) int __stdcall TextOutA(void* dc, int x, int y, const char* text, int length);
extern "C" __declspec(dllimport) int __stdcall GetTextExtentPoint32A(void* dc, const char* text, int length,
                                                                     Win32Size* size);
extern "C" __declspec(dllimport) int __stdcall DrawTextA(void* dc, const char* text, int length,
                                                         OverlayRect* rect, unsigned int format);
extern "C" __declspec(dllimport) void* __stdcall CreatePen(int style, int width, unsigned long color);

// wingdi.h and winuser.h values (this unit declares its GDI and USER32
// imports itself).
#define FW_NORMAL 400
#define FW_MEDIUM 500
#define FW_BOLD 700
#define DEFAULT_CHARSET 1
#define OUT_DEFAULT_PRECIS 0
#define CLIP_DEFAULT_PRECIS 0
#define PROOF_QUALITY 2
#define VARIABLE_PITCH 2
#define TRANSPARENT 1
#define PS_SOLID 0
#define DT_CENTER 0x00000001
#define DT_VCENTER 0x00000004
#define DT_SINGLELINE 0x00000020
#define DT_NOCLIP 0x00000100
#define DT_END_ELLIPSIS 0x00008000

// 0x0057513c: the radar zoom level, 1..5 (RadarOverlay::OnControlPress
// clamps it; the map scale divides by it).
static int s_radarZoom = 2;

// 0x00575140: the bike's airborne flag from the previous frame. 0x0068a448:
// the speedometer value held while airborne, which decays by 0.5 a frame from
// the take-off speed. The .bss placeholders keep their names: VC6 places .bss
// statics by name, and renaming them moves their offsets (docs/NAMING.md).
static int s_wasAirborne = 1;
static float s_UnknownGlobal68a448;

// 0x0068a440: never set; when set, StatsOverlay shows the end timer.
static int s_UnknownGlobal68a440;

// 0x0068a444: when set, ChatOverlay redraws all of its lines.
int s_UnknownGlobal68a444;

// 0x004dc4c0 (folded with ProjectedShadow's slot 23 and Terrain's slot 22)
int StatsOverlay::OnControlPress(ControlEvent*, InputButtonState*)
{
    return 0;
}

// 0x00518720
InstrumentOverlay::InstrumentOverlay(int flags) : Overlay(flags, 1)
{
    alphaBlended = 1;
    instrumentSource = 0;
}

// 0x00518770: loads the dial texture and places the needle for the
// render target's size (the layout is for 640x480).
InstrumentOverlay* InstrumentOverlay::Setup(RenderTarget* target, TextureMapManager* manager, KrustyBikeCamera* source)
{
    OverlayRect rect;
    char name[260];
    instrumentSource = source;
    strcpy(name, "instr1.tga");
    rect.left = 511;
    rect.right = 639;
    rect.top = 351;
    rect.bottom = 479;
    TextureMap* texture = TerrainLoadTexture(manager, name, 4444, 0, 0, 5, 6, 0, 0x80,
                                                0xff00ff, 1, 1);
    if (!texture) {
        Release();
        return 0;
    }
    texture->CreateTextureSurface(1, 0, 0);
    Attach(target, texture, &rect, 1, 0, 0.00001f, 0, 0, 0, 0, 1555, 0);
    RenderTarget* owner = Target();
    dial.originX = (int)(rect.left * owner->targetWidth / 640.0f);
    dial.originY = (int)(rect.top * owner->targetHeight / 480.0f);
    dial.centerX = (int)((owner->targetWidth / 640.0f) * 64.0f + dial.originX);
    dial.centerY = (int)((owner->targetHeight / 480.0f) * 85.0f + dial.originY);
    dial.length = (owner->targetWidth / 640.0f) * 35.0f;
    dial.value = 0.0f;
    dial.maximum = 100.0f;
    dial.firstSweepValue = 50.0f;
    dial.startAngle = 230.0f;
    dial.degreesPerUnit = 130.0f;
    PlaceNeedle(&dial, dialNeedle);
    return this;
}

// 0x00518940: draws the dial and its needle.
int InstrumentOverlay::Render3D()
{
    if (g_TrackGame->uiInteractionBlocked) {
        Target()->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_DISABLE);
        Target()->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        Target()->SetRenderState(D3DRENDERSTATE_FOGENABLE, 0, 0);
        Target()->SetRenderState(D3DRENDERSTATE_COLORKEYENABLE, 0, 0);
        Target()->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, 0, 0);
    } else {
        Overlay::Render3D();
        Target()->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_DISABLE);
        Target()->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        Target()->SetRenderState(D3DRENDERSTATE_COLORKEYENABLE, 0, 0);
        Target()->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, 0, 0);
        RenderTarget* owner = Target();
        if (owner->currentCamera->viewportClearFrames) {
            dial.originX = (int)(owner->currentCamera->viewport[2] * screenRect.left / 640.0f
                                           + owner->currentCamera->viewport[0]);
            dial.originY = (int)(owner->currentCamera->viewport[3] * screenRect.top / 480.0f
                                           + owner->currentCamera->viewport[1]);
            dial.centerX = (int)((owner->currentCamera->viewport[2] / 640.0f) * 64.0f + dial.originX);
            dial.centerY = (int)((owner->currentCamera->viewport[3] / 480.0f) * 85.0f + dial.originY);
            dial.length = (owner->currentCamera->viewport[2] / 640.0f) * 45.0f;
            dial.value = 0.0f;
            dial.maximum = 100.0f;
            dial.firstSweepValue = 50.0f;
            dial.startAngle = 230.0f;
            dial.degreesPerUnit = 130.0f;
            PlaceNeedle(&dial, dialNeedle);
        }
        KrustyBike* state = instrumentSource->krustyBike;
        if (state->airborne) {
            s_UnknownGlobal68a448 = (!s_wasAirborne ? state->linearSpeed * 0.68182f : s_UnknownGlobal68a448) - 0.5f;
            if (s_UnknownGlobal68a448 < 0.0f)
                s_UnknownGlobal68a448 = 0.0f;
            dial.value = s_UnknownGlobal68a448;
        } else {
            dial.value = state->linearSpeed * 0.68182f;
        }
        s_wasAirborne = instrumentSource->krustyBike->airborne;
        PlaceNeedleTip(&dial, dialNeedle);
        if (!Target()->DrawPrimitive(D3DPT_LINESTRIP, D3DFVF_TLVERTEX, (int)dialNeedle, 2, 0))
            return 0;
    }
    return 1;
}

// 0x00518c00
InstrumentOverlay::~InstrumentOverlay()
{
    if (overlayTexture)
        overlayTexture->Release();
}

// 0x00518c60: the needle from its tip to the dial centre.
void InstrumentOverlay::PlaceNeedle(GaugeNeedle* gauge, TLVertex* vertices)
{
    vertices[0].sz = 0.00001f;
    vertices[0].rhw = 1.0f;
    vertices[0].color = 0xff0000;
    vertices[0].specular = 0;
    vertices[0].tu = 0;
    vertices[0].tv = 0;
    vertices[1].sx = (float)gauge->centerX;
    vertices[1].sy = (float)gauge->centerY;
    vertices[1].sz = 0.00001f;
    vertices[1].rhw = 1.0f;
    vertices[1].color = 0xff0000;
    vertices[1].specular = 0;
    vertices[1].tu = 0;
    vertices[1].tv = 0;
    PlaceNeedleTip(gauge, vertices);
}

// 0x00518cc0: the needle tip for the clamped value.
void InstrumentOverlay::PlaceNeedleTip(GaugeNeedle* gauge, TLVertex* vertex)
{
    if (gauge->value > gauge->maximum)
        gauge->value = gauge->maximum;
    if (gauge->value < 0.0f)
        gauge->value = 0.0f;
    float angle;
    if (gauge->value < gauge->firstSweepValue)
        angle = (360.0f - gauge->startAngle) * (gauge->value / gauge->firstSweepValue) + gauge->startAngle;
    else
        angle = (gauge->value - gauge->firstSweepValue) / gauge->firstSweepValue * gauge->degreesPerUnit;
    angle *= 0.0174532905f;
    vertex->sx = sin(angle) * gauge->length + gauge->centerX;
    vertex->sy = gauge->centerY - (float)cos(angle) * gauge->length;
}

// 0x00518d50
TrackOverlayRect::TrackOverlayRect()
{
    left = 0;
    right = 0;
    top = 0;
    bottom = 0;
}

// 0x00518d60
TrackOverlayRect::TrackOverlayRect(int left, int right, int top, int bottom)
{
    this->left = left;
    this->right = right;
    this->top = top;
    this->bottom = bottom;
}

// The four per-TU vector constants (see src/krusty2/math/Math3D.h). Their
// dynamic initializers sit at 0x0051dba0..0x0051dcdc, mid-way through this
// TU's code, and only this TU's code reads the zero vector.
static const Vector3 s_UnknownVector68a410 = Vector3(0.0f, 0.0f, 0.0f);
static const Vector3 s_UnknownVector68a420 = Vector3(1.0f, 0.0f, 0.0f);
static const Vector3 s_UnknownVector68a430 = Vector3(0.0f, 1.0f, 0.0f);
static const Vector3 s_UnknownVector68a400 = Vector3(0.0f, 0.0f, 1.0f);

// 0x00518d80
NameOverlay::NameOverlay(int flags) : Overlay(flags, 1)
{
    trackedRacer = 0;
    world = 0;
    becameHidden = 0;
    becameVisible = 0;
    fadeElapsed = 0;
    wasHidden = 0;
    drawWidth = 0;
    field_0x170 = 0;
    lastVisible = 1;
    alphaBlended = 1;
    overlayAlpha = 0xff;
    fadeTime = 0.25f;
}

// 0x00518e20
NameOverlay::~NameOverlay()
{
}

// 0x00518e30
NameOverlay* NameOverlay::Create(RenderTarget* target, TextureMap* texture,
                                                const OverlayRect* rect, int scaleRect,
                                                const OverlayRect* source, KrustyBike* racer,
                                                BikeRace* nameWorld, int phase)
{
    if (!Attach(target, texture, rect, scaleRect, source, 0.00001f, 0, 0, 0, 0, 1555, 0)) {
        Release();
        return 0;
    }
    world = nameWorld;
    trackedRacer = racer;
    sourceWidth = source->right - source->left + 1;
    sourceHeight = source->bottom - source->top + 1;
    testPhase = phase % 4;
    frameCounter = 0;
    drawLeftOfAnchor = 0;
    anchorOutsideMap = 1;
    fixedPosition = s_UnknownVector68a410;
    radarAnchor = s_UnknownVector68a410;
    return this;
}

// 0x00518f30 (slot 10): fades the tag in after Render3D sets becameVisible and
// out after it sets becameHidden, over fadeTime seconds of g_TrackGame's frame
// time (the argument is unused). The alpha is rounded with retail's inline-asm
// fistp helper (math/FloatToIntFistp.h; docs/INLINE_ASM_FLOATTOINT.md), which also
// gives the method its ebp frame.
int NameOverlay::Tick(float frameTime)
{
    if (becameVisible) {
        fadeElapsed += g_TrackGame->frameTime;
        if (fadeElapsed >= fadeTime) {
            overlayAlpha = 0xff;
            becameVisible = 0;
        }
    } else if (becameHidden) {
        fadeElapsed -= g_TrackGame->frameTime;
        if (fadeElapsed <= 0.0f) {
            fadeElapsed = 0;
            overlayAlpha = 0;
            becameHidden = 0;
        }
    }
    if (becameVisible || becameHidden)
        FloatToIntFistp(fadeElapsed / fadeTime * 255.0f - 0.5f, &overlayAlpha);
    return 1;
}

// 0x00519000: every fourth frame, tests whether `point` can be seen from the
// camera (no terrain in between).
int NameOverlay::IsPointVisible(const Vector3* point)
{
    Vector3 hit;
    if (frameCounter == testPhase) {
        int hidden = world->raceTerrain->CastSegment(
            reinterpret_cast<const TerrainVec3*>(&((RenderTarget*)renderContext)->currentCamera->eyePosition),
            reinterpret_cast<const TerrainVec3*>(point), reinterpret_cast<TerrainVec3*>(&hit), 0, 0, 0);
        lastVisible = !hidden;
    }
    frameCounter++;
    if (frameCounter > 3)
        frameCounter = 0;
    return lastVisible;
}

// 0x00519080
void NameOverlay::SetFixedPosition(Vector3 point)
{
    fixedPosition = point;
}

// 0x005190a0
void NameOverlay::SetRadarAnchor(Vector3 point, int leftOfAnchor, int outsideMap)
{
    radarAnchor = point;
    drawLeftOfAnchor = leftOfAnchor;
    anchorOutsideMap = outsideMap;
}

// 0x005190e0: draws the tag at a fixed point (no racer), at the racer's
// screen-space anchor (+0x15c), and above the racer's head.
int NameOverlay::Render3D()
{
    if (!trackedRacer) {
        int x = (int)fixedPosition.x;
        int y = (int)fixedPosition.y;
        screenRect = MakeOverlayRect(x, y, drawWidth + x - 1, sourceHeight + y);
        Target()->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTFG_POINT);
        Target()->SetTextureStageState(0, D3DTSS_MINFILTER, D3DTFN_POINT);
        Overlay::Render3D();
        return 1;
    }
    if (trackedRacer->outOfRace)
        return 1;
    if (!trackedRacer->isEnabled)
        return 1;
    if ((radarAnchor.x != -1.0f || radarAnchor.y != -1.0f) && g_TrackGame->mode.showNameTags) {
        int left;
        int right;
        if (drawLeftOfAnchor) {
            right = (int)radarAnchor.x;
            left = right - drawWidth;
        } else {
            left = (int)radarAnchor.x;
            right = drawWidth + left;
        }
        int top = (int)radarAnchor.y;
        screenRect = MakeOverlayRect(left, top, right, sourceHeight + top);
        Target()->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTFG_POINT);
        Target()->SetTextureStageState(0, D3DTSS_MINFILTER, D3DTFN_POINT);
        int alpha = overlayAlpha;
        overlayAlpha = anchorOutsideMap ? 0xb4 : 0xff;
        Overlay::Render3D();
        overlayAlpha = alpha;
    }
    Vector3 head;
    trackedRacer->riderCharacter->modelNode->FindByName("Head")->GetPositionIn(0, reinterpret_cast<Vec3*>(&head));
    head.y += 1.62f;
    int hidden = !IsPointVisible(&head);
    if (hidden) {
        if (!wasHidden) {
            becameHidden = 1;
            becameVisible = 0;
        }
    } else if (wasHidden) {
        becameVisible = 1;
        becameHidden = 0;
    }
    wasHidden = hidden;
    if (overlayAlpha) {
        Camera* camera = Target()->currentCamera;
        Vector3 screen;
        unsigned int outCode;
        if (g_visibilityClipper->ProjectPoint(
                camera,
                reinterpret_cast<const VisibilityMatrix*>(camera->screenMatrix),
                reinterpret_cast<const VisibilityBoxVec*>(&head),
                reinterpret_cast<VisibilityBoxVec*>(&screen),
                &outCode)) {
            int x = (int)screen.x;
            int y = (int)screen.y;
            screenRect = MakeOverlayRect(x, y, drawWidth + x, sourceHeight + y);
            Target()->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTFG_POINT);
            Target()->SetTextureStageState(0, D3DTSS_MINFILTER, D3DTFN_POINT);
            Overlay::Render3D();
        }
    }
    return 1;
}

// 0x00519370
StatsOverlay::StatsOverlay(int flags) : Overlay(flags, 1)
{
    largeFont = 0;
    smallFont = 0;
    instrumentSource = 0;
    statsSource = 0;
    timeSinceRedraw = 0;
    overlayTexture = 0;
    backingTexture = 0;
    memset(rowText, 0, sizeof(rowText));
    memset(drawnRowText, 0, sizeof(drawnRowText));
    rowExtent.cy = 0;
    rowExtent.cx = 0;
}

// 0x00519420
StatsOverlay::~StatsOverlay()
{
    if (largeFont)
        DeleteObject(largeFont);
    if (smallFont)
        DeleteObject(smallFont);
    if (overlayTexture)
        overlayTexture->Release();
    if (backingTexture)
        backingTexture->Release();
}

// 0x005194b0: loads the panel texture for the event type, attaches the
// overlay with the "arialsm" font and creates the large and small GDI fonts.
// Two source forms give retail's frame: the face-name copy sits in each
// branch (the second lfFaceName address use ranks the LOGFONT below the two
// rectangles, docs/VC6_FRAME_LAYOUT.md fact 2), and lfItalic and lfHeight are
// written last, as retail stores them. The source rectangle is written
// top/bottom first.
StatsOverlay* StatsOverlay::LoadPanel(RenderTarget* target, TextureMapManager* manager,
                                      KrustyBikeCamera* camera,
                                                  OverlayRect screen)
{
    const char* font;
    LogFont logFont;
    OverlayRect rect;
    OverlayRect source;
    char name[260];
    char path[260];
    instrumentSource = camera;
    rect.left = 0;
    rect.top = 0;
    rect.right = 128;
    rect.bottom = 128;
    switch (g_TrackGame->mode.raceSettings.eventType) {
    case kEventStunt:
        strcpy(name, "BajaScore.tga");
        break;
    case kEventBaja:
        strcpy(name, "BajaScore.tga");
        break;
    case kEventNationals:
        strcpy(name, "BajaScore.tga");
        break;
    case kEventSupercross:
        strcpy(name, "BajaScore.tga");
        break;
    case kEventTag:
        strcpy(name, "BajaScore.tga");
        break;
    case kEventEnduro:
        strcpy(name, "BajaScore.tga");
        break;
    default:
        Release();
        return 0;
    }
    backingTexture = TerrainLoadTexture(manager, name, 4444, 0, 8, 5, 6, 0, 0x10, 0xff00ff, 1, 1);
    if (!backingTexture) {
        Release();
        return 0;
    }
    overlayTexture = backingTexture->Clone();
    if (overlayTexture->mapFormat == 4444)
        overlayTexture->SetBlendModes(D3DBLEND_SRCALPHA, D3DBLEND_INVSRCALPHA);
    overlayTexture->CreateTextureSurface(1, 0, 0);
    source.top = 0;
    source.bottom = 128;
    source.left = 0;
    source.right = 128;
    font = "arialsm";
    sprintf(path, "%s\\%s", "Res", "Fonts.res");
    Attach(target, overlayTexture, &rect, 0, &source, 0.00001f, 1, path, &font, 1, 4444, 0);
    logFont.lfWidth = 0;
    logFont.lfEscapement = 0;
    logFont.lfOrientation = 0;
    logFont.lfUnderline = 0;
    logFont.lfStrikeOut = 0;
    logFont.lfCharSet = DEFAULT_CHARSET;
    logFont.lfOutPrecision = OUT_DEFAULT_PRECIS;
    logFont.lfClipPrecision = CLIP_DEFAULT_PRECIS;
    logFont.lfQuality = PROOF_QUALITY;
    logFont.lfPitchAndFamily = VARIABLE_PITCH;
    logFont.lfItalic = 0;
    logFont.lfHeight = 16;
    KrustyUIGuiManager* gui = g_TrackGame->ui->gui;
    const char* face = gui ? gui->toolTipFontFace : "";
    if (*face != '\0') {
        logFont.lfWeight = gui->toolTipBold ? FW_BOLD : FW_MEDIUM;
        strcpy(logFont.lfFaceName, face);
    } else {
        logFont.lfWeight = FW_NORMAL;
        strcpy(logFont.lfFaceName, "Small Fonts");
    }
    largeFont = CreateFontIndirectA(&logFont);
    logFont.lfHeight = 12;
    smallFont = CreateFontIndirectA(&logFont);
    rowRects[0] = TrackOverlayRect(14, 128, 20, 30);
    rowRects[1] = TrackOverlayRect(14, 128, 36, 46);
    rowRects[2] = TrackOverlayRect(14, 128, 53, 63);
    rowRects[3] = TrackOverlayRect(14, 128, 69, 79);
    rowRects[4] = TrackOverlayRect(14, 128, 87, 97);
    rowRects[5] = TrackOverlayRect(14, 100, 105, 115);
    rowRects[6] = TrackOverlayRect(5, 86, 34, 49);
    return this;
}

// 0x00519880
int StatsOverlay::SetStatsSource(BikeRace* source)
{
    statsSource = source;
    return 1;
}

// 0x005198a0: redraws the panel for the view mode; 0 when that failed.
int StatsOverlay::Redraw()
{
    switch (g_TrackGame->mode.raceSettings.eventType) {
    case kEventStunt:
        if (!DrawStandings())
            goto fail;
        break;
    case kEventBaja:
    case kEventEnduro:
        if (!DrawRacePanel())
            goto fail;
        break;
    case kEventNationals:
    case kEventSupercross:
        if (!DrawViewModePanel())
            goto fail;
        break;
    case kEventTag:
        if (!DrawTagStandings())
            goto fail;
        break;
    }
    return 1;
fail:
    return 0;
}

// 0x00519900
int StatsOverlay::Tick(float frameTime)
{
    Overlay::Tick(g_TrackGame->frameTime);
    timeSinceRedraw += g_TrackGame->frameTime;
    return 1;
}

// 0x00519940
int StatsOverlay::RenderPre3D()
{
    if (timeSinceRedraw >= 1.0f) {
        if (g_TrackGame->mode.showRaceStatistics)
            Redraw();
        timeSinceRedraw = 0;
    }
    return 1;
}

// 0x00519980
int StatsOverlay::Render3D()
{
    if (g_TrackGame->mode.showRaceStatistics) {
        Target()->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTFG_POINT);
        Target()->SetTextureStageState(0, D3DTSS_MINFILTER, D3DTFN_POINT);
        Overlay::Render3D();
        switch (g_TrackGame->mode.raceSettings.eventType) {
        case kEventStunt:
            DrawTimeLeft();
            break;
        case kEventNationals:
        case kEventSupercross:
            DrawLapTime();
            break;
        }
    }
    return 1;
}

// 0x005199f0
int CompareScoresDescending(const void* a, const void* b)
{
    const float* left = (const float*)a;
    const float* right = (const float*)b;
    if (*left > *right)
        return -1;
    if (*left == *right)
        return 0;
    return 1;
}

// 0x00519a20. Not exact (605 of 1002 bytes, 1004 compiled: retail keeps `this` in edi
// and the view in ebp, here swapped, with the row index in edx;
// docs/TRACKOVERLAY.md forms tried)
// The standings, best score first: the time left (as a label), then a row
// per racer that is shown, ending with the player's own row. Draws only
// when a row changed.
int StatsOverlay::DrawStandings()
{
    RacerScoreRank scores[11];
    char time[0x80];
    char label[0x80];
    int iterator;
    int own;
    void* dc;
    void* font;
    int i;
    int count = 0;
    BikeRace* view = g_TrackGame->quarryEvent->raceView;
    if (g_TrackGame->mode.raceSettings.raceMode != kRaceModePractice && g_TrackGame->mode.raceSettings.raceMode != kRaceModeGhostRace) {
        g_TrackGame->LoadResourceString(0x943, label, 0x80);
        TrackGameViewOwner* owner = g_TrackGame->quarryEvent;
        float limit = g_TrackGame->mode.raceSettings.timeLimitMinutes * 60.0f;
        FormatMinutesSeconds(time, limit - (owner->elapsedMinutes * 60.0f + owner->elapsedSeconds));
        sprintf(rowText[0], "%s", label);
    }
    iterator = 0;
    KrustyBike* racer;
    while ((racer = view->NextBike(&iterator)) != 0) {
        if (racer->isEnabled) {
            scores[count].value = racer->score;
            scores[count].racer = racer;
            count++;
        }
    }
    qsort(scores, count, sizeof(RacerScoreRank), CompareScoresDescending);
    for (i = 0; i < count; i++) {
        if (scores[i].racer == view->localRacer) {
            own = i;
            break;
        }
    }
    int first = 1;
    if (g_TrackGame->mode.raceSettings.raceMode != kRaceModePractice && g_TrackGame->mode.raceSettings.raceMode != kRaceModeGhostRace)
        count++;
    else
        first = 0;
    if (count >= 6)
        count = 6;
    int row;
    int shown = 0;
    for (row = first; row < count - 1; row++) {
        sprintf(rowText[row], "%d) %s : %.0f", shown + 1, scores[shown].racer->riderName,
                scores[shown].racer->score);
        shown++;
    }
    if (own >= shown)
        sprintf(rowText[row], "%d) %s : %.0f", own + 1, scores[own].racer->riderName,
                scores[own].racer->score);
    else
        sprintf(rowText[row], "%d) %s : %.0f", shown + 1, scores[shown].racer->riderName,
                scores[shown].racer->score);
    for (i = 0; i <= row; i++) {
        if (strcmp(rowText[i], drawnRowText[i]) != 0)
            break;
    }
    if (row < i)
        return 1;
    RestoreRect(&sourceRect);
    PCTextureMap* texture = (PCTextureMap*)sharedTexture;
    if (texture->systemSurface->GetDC(&dc) != 0)
        goto fail;
    SetBkColor(dc, 1);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, 0xffffff);
    font = SelectObject(dc, largeFont);
    for (i = 0; i <= row; i++) {
        if (i == 0)
            GetTextExtentPoint32A(dc, rowText[0], strlen(rowText[0]), &rowExtent);
        DrawTextA(dc, rowText[i], strlen(rowText[i]), &rowRects[i], DT_SINGLELINE | DT_NOCLIP);
        strcpy(drawnRowText[i], rowText[i]);
    }
    SelectObject(dc, font);
    if (texture->systemSurface->ReleaseDC(dc) != 0) {
fail:
        return 0;
    }
    TintRows(0, 0x80, 0xffff);
    overlayTexture->Upload(0, -1);
    return 1;
}

// 0x00519e10: the time left, in the first text row.
void StatsOverlay::DrawTimeLeft()
{
    char text[0x80];
    OverlayRect rect;
    int count;
    TrackGame* game = g_TrackGame;
    if (game->mode.raceSettings.raceMode != kRaceModePractice && game->mode.raceSettings.raceMode != kRaceModeGhostRace) {
        TrackGameViewOwner* owner = game->quarryEvent;
        float limit = game->mode.raceSettings.timeLimitMinutes * 60.0f;
        FormatMinutesSeconds(text, limit - (owner->elapsedMinutes * 60.0f + owner->elapsedSeconds));
        rect = rowRects[0];
        rect.left += rowExtent.cx + 4;
        sprintf(rowText[0], "%s", text);
        textService->SelectFont("arialsm");
        void* laidOut = textService->LayoutText(&rect, rowText[0], 0xffffff, &count);
        textService->DrawVertices(Target(), laidOut, count);
    }
}

// 0x00519ef0: the race panel of the other view modes; in mode 4 the lap
// times come from the view's own racer.
int StatsOverlay::DrawViewModePanel()
{
    void* dc;
    int i;
    int iterator;
    void* font;
    char label[0x80];
    char time[0x80];
    g_TrackGame->LoadResourceString(0x835, label, 0x80);
    int finished = 0;
    iterator = 0;
    KrustyBike* racer;
    while ((racer = statsSource->NextBike(&iterator)) != 0) {
        if (racer->outOfRace)
            finished++;
    }
    int total;
    if (g_TrackGame->playerCount == 1) {
        if (g_TrackGame->mode.raceSettings.raceMode == kRaceModeGhostRace)
            total = 1;
        else
            total = g_TrackGame->mode.raceSettings.aiRacerCount + 1;
    } else {
        total = g_TrackGame->mode.raceSettings.multiplayerAiRacerCount + g_TrackGame->playerCount;
    }
    sprintf(rowText[0], "%s %d / %d", label, instrumentSource->krustyBike->finishPosition, total - finished);
    g_TrackGame->LoadResourceString(0x836, label, 0x80);
    int lap = (unsigned short)instrumentSource->krustyBike->lapCount + 1;  // retail zero-extends it
    if (g_TrackGame->mode.raceSettings.raceMode != kRaceModePractice && g_TrackGame->mode.raceSettings.raceMode != kRaceModeGhostRace) {
        if (lap > g_TrackGame->mode.raceSettings.lapCount)
            lap = g_TrackGame->mode.raceSettings.lapCount;
    }
    if (g_TrackGame->mode.raceSettings.raceMode != kRaceModePractice && g_TrackGame->mode.raceSettings.raceMode != kRaceModeGhostRace)
        sprintf(rowText[1], "%s %d / %d", label, lap, g_TrackGame->mode.raceSettings.lapCount);
    else
        sprintf(rowText[1], "%s %d", label, lap);
    if (s_UnknownGlobal68a440) {
        FormatLapTime(time, g_TrackGame->eventManager->endTimer);
        sprintf(rowText[2], "%s %s %d", "End Timer", time, instrumentSource->krustyBike->hasFinished);
    } else {
        g_TrackGame->LoadResourceString(0x837, label, 0x80);
        if (g_TrackGame->mode.raceSettings.raceMode == kRaceModeGhostRace && instrumentSource->krustyBike->isGhost)
            FormatLapTime(time, statsSource->localRacer->fastestLap);
        else
            FormatLapTime(time, instrumentSource->krustyBike->lastLapTime);
        sprintf(rowText[2], "%s %s", label, time);
    }
    g_TrackGame->LoadResourceString(0x838, label, 0x80);
    if (g_TrackGame->mode.raceSettings.raceMode == kRaceModeGhostRace)
        FormatLapTime(time, statsSource->localRacer->fastestLap);
    else
        FormatLapTime(time, instrumentSource->krustyBike->fastestLap);
    sprintf(rowText[3], "%s %s", label, time);
    g_TrackGame->LoadResourceString(0x839, label, 0x80);
    FormatLapTime(time, instrumentSource->krustyBike->timeBehindLeader);
    sprintf(rowText[4], "%s %s", label, time);
    g_TrackGame->LoadResourceString(0x13b8, label, 0x80);
    if (g_TrackGame->playingReplay)
        FormatLapTime(time, statsSource->replayTime);
    else
        FormatLapTime(time, instrumentSource->krustyBike->totalRunningTime);
    sprintf(rowText[5], "%s:", label);
    for (i = 0; i <= 5; i++) {
        if (strcmp(rowText[i], drawnRowText[i]) != 0)
            goto draw;
    }
    return 1;
draw:
    RestoreRect(&sourceRect);
    PCTextureMap* texture = (PCTextureMap*)sharedTexture;
    if (texture->systemSurface->GetDC(&dc) != 0)
        goto fail;
    SetBkColor(dc, 1);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, 0xffffff);
    font = SelectObject(dc, largeFont);
    for (i = 0; i <= 5; i++) {
        if (i == 5)
            GetTextExtentPoint32A(dc, rowText[5], strlen(rowText[5]), &rowExtent);
        if (i >= 2)
            SelectObject(dc, smallFont);
        DrawTextA(dc, rowText[i], strlen(rowText[i]), &rowRects[i], DT_SINGLELINE | DT_NOCLIP);
        strcpy(drawnRowText[i], rowText[i]);
    }
    SelectObject(dc, font);
    if (texture->systemSurface->ReleaseDC(dc) != 0) {
fail:
        return 0;
    }
    TintRows(0, 0x80, 0xffff);
    overlayTexture->Upload(0, -1);
    return 1;
}

// 0x0051a480: the lap time, in the sixth text row.
void StatsOverlay::DrawLapTime()
{
    char text[0x80];
    OverlayRect rect;
    int count;
    if (g_TrackGame->playingReplay)
        FormatLapTime(text, statsSource->replayTime);
    else
        FormatLapTime(text, instrumentSource->krustyBike->totalRunningTime);
    rect = rowRects[5];
    rect.left += rowExtent.cx + 4;
    sprintf(rowText[5], "%s", text);
    textService->SelectFont("arialsm");
    void* laidOut = textService->LayoutText(&rect, rowText[5], 0xffffff, &count);
    textService->DrawVertices(Target(), laidOut, count);
}

// 0x0051a560: the race panel: position, lap, lap times and gate.
int StatsOverlay::DrawRacePanel()
{
    void* dc;
    int i;
    int iterator;
    void* font;
    char label[0x80];
    char time[0x80];
    int finished = 0;
    iterator = 0;
    KrustyBike* racer;
    while ((racer = statsSource->NextBike(&iterator)) != 0) {
        if (racer->outOfRace)
            finished++;
    }
    g_TrackGame->LoadResourceString(0x835, label, 0x80);
    int total;
    if (g_TrackGame->playerCount == 1) {
        if (g_TrackGame->mode.raceSettings.raceMode == kRaceModeGhostRace)
            total = 1;
        else
            total = g_TrackGame->mode.raceSettings.aiRacerCount + 1;
    } else {
        total = g_TrackGame->mode.raceSettings.multiplayerAiRacerCount + g_TrackGame->playerCount;
    }
    sprintf(rowText[0], "%s %d / %d", label, instrumentSource->krustyBike->finishPosition, total - finished);
    g_TrackGame->LoadResourceString(0x836, label, 0x80);
    int lap = (unsigned short)instrumentSource->krustyBike->lapCount + 1;  // retail zero-extends it
    if (g_TrackGame->mode.raceSettings.raceMode != kRaceModePractice && g_TrackGame->mode.raceSettings.raceMode != kRaceModeGhostRace) {
        if (lap > g_TrackGame->mode.raceSettings.lapCount)
            lap = g_TrackGame->mode.raceSettings.lapCount;
    }
    if (g_TrackGame->mode.raceSettings.raceMode != kRaceModePractice && g_TrackGame->mode.raceSettings.raceMode != kRaceModeGhostRace)
        sprintf(rowText[1], "%s %d / %d", label, lap, g_TrackGame->mode.raceSettings.lapCount);
    else
        sprintf(rowText[1], "%s %d", label, lap);
    if (s_UnknownGlobal68a440) {
        FormatLapTime(time, g_TrackGame->eventManager->endTimer);
        sprintf(rowText[2], "%s %s %d", "End Timer", time, instrumentSource->krustyBike->hasFinished);
    } else {
        g_TrackGame->LoadResourceString(0x837, label, 0x80);
        FormatLapTime(time, instrumentSource->krustyBike->lastLapTime);
        sprintf(rowText[2], "%s %s", label, time);
    }
    g_TrackGame->LoadResourceString(0x838, label, 0x80);
    FormatLapTime(time, instrumentSource->krustyBike->fastestLap);
    sprintf(rowText[3], "%s %s", label, time);
    g_TrackGame->LoadResourceString(0x839, label, 0x80);
    FormatLapTime(time, instrumentSource->krustyBike->timeBehindLeader);
    sprintf(rowText[4], "%s %s", label, time);
    g_TrackGame->LoadResourceString(0x13ad, label, 0x80);
    sprintf(rowText[5], "%s %d / %d", label, instrumentSource->krustyBike->lapGate + 1,
            g_TrackGame->bajaEnduroEvent->gateCount);
    for (i = 0; i <= 5; i++) {
        if (strcmp(rowText[i], drawnRowText[i]) != 0)
            goto draw;
    }
    return 1;
draw:
    RestoreRect(&sourceRect);
    PCTextureMap* texture = (PCTextureMap*)sharedTexture;
    if (texture->systemSurface->GetDC(&dc) != 0)
        goto fail;
    SetBkColor(dc, 1);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, 0xffffff);
    font = SelectObject(dc, largeFont);
    for (i = 0; i <= 5; i++) {
        if (i >= 2)
            SelectObject(dc, smallFont);
        DrawTextA(dc, rowText[i], strlen(rowText[i]), &rowRects[i], DT_SINGLELINE | DT_NOCLIP);
        strcpy(drawnRowText[i], rowText[i]);
    }
    SelectObject(dc, font);
    if (texture->systemSurface->ReleaseDC(dc) != 0) {
fail:
        return 0;
    }
    TintRows(0, 0x80, 0xffff);
    overlayTexture->Upload(0, -1);
    return 1;
}

// 0x0051aa40: the tag standings (view mode 4): the time left, the racers
// by score with the player's own row last, and in row 5 who holds the tag.
int StatsOverlay::DrawTagStandings()
{
    RacerScoreRank scores[11];
    char tag[0x40];
    char time[0x80];
    char label[0x80];
    void* dc;
    void* font;
    int i;
    int count = 0;
    if (g_TrackGame->mode.raceSettings.raceMode != kRaceModePractice) {
        g_TrackGame->LoadResourceString(0x943, label, 0x80);
        TrackGameViewOwner* owner = g_TrackGame->tagEvent;
        float limit = g_TrackGame->mode.raceSettings.timeLimitMinutes * 60.0f;
        FormatMinutesSeconds(time, limit - (owner->elapsedMinutes * 60.0f + owner->elapsedSeconds));
        sprintf(rowText[0], "%s %s", label, time);
    }
    if (g_TrackGame->mode.raceSettings.stuntMode) {
        int iterator;
        int own;
        BikeRace* view = g_TrackGame->tagEvent->raceView;
        iterator = 0;
        KrustyBike* racer;
        while ((racer = view->NextBike(&iterator)) != 0) {
            scores[count].value = racer->score;
            scores[count].racer = racer;
            count++;
        }
        qsort(scores, count, sizeof(RacerScoreRank), CompareScoresDescending);
        for (i = 0; i < count; i++) {
            if (scores[i].racer == view->localRacer) {
                own = i;
                break;
            }
        }
        int first = 1;
        if (g_TrackGame->mode.raceSettings.raceMode == kRaceModePractice)
            first = 0;
        else
            count++;
        if (count >= 5)
            count = 5;
        int row;
        int shown = 0;
        for (row = first; row < count - 1; row++) {
            sprintf(rowText[row], "%d) %s : %.0f", shown + 1, scores[shown].racer->riderName,
                    scores[shown].racer->score);
            shown++;
        }
        if (own >= shown)
            sprintf(rowText[row], "%d) %s : %.0f", own + 1, scores[own].racer->riderName,
                    scores[own].racer->score);
        else
            sprintf(rowText[row], "%d) %s : %.0f", shown + 1, scores[shown].racer->riderName,
                    scores[shown].racer->score);
    }
    if (g_TrackGame->tagEvent->followedRacer) {
        g_TrackGame->LoadResourceString(0x14b8, tag, 0x40);
        sprintf(rowText[5], "  %s %s", g_TrackGame->tagEvent->followedRacer->riderName, tag);
    } else if (g_TrackGame->tagEvent->ball) {
        g_TrackGame->LoadResourceString(0x14b7, tag, 0x40);
        sprintf(rowText[5], "  %s", tag);
    }
    for (i = 0; i <= 5; i++) {
        if (strcmp(rowText[i], drawnRowText[i]) != 0)
            goto draw;
    }
    return 1;
draw:
    RestoreRect(&sourceRect);
    PCTextureMap* texture = (PCTextureMap*)sharedTexture;
    if (texture->systemSurface->GetDC(&dc) != 0)
        goto fail;
    SetBkColor(dc, 1);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, 0xffffff);
    font = SelectObject(dc, largeFont);
    for (i = 0; i < 6; i++) {
        DrawTextA(dc, rowText[i], strlen(rowText[i]), &rowRects[i], DT_SINGLELINE | DT_NOCLIP);
        strcpy(drawnRowText[i], rowText[i]);
    }
    SelectObject(dc, font);
    if (texture->systemSurface->ReleaseDC(dc) != 0) {
fail:
        return 0;
    }
    TintRows(0, 0x80, 0xffff);
    overlayTexture->Upload(0, -1);
    return 1;
}

// 0x0051ae80
DropTextOverlay::DropTextOverlay(int flags) : GameObject(flags)
{
    textFont = 0;
    visible = 0;
    dropSeconds = 0;
    textX = 0;
    textYOffset = 0;
    textY = 0;
    elapsedTime = 1.0f;
}

// 0x0051aee0
DropTextOverlay::~DropTextOverlay()
{
    if (textFont)
        DeleteObject(textFont);
}

// 0x0051af00 (ret 0x18): GameObject slot 8 (SetRenderContext, 0x004692f0) on `value`; keeps
// dropSeconds (+0x38); places the text given on a 640x480 screen (textX +0x3c, textYOffset
// +0x40, textY +0x44); copies the text (+0x48); creates the 28-high font (the localized
// tooltip face with its bold and italic flags, else bold italic "Arial").  `textures` is not
// read.  Returns this, or 0 after slot 2 (Release) when the font fails.
// Exact (361/361).
//
// Checked against the retail disassembly: the call, every field offset, both scale constants
// (1/640 at 0x005550c4, 1/480 at 0x00555a94) and the product order (target size * scale * x),
// the LOGFONT bytes, the face and weight choice (700 or 500 from gui+0x3d4, italic from
// gui+0x3d8, "" at 0x00577738 without a gui) and the failure path.  Retail rounds both
// coordinates with its inline-asm fistp helper (0x0051af3e, 0x0051af64; math/FloatToIntFistp.h,
// docs/INLINE_ASM_FLOATTOINT.md): floor of the value apart from exact ties, under the current
// rounding mode.  The helper also gives the function its ebp frame.  Differentially tested
// with tools/emu_cases/drop_text_setup.py.
//
// Shape: reading g_TrackGame->ui->gui at each use follows retail, which reloads it for the
// italic flag, and so does reading renderContext at each conversion (retail reloads it after
// the first asm block).  Inferred from the bytes, both as in StatsOverlay::LoadPanel and the
// chat overlay fonts: the LOGFONT fields are cleared in their order there (width .. pitch,
// then italic and height last), which gives retail's dl for the two byte 1s and their
// stores inside the caption copy; and the face name is copied in each branch, which forms
// the lfFaceName address in both arms before VC6 merges the two copies (one copy after the
// if/else forms it once: 256/361 with the field order alone, 335/361 with the two copies alone).
DropTextOverlay* DropTextOverlay::Setup(void* value, TextureMapManager* textures, float dropSeconds,
                                        int x, int y, const char* text)
{
    LogFont logFont;
    GameObject::SetRenderContext(value);
    this->dropSeconds = dropSeconds;
    // The parentheses are redundant in C but stop VC6 from reassociating the
    // product as size * x * scale, which rounds differently under 24-bit
    // precision (tools/emu_cases/drop_text_setup.py).
    FloatToIntFistp((((PCRenderTarget*)renderContext)->targetWidth * (1.0f / 640.0f)) * x - 0.5f, &textX);
    FloatToIntFistp((((PCRenderTarget*)renderContext)->targetHeight * (1.0f / 480.0f)) * y - 0.5f, &textYOffset);
    textY = textYOffset;
    strcpy(caption, text);
    logFont.lfWidth = 0;
    logFont.lfEscapement = 0;
    logFont.lfOrientation = 0;
    logFont.lfUnderline = 0;
    logFont.lfStrikeOut = 0;
    logFont.lfCharSet = DEFAULT_CHARSET;
    logFont.lfOutPrecision = OUT_DEFAULT_PRECIS;
    logFont.lfClipPrecision = CLIP_DEFAULT_PRECIS;
    logFont.lfQuality = PROOF_QUALITY;
    logFont.lfPitchAndFamily = VARIABLE_PITCH;
    logFont.lfItalic = 1;
    logFont.lfHeight = 28;
    const char* face = g_TrackGame->ui->gui ? g_TrackGame->ui->gui->toolTipFontFace : "";
    if (*face != '\0') {
        logFont.lfWeight = g_TrackGame->ui->gui->toolTipBold ? FW_BOLD : FW_MEDIUM;
        logFont.lfItalic = (unsigned char)g_TrackGame->ui->gui->toolTipItalic;
        strcpy(logFont.lfFaceName, face);
    } else {
        logFont.lfWeight = FW_BOLD;
        strcpy(logFont.lfFaceName, "Arial");
    }
    textFont = CreateFontIndirectA(&logFont);
    if (!textFont) {
        Release();
        return 0;
    }
    return this;
}

// 0x0051b070 (slot 10, ret 4): runs the base update with the game's frame time (TrackGame
// +0x2f0, not the argument), then while shown drops the text by elapsedTime / dropSeconds
// screen heights and hides it once it passes the bottom.  Exact (123/123).
//
// Retail rounds the drop with its inline-asm fistp helper applied to (value - 0.5)
// (0x0051b0c3; math/FloatToIntFistp.h, docs/INLINE_ASM_FLOATTOINT.md): floor(value) except
// that exact integers round to the even neighbour, under the current rounding mode.
// dropSeconds near zero can push the drop outside int (or to an infinity or NaN at zero),
// where the 32-bit store gives 0x80000000.  The helper also gives Tick its ebp frame.
// Differentially tested with tools/emu_cases/drop_text_tick.py.
int DropTextOverlay::Tick(float frameTime)
{
    GameObject::Tick(g_TrackGame->frameTime);
    if (visible) {
        elapsedTime += g_TrackGame->frameTime;
        int drop;
        FloatToIntFistp(elapsedTime / this->dropSeconds
                        * ((PCRenderTarget*)renderContext)->targetHeight - 0.5f, &drop);
        int y = textYOffset + drop;
        if (y > ((PCRenderTarget*)renderContext)->targetHeight)
            visible = 0;
        textY = y;
    }
    return 1;
}

// 0x0051b0f0: draws the text twice through the surface's device context,
// black one pixel down and right, then green on top.
int DropTextOverlay::RenderPost3D()
{
    if (visible) {
        GameObject::RenderPost3D();
        void* dc;
        if (((PCRenderTarget*)renderContext)->renderSurface->GetDC(&dc) == 0) {
            SetBkColor(dc, 1);
            SetBkMode(dc, TRANSPARENT);
            void* font = SelectObject(dc, textFont);
            SetTextColor(dc, 0);
            TextOutA(dc, textX + 1, textY + 1, caption, strlen(caption));
            SetTextColor(dc, 0xff00);
            TextOutA(dc, textX, textY, caption, strlen(caption));
            SelectObject(dc, font);
            if (((PCRenderTarget*)renderContext)->renderSurface->ReleaseDC(dc) != 0)
                return 0;
        } else {
            return 0;
        }
    }
    return 1;
}

// 0x0051b1f0
void DropTextOverlay::ReshowText()
{
    elapsedTime = 0.0f;
    visible = 1;
}

// 0x0051b200
TextQueueMessage::TextQueueMessage(const char* text, float duration)
{
    strcpy(line, text);
    shownSeconds = 0.0f;
    next = 0;
    showSeconds = duration;
}

// 0x0051b250
TextQueueMessage::TextQueueMessage(const TextQueueMessage& other)
{
    strcpy(line, other.line);
    showSeconds = other.showSeconds;
    shownSeconds = 0.0f;
    next = 0;
}

// 0x0051b2a0
TextQueueOverlay::TextQueueOverlay(int flags) : GameObject(flags)
{
    textFont = 0;
    textRect.left = 0;
    textRect.top = 0;
    textRect.right = 0;
    textRect.bottom = 0;
    queueHead = 0;
    textColor = 0xff00;
}

// 0x0051b300
TextQueueOverlay::~TextQueueOverlay()
{
    if (textFont)
        DeleteObject(textFont);
}

// 0x0051b320
TextQueueOverlay* TextQueueOverlay::Setup(void* target, OverlayRect rect)
{
    GameObject::SetRenderContext(target);
    KrustyUIGuiManager* gui = g_TrackGame->ui->gui;
    const char* face = gui ? gui->toolTipFontFace : "";
    int weight = FW_BOLD;
    int italic = 1;
    if (*face == '\0') {
        face = "Arial";
    } else {
        weight = gui->toolTipBold ? FW_BOLD : FW_MEDIUM;
        italic = gui->toolTipItalic;
    }
    textFont = CreateFontA(17, 0, 0, 0, weight, italic, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                           CLIP_DEFAULT_PRECIS, PROOF_QUALITY, VARIABLE_PITCH, face);
    shadowRect = rect;
    textRect.left = shadowRect.left - 1;
    textRect.right = shadowRect.right - 1;
    textRect.top = shadowRect.top - 1;
    textRect.bottom = shadowRect.bottom - 1;
    return this;
}

// 0x0051b3f0: ages the head line and drops it once its time is up.
int TextQueueOverlay::Tick(float frameTime)
{
    GameObject::Tick(g_TrackGame->frameTime);
    if (queueHead) {
        if (queueHead->shownSeconds > queueHead->showSeconds)
            DropHeadMessage();
        if (queueHead)
            queueHead->shownSeconds += g_TrackGame->frameTime;
    }
    return 1;
}

// 0x0051b450: draws the head line, black in the shadow rectangle, then in
// the text colour one pixel up and left.
int TextQueueOverlay::RenderPost3D()
{
    GameObject::RenderPost3D();
    if (queueHead) {
        void* dc;
        if (((PCRenderTarget*)renderContext)->renderSurface->GetDC(&dc) == 0) {
            SetBkColor(dc, 1);
            SetBkMode(dc, TRANSPARENT);
            void* font = SelectObject(dc, textFont);
            SetTextColor(dc, 0);
            DrawTextA(dc, queueHead->line, strlen(queueHead->line), &shadowRect, DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
            SetTextColor(dc, textColor);
            DrawTextA(dc, queueHead->line, strlen(queueHead->line), &textRect, DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
            SelectObject(dc, font);
            if (((PCRenderTarget*)renderContext)->renderSurface->ReleaseDC(dc) != 0)
                return 0;
        } else {
            return 0;
        }
    }
    return 1;
}

// 0x0051b540: replaces the head line with a copy of `message`.
void TextQueueOverlay::ReplaceHeadMessage(TextQueueMessage* message)
{
    if (!queueHead) {
        queueHead = new(__FILE__, 1451) TextQueueMessage(*message);
        return;
    }
    TextQueueMessage* copy = new(__FILE__, 1453) TextQueueMessage(*message);
    copy->next = queueHead->next;
    delete queueHead;
    queueHead = copy;
}

// 0x0051b5e0: appends a copy of `message`.
void TextQueueOverlay::AppendMessage(TextQueueMessage* message)
{
    if (!queueHead) {
        queueHead = new(__FILE__, 1469) TextQueueMessage(*message);
        return;
    }
    TextQueueMessage* last;
    TextQueueMessage* entry = queueHead;
    while (entry) {
        last = entry;
        entry = entry->next;
    }
    last->next = new(__FILE__, 1476) TextQueueMessage(*message);
}

// 0x0051b670
void TextQueueOverlay::DropHeadMessage()
{
    TextQueueMessage* head = queueHead;
    if (head) {
        queueHead = head->next;
        delete head;
    }
}

// 0x0051b690
RadarOverlay::RadarOverlay(int flags) : Overlay(flags, 1)
{
    radarCamera = 0;
    radarView = 0;
    frameTimeSum = 0.0f;
    overlayTexture = 0;
    backingTexture = 0;
    racerCount = 0;
    for (int i = 0; i < 11; i++)
        racers[i] = 0;
    followedIndex = 0;
    showFrameRate = 0;
    readoutCount = 1;
    cueIndex = 0;
    cueShown = 0;
    largeMap = 0;
    mapOrigin = s_UnknownVector68a410;
    lineStart.sz = 0.00001f;
    lineStart.rhw = 1.0f;
    lineStart.color = 0xedea5e;
    lineStart.specular = 0;
    lineStart.tu = 0.0f;
    lineStart.tv = 0.0f;
    lineEnd = lineStart;
    mapAngle = 0.0f;
    heldMapAngle = 0.0f;
    mapAngleCos = 0.0f;
    mapAngleSin = 0.0f;
    mapScale = 0.0f;
    mapRadius = 0.0f;
    mapCenterX = 0;
    mapCenterY = 0;
    frameCount = 0.0f;
    averageFrameTime = 0.0f;
    frameRateSum = 0.0f;
}

// 0x0051b7d0
RadarOverlay::~RadarOverlay()
{
    if (overlayTexture)
        overlayTexture->Release();
    if (backingTexture)
        backingTexture->Release();
}

// 0x0051b840
RadarOverlay* RadarOverlay::LoadMap(RenderTarget* target, TextureMapManager* manager,
                                                  KrustyBikeCamera* camera, OverlayRect screen)
{
    const char* font;
    OverlayRect source;
    char name[260];
    char path[260];
    largeMap = screen.right > 800;
    if (largeMap) {
        mapRect.left = screen.right - 257;
        mapRect.top = screen.top;
        mapRect.right = screen.right - 1;
        mapRect.bottom = screen.top + 256;
        strcpy(name, "radar256.tga");
        mapRadius = 118.0f;
        mapScale = mapRadius / 180.0f / s_radarZoom;
        mapCenterX = mapRect.left + 126;
        mapCenterY = mapRect.top + 129;
        frameRateRect.left = mapRect.left + 200;
        frameRateRect.right = mapRect.left + 260;
        frameRateRect.top = mapRect.top + 238;
        frameRateRect.bottom = mapRect.top + 250;
    } else {
        mapRect.left = screen.right - 129;
        mapRect.top = screen.top;
        mapRect.right = screen.right - 1;
        mapRect.bottom = screen.top + 128;
        strcpy(name, "radar128.tga");
        mapRadius = 55.0f;
        mapScale = mapRadius / 180.0f / s_radarZoom;
        mapCenterX = mapRect.left + 61;
        mapCenterY = mapRect.top + 65;
        frameRateRect.left = mapRect.left + 86;
        frameRateRect.right = mapRect.left + 124;
        frameRateRect.top = mapRect.top + 112;
        frameRateRect.bottom = mapRect.top + 124;
    }
    radarCamera = camera;
    backingTexture = TerrainLoadTexture(manager, name, 4444, 0, 8, 5, 6, 0, 0x10, 0xff00ff, 1, 1);
    if (!backingTexture) {
        Release();
        return 0;
    }
    overlayTexture = backingTexture->Clone();
    if (overlayTexture->mapFormat == 4444)
        overlayTexture->SetBlendModes(D3DBLEND_SRCALPHA, D3DBLEND_INVSRCALPHA);
    overlayTexture->CreateTextureSurface(1, 0, 0);
    source.left = 0;
    source.right = largeMap ? 256 : 128;
    source.top = 0;
    source.bottom = largeMap ? 256 : 128;
    font = "arialsm";
    sprintf(path, "%s\\%s", "Res", "Fonts.res");
    Attach(target, overlayTexture, &mapRect, 0, &source, 0.00001f, 1, path, &font,
                          1, 4444, 0);
    return this;
}

// 0x0051baf0: takes the racers from `view`.
int RadarOverlay::TakeRacers(BikeRace* view, int chat)
{
    int iterator;
    KrustyBike* racer;
    racerCount = 0;
    iterator = 0;
    radarView = view;
    while ((racer = radarView->NextBike(&iterator)) != 0) {
        racers[racerCount] = racer;
        racerCount++;
    }
    return 1;
}

// 0x0051bb60: control 0x21 toggles the frame rate, 0x34 and 0x33 zoom.
// Retail tests +0x178 before each scale update although both arms compute
// the same value; the identical if/else keeps that test. The parenthesised
// first quotient schedules fld/fmul/fidiv before that dead test, as retail
// does (docs/VC6_OPERAND_ORDER.md section 3).
int RadarOverlay::OnControlPress(ControlEvent* event, InputButtonState* entry)
{
    if (TestInputEvent(DIK_F, 0, event, kModifierNone)) {
        showFrameRate = 1 - showFrameRate;
        return 1;
    }
    if (TestInputEvent(DIK_PERIOD, 0, event, kModifierNone)) {
        if (++s_radarZoom > 5)
            s_radarZoom = 5;
        if (largeMap)
            mapScale = (mapRadius / 180.0f) / s_radarZoom;
        else
            mapScale = (mapRadius / 180.0f) / s_radarZoom;
        return 1;
    }
    if (TestInputEvent(DIK_COMMA, 0, event, kModifierNone)) {
        if (--s_radarZoom < 1)
            s_radarZoom = 1;
        if (largeMap)
            mapScale = (mapRadius / 180.0f) / s_radarZoom;
        else
            mapScale = (mapRadius / 180.0f) / s_radarZoom;
        return 1;
    }
    return 0;
}

// 0x0051bc60
int RadarOverlay::DrawForViewMode()
{
    switch (g_TrackGame->mode.raceSettings.eventType) {
    case kEventStunt:
        DrawRacers(0);
        break;
    case kEventBaja:
    case kEventEnduro:
        DrawRacers(1);
        break;
    case kEventNationals:
    case kEventSupercross:
        DrawRacers(2);
        break;
    case kEventTag:
        DrawRacers(4);
        break;
    }
    return 1;
}

// 0x0051bcd0
int RadarOverlay::Tick(float frameTime)
{
    Overlay::Tick(g_TrackGame->frameTime);
    frameTimeSum += g_TrackGame->frameTime;
    frameCount += 1.0f;
    return 1;
}

// 0x0051bd20
int RadarOverlay::Render3D()
{
    if (g_TrackGame->mode.showNameTags) {
        Target()->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTFG_POINT);
        Target()->SetTextureStageState(0, D3DTSS_MINFILTER, D3DTFN_POINT);
        Overlay::Render3D();
        Target()->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_DISABLE);
        Target()->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        Target()->SetRenderState(D3DRENDERSTATE_COLORKEYENABLE, 0, 0);
        Target()->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, 0, 0);
        if (g_TrackGame->mode.showNameTags) {
            DrawForViewMode();
            DrawFrameRate();
        }
        GameObject::Render3D();
    }
    return 1;
}

// 0x0051bdc0: averages the frame rate and draws it when enabled.
void RadarOverlay::DrawFrameRate()
{
    int count;
    char text[128];
    if (averageFrameTime != 0.0f && averageFrameTime < 1000.0f)
        frameRateSum += 1000.0f / averageFrameTime;
    float average = frameRateSum / readoutCount++;
    if (showFrameRate) {
        sprintf(text, "%.0f/%.0ffps", 1000.0f / averageFrameTime, average);
        textService->SelectFont("arialsm");
        void* laidOut = textService->LayoutText(&frameRateRect, text, 0xc8c8dc, &count);
        textService->DrawVertices(Target(), laidOut, count);
    }
    averageFrameTime = frameTimeSum * 1000.0f / frameCount;
    frameTimeSum = 0.0f;
    frameCount = 0.0f;
}

// 0x0051bed0. Not exact (1129 of 1160 bytes: retail puts the int-to-float slot of `outside`
// above `x` and schedules the distance products before the name and the pushes;
// docs/TRACKOVERLAY.md forms tried)
// Places the name tags and draws the map dots.
void RadarOverlay::DrawRacers(int mode)
{
    int i;
    int x;
    int y;
    int outside;
    Vector3 rim;
    Vector3 point;
    for (i = 0; i < racerCount; i++) {
        if (racers[i] == (KrustyBike*)radarCamera->bike) {
            mapOrigin = (Vector3&)racers[i]->position;
            mapAngle = -racers[i]->savedYaw;
            if (racers[i]->crashState)
                mapAngle = heldMapAngle;
            else
                heldMapAngle = mapAngle;
            followedIndex = i;
            break;
        }
    }
    mapAngleCos = cos(mapAngle);
    mapAngleSin = sin(mapAngle);
    for (i = 0; i < racerCount; i++) {
        if (i != followedIndex && racers[i]->isEnabled) {
            outside = WorldToMap((Vector3&)racers[i]->position, &x, &y, &rim.x, &rim.y);
            if (cueShown && cueIndex == i) {
                if (radarView->chatOverlay) {
                    Vector3& own = (Vector3&)racers[followedIndex]->position;
                    float dx = racers[i]->position.x - own.x;
                    float dz = racers[i]->position.z - own.z;
                    float distance = dz * dz + dx * dx;
                    radarView->chatOverlay->SetCueRacer(distance, racers[i]->riderName);
                }
                if (outside && (g_TrackGame->mode.raceSettings.eventType == kEventSupercross ||
                                g_TrackGame->mode.raceSettings.eventType == kEventNationals)) {
                    point.x = -1.0f;
                    point.y = -1.0f;
                } else {
                    // Retail converts `outside` with fild and compares it with 0.0f.
                    point.x = (outside != 0.0f) ? rim.x : (float)x;
                    // Retail really tests the sum of the dword at +0x1fc (mapRect.top) and
                    // `outside` here (mov edx,[ebp+0x1fc]; add edx,esi; je) before
                    // subtracting 6.4 and truncating.
                    point.y = (float)(int)(((mapRect.top + outside) ? rim.y : (float)y) - 6.4f);
                }
                for (int k = 0; k < racerCount; k++) {
                    NameOverlay* tag = radarView->chatOverlay->nameTags[k];
                    if (tag->trackedRacer == racers[i])
                        tag->SetRadarAnchor(point, x - mapCenterX > 0, outside);
                }
            } else {
                point.x = -1.0f;
                point.y = -1.0f;
                if (radarView->chatOverlay)
                    radarView->chatOverlay->nameTags[i]->SetRadarAnchor(point, 0, outside);
            }
            if (outside) {
                if (g_TrackGame->mode.raceSettings.eventType == kEventSupercross ||
                    g_TrackGame->mode.raceSettings.eventType == kEventNationals)
                    continue;
                lineStart.color = 0x28aa28;
                lineEnd.color = 0x28aa28;
                lineStart.sx = rim.x;
                lineStart.sy = rim.y;
            } else {
                lineStart.color = 0x50e650;
                lineEnd.color = 0x50e650;
                lineStart.sx = (float)x;
                lineStart.sy = (float)y;
            }
            lineEnd = lineStart;
            lineEnd.sx += 3.0f;
            Target()->DrawPrimitive(D3DPT_LINESTRIP, D3DFVF_TLVERTEX, (int)&lineStart, 2, 0);
            lineStart.sy += 1.0f;
            lineEnd.sy += 1.0f;
            Target()->DrawPrimitive(D3DPT_LINESTRIP, D3DFVF_TLVERTEX, (int)&lineStart, 2, 0);
            lineStart.sy -= 2.0f;
            lineEnd.sy -= 2.0f;
            Target()->DrawPrimitive(D3DPT_LINESTRIP, D3DFVF_TLVERTEX, (int)&lineStart, 2, 0);
        } else {
            point.x = -1.0f;
            point.y = -1.0f;
            if (radarView->chatOverlay)
                radarView->chatOverlay->nameTags[i]->SetRadarAnchor(point, 0, 1);
        }
    }
    if (mode == 2 || mode == 3) {
        DrawTrackOutline(1);
        DrawTrackOutline(2);
    }
    if (mode == 1 || mode == 5)
        DrawGates();
}

// 0x0051c360
int RadarOverlay::WorldToMap(Vector3 point, int* x, int* y, float* rimX, float* rimY)
{
    float dx = point.x - mapOrigin.x;
    float dz = point.z - mapOrigin.z;
    *x = (int)((dz * mapAngleSin + dx * mapAngleCos) * mapScale);
    *y = -(int)((dz * mapAngleCos - dx * mapAngleSin) * mapScale);
    float angle = (float)atan2((float)*y, (float)*x);
    float distance = FastSqrt((float)(*x * *x + *y * *y));
    int outside = 0;
    if (distance >= mapRadius) {
        *rimX = cos(angle) * mapRadius + mapCenterX;
        *rimY = sin(angle) * mapRadius + mapCenterY;
        outside = 1;
    }
    *x += mapCenterX;
    *y += mapCenterY;
    return outside;
}

// 0x0051c460
int RadarOverlay::LineThrough(const float* p0, const float* p1, float* nx, float* ny, float* d)
{
    float dx = p1[0] - p0[0];
    float dy = p1[1] - p0[1];
    float lengthSquared = dx * dx + dy * dy;
    if (lengthSquared < 1e-14f)
        return -1;
    float scale = 1.0f / FastSqrt(lengthSquared);
    *nx = -(dy * scale);
    *ny = dx * scale;
    *d = (p0[0] * p1[1] - p1[0] * p0[1]) * scale;
    return 0;
}

// The race object RadarOverlay's gate drawing reads (see TrackOverlay.h).
#define RadarRace() ((RaceGateEvent*)g_TrackGame->bajaEnduroEvent)

// Cross product as 0x0051cb20 inlines it. The doubled parentheses matter:
// with them VC6 keeps the folded zero term on the x87 stack and loads the
// other operand first, as retail does.
static inline Vector3 RadarCross(const Vector3& a, const Vector3& b)
{
    Vector3 r;
    r.x = ((a.y * b.z) - (a.z * b.y));
    r.y = ((a.z * b.x) - (a.x * b.z));
    r.z = ((a.x * b.y) - (a.y * b.x));
    return r;
}

// 0x0051c4f0. One scratch float `s` holds the normal's scale, then the
// discriminant, then its root: retail keeps all three in one frame slot and
// adds proj + root with fld/faddp, which only the reused variable reproduces
// (docs/TRACKOVERLAY.md).
int RadarOverlay::IntersectLineCircle(const float* a, const float* b, const float* circle, float* reference, float* point)
{
    float nx;
    float ny;
    float lineOffset;
    if (LineThrough(a, b, &nx, &ny, &lineOffset))
        return -1;
    float s = 1.0f / (nx * nx + ny * ny);
    float t = -(s * lineOffset);
    float px = t * nx;
    float py = t * ny;
    float root = FastSqrt(s);
    float dx = root * ny;
    float dy = -(root * nx);
    float lengthSquared = dy * dy + dx * dx;
    if (lengthSquared < 1e-14f)
        return 3;
    float ex = circle[0] - px;
    float ey = circle[1] - py;
    float cross = ey * dx - ex * dy;
    float radius = circle[2];
    s = radius * radius * lengthSquared - cross * cross;
    if (s < -1e-14f)
        return -1;
    float proj = ey * dy + ex * dx;
    if (s < 1e-14f) {
        float along = proj / lengthSquared;
        point[0] = along * dx + px;
        point[1] = along * dy + py;
        return 1;
    }
    s = FastSqrt(s);
    float inverse = 1.0f / lengthSquared;
    float k1 = (proj - s) * inverse;
    float k2 = (proj + s) * inverse;
    float x1 = k1 * dx + px;
    float y1 = k1 * dy + py;
    float x2 = k2 * dx + px;
    float y2 = k2 * dy + py;
    float ay = reference[1] - y1;
    float ax = reference[0] - x1;
    float by = reference[1] - y2;
    float bx = reference[0] - x2;
    if (ax * ax + ay * ay < (by * by) + bx * bx) {
        point[0] = x1;
        point[1] = y1;
    } else {
        point[0] = x2;
        point[1] = y2;
    }
    return 2;
}

// 0x0051c720. Not exact (927 of 1016 bytes, 1014 compiled). The clip points are
// float[3] like `circle`, which gives retail's 0x8c frame; only the child-link
// loop differs: retail reloads the node through the list reference at the top
// of each pass and uses one register less (docs/TRACKOVERLAY.md forms tried).
// Draws the track outline (mode 1: the +0x18 edge of every segment, 2: the
// +0x0c edge), clipped to the map circle, walking every node once through a
// work list.
void RadarOverlay::DrawTrackOutline(int mode)
{
    TrackListItem* list = 0;
    TrackListItem* item = (TrackListItem*)DebugCalloc(1, sizeof(TrackListItem), __FILE__, 1992);
    item->node = radarView->raceTrack->startNode;
    item->next = list;
    list = item;
    while (list) {
        TrackNode*& node = list->node;
        if (node->flags & 4) {
            node->flags &= ~4;
            item = list;
            list = list->next;
            DebugFree(item, __FILE__, 2001);
        } else {
        node->flags |= 4;
        TrackSegment* first = node->firstSegment;
        Vector3 point;
        if (mode == 1)
            point = *(Vector3*)&first->edgeB;
        else if (mode == 2)
            point = *(Vector3*)&first->edgeA;
        int startX;
        int startY;
        float rim[3];
        int outside = WorldToMap(point, &startX, &startY, &rim[0], &rim[1]);
        lineStart.sx = (float)startX;
        lineStart.sy = (float)startY;
        lineStart.color = 0xedea5e;
        lineEnd.color = 0xedea5e;
        int x = startX;
        int y = startY;
        TrackSegment* segment = first->next;
        if (segment) do {
            if (mode == 1)
                point = *(Vector3*)&segment->edgeB;
            else if (mode == 2)
                point = *(Vector3*)&segment->edgeA;
            int wasOutside = outside;
            float from[3];
            from[0] = (float)x;
            from[1] = (float)y;
            outside = WorldToMap(point, &x, &y, &rim[0], &rim[1]);
            if (outside) {
                if (wasOutside) {
                    lineStart.sx = (float)x;
                    lineStart.sy = (float)y;
                } else {
                    float to[3];
                    float circle[3];
                    float hit[3];
                    to[0] = (float)x;
                    to[1] = (float)y;
                    circle[2] = mapRadius;
                    circle[0] = (float)mapCenterX;
                    circle[1] = (float)mapCenterY;
                    if (IntersectLineCircle(from, to, circle, rim, hit) != -1) {
                        lineEnd.sx = hit[0];
                        lineEnd.sy = hit[1];
                        Target()->DrawPrimitive(D3DPT_LINESTRIP, D3DFVF_TLVERTEX, (int)&lineStart, 2, 0);
                        lineStart = lineEnd;
                    }
                }
            } else if (wasOutside) {
                float to[3];
                float circle[3];
                float hit[3];
                to[0] = (float)x;
                to[1] = (float)y;
                circle[2] = mapRadius;
                circle[0] = (float)mapCenterX;
                circle[1] = (float)mapCenterY;
                if (IntersectLineCircle(from, to, circle, rim, hit) != -1) {
                    lineStart.sx = hit[0];
                    lineStart.sy = hit[1];
                    lineEnd.sx = (float)x;
                    lineEnd.sy = (float)y;
                    Target()->DrawPrimitive(D3DPT_LINESTRIP, D3DFVF_TLVERTEX, (int)&lineStart, 2, 0);
                    lineStart = lineEnd;
                }
            } else {
                lineEnd.sx = (float)x;
                lineEnd.sy = (float)y;
                Target()->DrawPrimitive(D3DPT_LINESTRIP, D3DFVF_TLVERTEX, (int)&lineStart, 2, 0);
                lineStart = lineEnd;
            }
            segment = segment->next;
            if (segment == node->firstSegment) {
                lineEnd.sx = (float)startX;
                lineEnd.sy = (float)startY;
                break;
            }
        } while (segment);
        for (int i = 0; i < node->linkCount; i++) {
            if (!(node->links[i]->flags & 4)) {
                item = (TrackListItem*)DebugCalloc(1, sizeof(TrackListItem), __FILE__, 2094);
                item->node = node->links[i];
                item->next = list;
                list = item;
            }
        }
        }
    }
}

// 0x0051cb20
void RadarOverlay::DrawGates()
{
    int mapX;
    int mapY;
    Vector3 left;
    Vector3 right;
    Vector3 rim;
    float width = RadarRace()->gateEntries[0]->width;
    for (int i = 0; i < RadarRace()->gateCount; i++) {
        if (RadarRace()->gateEntries[i]->drawEnabled == 0)
            continue;
        if (i != RadarRace()->lapGate && i != RadarRace()->nextLapGate)
            continue;
        if (WorldToMap(RadarRace()->gateSources[i].center, &mapX, &mapY, &rim.x, &rim.y) != 0)
            continue;
        left = RadarCross(RadarRace()->gateSources[i].direction, Vector3(0.0f, 1.0f, 0.0f));
        left.x *= width;
        left.z *= width;
        left += RadarRace()->gateSources[i].center;
        right = RadarCross(Vector3(0.0f, 1.0f, 0.0f), RadarRace()->gateSources[i].direction);
        right.x *= width;
        right.z *= width;
        right += RadarRace()->gateSources[i].center;
        if (i == RadarRace()->lapGate) {
            lineStart.color = 0xffff5e;
            lineEnd.color = 0xffff5e;
        } else {
            lineStart.color = 0xffffff;
            lineEnd.color = 0xffffff;
        }
        WorldToMap(left, &mapX, &mapY, &rim.x, &rim.y);
        lineStart.sx = (float)mapX;
        lineStart.sy = (float)mapY;
        WorldToMap(right, &mapX, &mapY, &rim.x, &rim.y);
        lineEnd.sx = (float)mapX;
        lineEnd.sy = (float)mapY;
        Target()->DrawPrimitive(D3DPT_LINESTRIP, D3DFVF_TLVERTEX, (int)&lineStart, 2, 0);
    }
}

// 0x0051cda0
ChatOverlay::ChatOverlay(int flags) : Overlay(flags, 1)
{
    chatCamera = 0;
    timeSum = 0.0f;
    overlayTexture = 0;
    backingTexture = 0;
    racerCount = 0;
    for (int i = 0; i < 11; i++)
        racers[i] = 0;
    chatFont = 0;
    nameTagFont = 0;
    nameLineRight = 0;
    pen = 0;
    inputShown = 0;
    chatInput = new(__FILE__, 2172) ChatInput;
    for (i = 0; i < 11; i++)
        lastRacerValues[i] = 0;
    leftPanel = 0;
    rightPanel = 0;
    cueSquaredDistance = 0.0f;
    cueRacerName[0] = '\0';
    nameChanged = 0;
    cueTagShown = 0;
    typingEnabled = 0;
}

// 0x0051cee0
ChatOverlay::~ChatOverlay()
{
    if (chatFont)
        DeleteObject(chatFont);
    if (nameTagFont)
        DeleteObject(nameTagFont);
    if (pen)
        DeleteObject(pen);
    if (overlayTexture)
        overlayTexture->Release();
    if (backingTexture)
        backingTexture->Release();
}

// 0x0051cf80: sets the chat overlay up: the chat and cue rectangles, the
// texture, the side panels on wide screens, the pen, two fonts and the
// thirteen name-tag rectangles.
ChatOverlay* ChatOverlay::Setup(RenderTarget* target, TextureMapManager* manager, KrustyBikeCamera* camera,
                                                OverlayRect screen, OverlayRect cue)
{
    const char* font;
    OverlayRect source;
    LogFont logFont;
    char name[260];
    char path[260];

    largeLayout = 1;
    chatRect.left = screen.right / 2 - 128;
    chatRect.top = 0;
    chatRect.right = chatRect.left + 256;
    chatRect.bottom = 68;
    strcpy(name, "chat256.tga");
    chatCamera = camera;
    cueRect = cue;
    timeSum = 0.08f;
    backingTexture = TerrainLoadTexture(manager, name, 4444, 0, 8, 5, 6, 0, 0x10, 0xff00ff, 1, 1);
    if (!backingTexture) {
        Release();
        return 0;
    }
    overlayTexture = backingTexture->Clone();
    if (overlayTexture->mapFormat == 4444)
        overlayTexture->SetBlendModes(D3DBLEND_SRCALPHA, D3DBLEND_INVSRCALPHA);
    overlayTexture->CreateTextureSurface(1, 0, 0);
    source.left = 0;
    source.right = largeLayout ? 256 : 128;
    source.top = 0;
    source.bottom = largeLayout ? 68 : 37;
    font = "arialsm";
    sprintf(path, "%s\\%s", "Res", "Fonts.res");
    Attach(target, overlayTexture, &chatRect, 0, &source, 0.00001f, 1, path, &font, 1, 4444, 0);
    if (screen.right - screen.left > 512) {
        OverlayRect rect = chatRect;
        source.left = 3;
        source.top = 69;
        source.right = largeLayout ? 38 : 19;
        source.bottom = source.top + (largeLayout ? 68 : 34);
        rect.left = chatRect.left - (largeLayout ? 38 : 19);
        rect.right = chatRect.left;
        leftPanel = new (__FILE__, 2284) Overlay(0, 1);
        leftPanel->Attach(target, overlayTexture, &rect, 0, &source, 0.00001f, 0, 0, 0, 0, 1555, 0);
        AppendChild(leftPanel, -1);
        source.left += largeLayout ? 38 : 19;
        source.top = 69;
        source.right += largeLayout ? 38 : 19;
        source.bottom = source.top + (largeLayout ? 68 : 34);
        rect.left = chatRect.right;
        rect.right = chatRect.right + (largeLayout ? 38 : 19);
        rightPanel = new (__FILE__, 2294) Overlay(0, 1);
        rightPanel->Attach(target, overlayTexture, &rect, 0, &source, 0.00001f, 0, 0, 0, 0, 1555, 0);
        AppendChild(rightPanel, -1);
    }
    pen = CreatePen(PS_SOLID, 3, 0xc0c0c0);
    logFont.lfWidth = 0;
    logFont.lfEscapement = 0;
    logFont.lfOrientation = 0;
    logFont.lfUnderline = 0;
    logFont.lfStrikeOut = 0;
    logFont.lfCharSet = DEFAULT_CHARSET;
    logFont.lfOutPrecision = OUT_DEFAULT_PRECIS;
    logFont.lfClipPrecision = CLIP_DEFAULT_PRECIS;
    logFont.lfQuality = PROOF_QUALITY;
    logFont.lfPitchAndFamily = VARIABLE_PITCH;
    logFont.lfItalic = 0;
    logFont.lfHeight = 9;
    KrustyUIGuiManager* gui = g_TrackGame->ui->gui;
    const char* face = gui ? gui->toolTipFontFace : "";
    if (*face != '\0') {
        logFont.lfWeight = gui->toolTipBold ? FW_BOLD : FW_MEDIUM;
        strcpy(logFont.lfFaceName, face);
    } else {
        logFont.lfWeight = FW_NORMAL;
        strcpy(logFont.lfFaceName, "Lucida Console");
    }
    chatFont = CreateFontIndirectA(&logFont);
    if (*face == '\0')
        strcpy(logFont.lfFaceName, "Small Fonts");
    logFont.lfHeight = 10;
    nameTagFont = CreateFontIndirectA(&logFont);
    nameTagRects[0] = TrackOverlayRect(0, 0x80, 0x89, 0x93);
    nameTagRects[1] = TrackOverlayRect(0x81, 0xff, 0x89, 0x93);
    nameTagRects[2] = TrackOverlayRect(0, 0x80, 0x94, 0x9e);
    nameTagRects[3] = TrackOverlayRect(0x81, 0xff, 0x94, 0x9e);
    nameTagRects[4] = TrackOverlayRect(0, 0x80, 0x9f, 0xa9);
    nameTagRects[5] = TrackOverlayRect(0x81, 0xff, 0x9f, 0xa9);
    nameTagRects[6] = TrackOverlayRect(0, 0x80, 0xaa, 0xb4);
    nameTagRects[7] = TrackOverlayRect(0x81, 0xff, 0xaa, 0xb4);
    nameTagRects[8] = TrackOverlayRect(0, 0x80, 0xb5, 0xbf);
    nameTagRects[9] = TrackOverlayRect(0x81, 0xff, 0xb5, 0xbf);
    nameTagRects[10] = TrackOverlayRect(0, 0x80, 0xc0, 0xca);
    nameTagRects[11] = TrackOverlayRect(0x81, 0xff, 0xc0, 0xca);
    nameTagRects[12] = TrackOverlayRect(0, 0x80, 0xcb, 0xd5);
    return this;
}

// 0x0051d730: both Create calls read `renderContext` in the argument list;
// through the inline Target() accessor VC6 loads it ahead of the other
// arguments (587 bytes).
int ChatOverlay::CollectRacers(BikeRace* view)
{
    int iterator;
    KrustyBike* racer;
    racerCount = 0;
    iterator = 0;
    chatView = view;
    while ((racer = chatView->NextBike(&iterator)) != 0) {
        racers[racerCount] = racer;
        racerCount++;
    }
    for (int i = 0; i < racerCount; i++) {
        nameTags[i] = (new(__FILE__, 2369) NameOverlay(1))->Create(
            (RenderTarget*)renderContext, overlayTexture, &nameTagRects[i], 0, &nameTagRects[i],
            racers[i],
            chatView, i);
        AppendChild(nameTags[i], -1);
    }
    if (g_TrackGame->mode.raceSettings.eventType == kEventStunt) {
        nameTags[racerCount] = (new(__FILE__, 2376) NameOverlay(1))->Create(
            (RenderTarget*)renderContext, overlayTexture, &nameTagRects[racerCount], 0,
            &nameTagRects[racerCount], 0,
            chatView, i);
        AppendChild(nameTags[racerCount], -1);
        if (nameTags[racerCount]) {
            nameTags[racerCount]->SetFixedPosition(Vector3(cueRect.left, cueRect.top, 0));
            nameTags[racerCount]->Disable();
            nameLineRight = nameTagRects[racerCount].right;
            nameTags[racerCount]->drawWidth = 0;
        }
    }
    RedrawNameTags(-1);
    return 1;
}

// 0x0051d980
void ChatOverlay::ShowCueTag(int show)
{
    if (g_TrackGame->mode.raceSettings.eventType == kEventStunt) {
        cueTagShown = show;
        NameOverlay* tag = nameTags[racerCount];
        if (tag) {
            if (show)
                tag->Enable();
            else
                tag->Disable();
        }
    }
}

// 0x0051d9c0
void ChatOverlay::SetCueRacer(float squaredDistance, const char* name)
{
    cueSquaredDistance = squaredDistance;
    if (_stricmp(name, cueRacerName))
        nameChanged = 1;
    int sourceLength = strlen(name);
    int length = sourceLength > 0x103 ? 0x103 : sourceLength;
    strncpy(cueRacerName, name, length);
    cueRacerName[length] = '\0';
}

// 0x0051da30
int ChatOverlay::HandleChatKey(int key, int* result)
{
    ChatMessage message;
    if (inputShown) {
        *result = 0;
        if (key == '\r' || key == '\n') {
            int sourceLength = strlen(chatInput->GetLine());
            int length = sourceLength > 0x49 ? 0x49 : sourceLength;
            strncpy(message.text, chatInput->GetLine(), length);
            message.text[length] = '\0';
            if (strlen(message.text)) {
                g_TrackGame->network->Send(
                    kNetChat, &message, 0x4e, g_TrackGame->network->localPlayer, 0);
                AddMessage(g_TrackGame->mode.profileName, (int)message.text, 0);
            }
            chatInput->ClearLine();
            typingEnabled = 0;
            return 1;
        }
        if (key == '\b') {
            chatInput->Backspace();
            return 1;
        }
        if (key == '\x1b') {
            *result = 1;
            return 1;
        }
        if (typingEnabled && !g_TrackGame->controlInterface->keyboard->ModifierHolds(kModifierCtrl) && key) {
            chatInput->AppendChar(key);
            return 1;
        }
    }
    return 0;
}

// 0x0051dce0
int ChatOverlay::HandleChatInput(ControlEvent* event, InputButtonState* entry, int* result)
{
    if (inputShown && typingEnabled && !event->kind)
        return 1;
    return 0;
}

// 0x0051dd10
void ChatOverlay::ShowInputLine()
{
    inputShown = 1;
    if (leftPanel) {
        leftPanel->Enable();
        rightPanel->Enable();
    }
}

// 0x0051dd40
void ChatOverlay::HideInputLine()
{
    inputShown = 0;
    if (leftPanel) {
        leftPanel->Disable();
        rightPanel->Disable();
    }
}

// 0x0051dd70: names longer than ten characters are cut to eight and "..".
void ChatOverlay::AddMessage(const char* name, int text, int value)
{
    char shown[32];
    if (strlen(name) > 10) {
        strncpy(shown, name, 8);
        shown[8] = '\0';
        strcat(shown, "..");
    } else {
        strncpy(shown, name, 10);
    }
    chatInput->AddHistory(shown, (const char*)text, value);
}

// 0x0051de10
int ChatOverlay::RedrawChat()
{
    void* dc;
    int lineHeight;
    int value;
    void* font;
    int rows;
    OverlayRect rect;
    char text[0x80];
    RestoreRect(&sourceRect);
    PCTextureMap* texture = (PCTextureMap*)sharedTexture;
    if (texture->systemSurface->GetDC(&dc) != 0)
        goto fail;
    SetBkColor(dc, 1);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, 0xffffff);
    font = SelectObject(dc, chatFont);
    strcpy(text, ">");
    strcat(text, chatInput->GetLineTail());
    strcat(text, "_");
    rect.left = 1;
    if (largeLayout) {
        rect.right = 0xff;
        rect.top = 7;
        rect.bottom = 0x15;
        lineHeight = 0xe;
        rows = 0x3e;
    } else {
        rect.right = 0x7f;
        rect.top = 7;
        rect.bottom = 0xe;
        lineHeight = 7;
        rows = 0x1f;
    }
    DrawTextA(dc, text, strlen(text), &rect, DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
    int i;
    for (i = 0; i <= chatInput->historyCount; i++) {
        int sourceLength = strlen(chatInput->GetHistory(i, &value));
        int length = sourceLength > 0x7f ? 0x7f : sourceLength;
        strncpy(text, chatInput->GetHistory(i, &value), length);
        rect.top = (i + 1) * lineHeight + 7;
        rect.bottom = rect.top + lineHeight;
        text[length] = '\0';
        if (value == 0)
            DrawTextA(dc, text, strlen(text), &rect, DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
    }
    SelectObject(dc, font);
    if (texture->systemSurface->ReleaseDC(dc) != 0)
        goto fail;
    TintRows(0, rows, 0xfff0);
    if (texture->systemSurface->GetDC(&dc) != 0)
        goto fail;
    SetBkColor(dc, 1);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, 0xffffff);
    font = SelectObject(dc, chatFont);
    for (i = 0; i <= chatInput->historyCount; i++) {
        strcpy(text, chatInput->GetHistory(i, &value));
        rect.top = (i + 1) * lineHeight + 7;
        rect.bottom = rect.top + lineHeight;
        if (value != 0)
            DrawTextA(dc, text, strlen(text), &rect, DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
    }
    SelectObject(dc, font);
    if (texture->systemSurface->ReleaseDC(dc) != 0) {
fail:
        return 0;
    }
    TintRows(0, rows, 0xf0ff);
    overlayTexture->Upload(0, -1);
    return 1;
}

// 0x0051e200
int ChatOverlay::Tick(float frameTime)
{
    Overlay::Tick(g_TrackGame->frameTime);
    timeSum += g_TrackGame->frameTime;
    return 1;
}

// 0x0051e240
int ChatOverlay::RenderPre3D()
{
    OverlayRect rect;
    if (timeSum >= 0.1f) {
        if (inputShown)
            RedrawChat();
        timeSum = 0.0f;
    }
    if (s_UnknownGlobal68a444) {
        rect.left = 0;
        rect.top = 0;
        rect.right = 0xff;
        rect.bottom = 0xff;
        RestoreRect(&rect);
        RedrawNameTags(-1);
    } else {
        for (int i = 0; i < racerCount; i++) {
            if (g_TrackGame->mode.showRiderPositions && lastRacerValues[i] != racers[i]->finishPosition) {
                RedrawNameTags(i);
                lastRacerValues[i] = racers[i]->finishPosition;
            }
            if (racers[i]->modelNode->hidden)
                nameTags[i]->Disable();
            else if (racers[i] == chatView->localRacer &&
                     chatCamera->krustyBike == chatView->localRacer)
                nameTags[i]->Disable();
            else
                nameTags[i]->Enable();
        }
    }
    if (g_TrackGame->mode.raceSettings.eventType == kEventStunt)
        RedrawNameLine();
    return 1;
}

// 0x0051e390
int ChatOverlay::Render3D()
{
    if (inputShown) {
        Target()->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTFG_POINT);
        Target()->SetTextureStageState(0, D3DTSS_MINFILTER, D3DTFN_POINT);
        Overlay::Render3D();
    }
    if (g_TrackGame->mode.showRiderNames || g_TrackGame->mode.showRiderPositions)
        GameObject::Render3D();
    return 1;
}

// 0x0051e3f0: draws name tag `index` into `dc`: the name line for the
// player's own tag, otherwise the position and the racer's name (or the
// value at +0x4a4), centred, and sizes the tag to the text.
// Two source shapes carry the scratch-register naming (each alone leaves 964-966):
// - the growing arm of the width test ends with its own `SelectObject(dc, font);
//   return;` and the clamp store follows the `if`. VC6 tail-merges the duplicate
//   epilogue, so the branch bytes are the same as with if/else, but the growing
//   arm is no longer the last block before the "%.3f"/positions branch and the
//   scratch rotation enters that branch one register later (racer eax, buffer
//   ecx, game edx);
// - the positions block reads `racers[index]->finishPosition` twice instead of through
//   a block-local racer pointer.
// Forms that did not move it while the if/else was in place (966): rect.left =
// rect.left + ..., a per-branch length, a racer local in the "%.3f" branch, a (double)
// cast, `!= 0`, dead int locals in the cue or the else branch, the scale through an
// inline accessor, a float or double local, `(*racers[index]).`, `this->racers`, a
// `char*` alias of `text`, `&text[0]`, the format in a local, a TrackGame local in the
// positions block, a tag or width local in the width test and reordered operands of
// the sourceRect.right sum; dropping the inner `size` shadow is worse (933), swapping
// the arms of the s_UnknownGlobal68a444 test changes the block layout (503).
void ChatOverlay::DrawNameTag(void* dc, int index)
{
    char text[0x80];
    char name[0x80];
    int length;
    Win32Size size;
    void* font = SelectObject(dc, nameTagFont);
    if (index == racerCount) {
        sprintf(text, "%s", cueRacerName);
        length = strlen(text);
        OverlayRect rect = nameTagRects[index];
        rect.left += nameTags[index]->drawWidth;
        DrawTextA(dc, text, length, &rect, DT_VCENTER | DT_SINGLELINE | DT_NOCLIP | DT_END_ELLIPSIS);
        Win32Size size;
        GetTextExtentPoint32A(dc, text, length, &size);
        nameTags[index]->drawWidth += size.cx;
        nameTags[index]->sourceRect = nameTagRects[index];
        if (nameTags[index]->drawWidth + 4 < nameTags[index]->sourceWidth) {
            nameTags[index]->drawWidth += 4;
            nameTags[index]->sourceRect.right = nameTags[index]->drawWidth + nameTags[index]->sourceRect.left - 1;
            SelectObject(dc, font);
            return;
        }
        nameTags[index]->drawWidth = nameTags[index]->sourceWidth;
    } else {
        if (s_UnknownGlobal68a444) {
            sprintf(text, "%.3f", racers[index]->driveForceScale);
        } else {
            if (g_TrackGame->mode.showRiderPositions) {
                if (racers[index]->finishPosition > 0)
                    sprintf(text, "%d", racers[index]->finishPosition);
                else
                    strcpy(text, "--");
            } else {
                strcpy(text, "");
            }
            if (g_TrackGame->mode.showRiderNames)
                strcpy(name, racers[index]->riderName);
            else
                strcpy(name, "");
            if (g_TrackGame->mode.showRiderPositions && g_TrackGame->mode.showRiderNames)
                strcat(text, " : ");
            strcat(text, name);
        }
        length = strlen(text);
        GetTextExtentPoint32A(dc, text, length, &size);
        nameTags[index]->drawWidth = size.cx;
        DrawTextA(dc, text, length, &nameTagRects[index], DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP | DT_END_ELLIPSIS);
        nameTags[index]->sourceRect = nameTagRects[index];
        if (nameTags[index]->drawWidth + 4 < nameTags[index]->sourceWidth) {
            nameTags[index]->drawWidth += 4;
            int margin = (nameTags[index]->sourceWidth - nameTags[index]->drawWidth) >> 1;
            nameTags[index]->sourceRect.left += margin;
            nameTags[index]->sourceRect.right += 1 - margin;
        } else {
            nameTags[index]->drawWidth = nameTags[index]->sourceWidth;
        }
    }
    SelectObject(dc, font);
}

// 0x0051e7c0
void ChatOverlay::CycleNameTagShade()
{
    g_TrackGame->mode.nameTagShade++;
    if (g_TrackGame->mode.nameTagShade == 6)
        g_TrackGame->mode.nameTagShade = 0;
    RedrawNameTags(-1);
}

// 0x0051e800
void ChatOverlay::RedrawNameLine()
{
    OverlayRect rect;
    char text[128];
    rect = nameTagRects[racerCount];
    rect.right = nameLineRight;
    RestoreRect(&rect);
    sprintf(text, "%d : ", (int)sqrt(cueSquaredDistance));
    textService->SelectFont("arialsm");
    int right = textService->DrawTextInto(overlayTexture, nameTagRects[racerCount].left,
                                          nameTagRects[racerCount].top, text, 0);
    if (right != nameLineRight || nameChanged) {
        nameLineRight = right;
        nameChanged = 0;
        nameTags[racerCount]->drawWidth = right - nameTagRects[racerCount].left;
        RedrawNameTags(racerCount);
    }
}

// 0x0051e910: redraws name tag `index` (all of them for -1) into the shared
// texture, then colours it with a grey that darkens with the cycle
// TrackGameMode+0x90 (nameTagShade).
void ChatOverlay::RedrawNameTags(int index)
{
    unsigned char level = 0xff - g_TrackGame->mode.nameTagShade * 0x33;
    if (index == -1) {
        for (int i = 0; i < racerCount; i++)
            RestoreRect(&nameTagRects[i]);
    } else {
        RestoreRect(&nameTagRects[index]);
    }
    PCTextureMap* texture = (PCTextureMap*)sharedTexture;
    void* dc;
    if (texture->systemSurface->GetDC(&dc) == 0) {
        SetBkColor(dc, 1);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, 0xffffff);
        if (index == -1) {
            for (int i = 0; i < racerCount; i++)
                DrawNameTag(dc, i);
        } else {
            DrawNameTag(dc, index);
        }
        texture->systemSurface->ReleaseDC(dc);
    }
    TintRows(0x89, 0x46, 0xf000 | ((level & ~0xf) << 4) | (level & ~0xf) | (level >> 4));
    overlayTexture->Upload(0, -1);
}

// 0x0051ea50
ChatInput::ChatInput()
{
    typedLine[0] = '\0';
    for (int i = 0; i < 4; i++) {
        history[i].value = 0;
        history[i].text[0] = '\0';
    }
    typedLength = 0;
    historyCount = 0;
}

// 0x0051ea80
void ChatInput::AppendChar(char c)
{
    if (typedLength < 0x4a) {
        typedLine[typedLength] = c;
        typedLength++;
        typedLine[typedLength] = '\0';
    }
}

// 0x0051eab0
void ChatInput::Backspace()
{
    if (typedLength > 0) {
        typedLength--;
        typedLine[typedLength] = '\0';
    }
}

// 0x0051ead0
void ChatInput::ClearLine()
{
    typedLine[0] = '\0';
    typedLength = 0;
}

// 0x0051eae0: the 3-byte `mov eax, ecx; ret`. Its only callers are
// RedrawChat's two calls (0x0051dae5, 0x0051db09).
char* ChatInput::GetLine()
{
    return typedLine;
}

// 0x0051eaf0
char* ChatInput::GetLineTail()
{
    if (typedLength >= 0x31)
        return typedLine + typedLength - 0x31;
    return typedLine;
}

// 0x0051eb10
char* ChatInput::GetHistory(int index, int* value)
{
    if (index < 4) {
        *value = history[index].value;
        return history[index].text;
    }
    return 0;
}

// 0x0051eb40
void ChatInput::AddHistory(const char* name, const char* text, int value)
{
    char separator[8];
    int nameLength = strlen(name);
    int textLength = strlen(text);
    strcpy(separator, ": ");
    int separatorLength = strlen(separator);
    if (historyCount < 3) {
        strcpy(history[historyCount].text, name);
        strcat(history[historyCount].text, separator);
        strncat(history[historyCount].text, text, 0x31);
        history[historyCount].text[0x31] = '\0';
        history[historyCount].value = value;
        historyCount++;
    } else {
        for (int i = 0; i < 2; i++) {
            strncpy(history[i].text, history[i + 1].text, 0x31);
            history[i].value = history[i + 1].value;
            history[i].text[0x31] = '\0';
        }
        strcpy(history[2].text, name);
        strcat(history[2].text, separator);
        strncat(history[2].text, text, 0x31);
        history[2].text[0x31] = '\0';
        history[2].value = value;
    }
    if (nameLength + separatorLength + textLength > 0x31) {
        if (historyCount < 3) {
            strcpy(history[historyCount].text, "             ");
            history[historyCount].text[separatorLength + nameLength] = '\0';
            strncat(history[historyCount].text, text + 0x31 - separatorLength - nameLength, 0x31);
            history[historyCount].value = value;
            historyCount++;
        } else {
            for (int i = 0; i < 2; i++) {
                strncpy(history[i].text, history[i + 1].text, 0x31);
                history[i].text[0x31] = '\0';
                history[i].value = history[i + 1].value;
            }
            strcpy(history[2].text, "             ");
            history[2].text[separatorLength + nameLength] = '\0';
            strncat(history[2].text, text + 0x31 - separatorLength - nameLength, 0x31);
            history[2].value = value;
        }
    }
}
