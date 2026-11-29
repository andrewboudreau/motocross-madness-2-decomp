// MediaControl.cpp -- see MediaControl.h for the evidence.

#include <windows.h>
#include <string.h>

#include "MediaControl.h"

#include "D3DConstants.h"
#include "DebugAlloc.h"
#include "PCVideoCard.h"
#include "PCRenderTarget.h"

extern "C" const Guid CLSID_FilterGraph;           // 0x00558ee0
extern "C" const Guid IID_IGraphBuilder;           // 0x00558ef0
extern "C" const Guid CLSID_AMMultiMediaStream;    // 0x00558ec0
extern "C" const Guid IID_IAMMultiMediaStream;     // 0x00558ed0
extern "C" const Guid MSPID_PrimaryVideo;          // 0x00558eb0
extern "C" const Guid MSPID_PrimaryAudio;          // 0x00558ea0
extern "C" const Guid IID_IDirectDrawMediaStream;  // 0x00558e90
extern "C" const Guid IID_IDirectDraw;             // 0x00556080
extern "C" const Guid IID_IDirectDrawSurface4;     // 0x005560f0

// ActiveMovie streaming values from the VC98 AMSTREAM.H, MMSTREAM.H,
// DDSTREAM.H and VFWMSGS.H, for the interfaces MediaControl.h declares.
#define STREAMTYPE_READ          0
#define STREAMSTATE_STOP         0
#define STREAMSTATE_RUN          1
#define AMMSF_ADDDEFAULTRENDERER 0x00000001
#define DDSFF_PROGRESSIVERENDER  0x00000001
#define SSUPDATE_ASYNC           0x00000001
#define COMPSTAT_WAIT            0x00000002
#define VFW_E_NO_AUDIO_HARDWARE  0x80040256

#define TARGET() ((PCRenderTarget*)renderContext)

// 0x004a23d0
int MediaControl::IsDirectShowInstalled()
{
    DirectDrawSurface* graph;
    if (CoCreateInstance(*(const GUID*)&CLSID_FilterGraph, 0, CLSCTX_INPROC_SERVER,
                         *(const GUID*)&IID_IGraphBuilder, (void**)&graph) >= 0) {
        graph->Release();
        return 1;
    }
    return 0;
}

// 0x004a2410
MediaControl::MediaControl(int flags)
    : GameObject(flags)
{
    pausedTimeLow = 0;
    resumeAfterPause = 0;
    field_0x4c = 0;
    multiMediaStream = 0;
    videoStream = 0;
    videoDrawStream = 0;
    videoSample = 0;
    frameSurface = 0;
    sampleSurface = 0;
    frameWidth = 0;
    frameHeight = 0;
    directDraw = 0;
    displayDirectDraw = 0;
    doneCallback = 0;
    doneOwner = 0;
    pausedTimeHigh = 0;
}

// 0x004a2490
MediaControl::~MediaControl()
{
    Stop();
    if (frameSurface) {
        frameSurface->Release();
        frameSurface = 0;
    }
    if (sampleSurface) {
        sampleSurface->Release();
        sampleSurface = 0;
    }
    if (videoSample) {
        videoSample->Release();
        videoSample = 0;
    }
    if (videoDrawStream) {
        videoDrawStream->Release();
        videoDrawStream = 0;
    }
    if (videoStream) {
        videoStream->Release();
        videoStream = 0;
    }
    if (multiMediaStream) {
        multiMediaStream->Release();
        multiMediaStream = 0;
    }
    if (field_0x4c) {
        field_0x4c->Release();
        field_0x4c = 0;
    }
    if (directDraw) {
        directDraw->Release();
        directDraw = 0;
    }
}

// 0x004a2560. The DirectShow SDK's multimedia-streaming open sequence
// (ShowStrm's OpenMMStream and RenderStreamToSurface, recalled from memory;
// external context, see docs/PUBLISHED_SOURCES.md) with every result kept in
// `hr`, as the SDK's CHECK_ERROR does. Holding the result in `hr` gives
// retail's registers (zero in ebx, &videoDrawStream in ebp); testing the
// calls directly scores 53 of 646 (656 bytes). The frame width is stored
// before the height (642 of 646 the other way round).
MediaControl* MediaControl::Open(void* target, const char* file,
                                                  void (*done)(UIDialog* dialog), UIDialog* owner)
{
    DirectDrawSurface* surface;
    DDSurfaceDesc2 frameDesc;
    DDSurfaceDesc format;
    unsigned short path[MAX_PATH];
    HRESULT hr;

    GameObject::SetRenderContext(target);
    if (!IsDirectShowInstalled()) {
        goto failed;
    }
    displayDirectDraw = ((PCRenderTarget*)target)->targetDisplay->directDraw;
    doneCallback = done;
    doneOwner = owner;
    if (CoCreateInstance(*(const GUID*)&CLSID_AMMultiMediaStream, 0, CLSCTX_INPROC_SERVER,
                         *(const GUID*)&IID_IAMMultiMediaStream, (void**)&multiMediaStream)) {
        goto failed;
    }
    hr = multiMediaStream->Initialize(STREAMTYPE_READ, 0, 0);
    if (FAILED(hr)) {
        goto failed;
    }
    hr = multiMediaStream->AddMediaStream(displayDirectDraw, &MSPID_PrimaryVideo, 0, 0);
    if (FAILED(hr)) {
        goto failed;
    }
    // A machine without a sound card still plays the video.
    hr = multiMediaStream->AddMediaStream(0, &MSPID_PrimaryAudio, AMMSF_ADDDEFAULTRENDERER, 0);
    if (hr != VFW_E_NO_AUDIO_HARDWARE && FAILED(hr)) {
        goto failed;
    }
    multiMediaStream->AddRef();
    MultiByteToWideChar(CP_ACP, 0, file, -1, path, MAX_PATH);
    hr = multiMediaStream->OpenFile(path, 0);
    if (FAILED(hr)) {
        goto failed;
    }
    hr = multiMediaStream->GetMediaStream(&MSPID_PrimaryVideo, &videoStream);
    if (FAILED(hr)) {
        goto failed;
    }
    hr = videoStream->QueryInterface(&IID_IDirectDrawMediaStream, (void**)&videoDrawStream);
    if (FAILED(hr)) {
        goto failed;
    }
    memset(&format, 0, sizeof(format));
    format.size = sizeof(format);
    hr = videoDrawStream->GetFormat(&format, 0, 0, 0);
    if (FAILED(hr)) {
        goto failed;
    }
    frameWidth = format.width;
    frameHeight = format.height;
    surface = 0;
    hr = TARGET()->targetDisplay->directDraw->QueryInterface(&IID_IDirectDraw, (void**)&directDraw);
    if (hr != S_OK) {
        goto failed;
    }
    hr = directDraw->CreateSurface((DDSurfaceDesc2*)&format, &surface, 0);
    if (hr != S_OK) {
        goto failed;
    }
    hr = videoDrawStream->CreateSample(surface, 0, DDSFF_PROGRESSIVERENDER, &videoSample);
    if (FAILED(hr)) {
        goto failed;
    }
    hr = surface->QueryInterface(&IID_IDirectDrawSurface4, (void**)&sampleSurface);
    if (hr != S_OK) {
        goto failed;
    }
    memset(&frameDesc, 0, sizeof(frameDesc));
    frameDesc.size = sizeof(frameDesc);
    hr = TARGET()->renderSurface->GetSurfaceDesc(&frameDesc);
    if (hr != S_OK) {
        goto failed;
    }
    frameDesc.width = frameWidth;
    frameDesc.height = frameHeight;
    frameDesc.flags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PIXELFORMAT;
    frameDesc.caps[0] = DDSCAPS_3DDEVICE | DDSCAPS_SYSTEMMEMORY;
    hr = displayDirectDraw->CreateSurface(&frameDesc, &frameSurface, 0);
    if (hr != S_OK) {
        goto failed;
    }
    frameRect[2] = frameWidth;
    frameRect[1] = 0;
    frameRect[0] = 0;
    frameRect[3] = frameHeight;
    return this;

failed:
    Release();
    return 0;
}

// 0x00401e20 (folded with SoundGroup::Disable)
void MediaControl::Disable()
{
    GameObject::Disable();
    SetPaused(1);
}

// 0x00401e40 (folded with SoundGroup::Enable)
void MediaControl::Enable()
{
    GameObject::Enable();
    SetPaused(0);
}

// 0x00401e60 (folded with SoundGroup::OnDisable)
void MediaControl::OnDisable()
{
    GameObject::OnDisable();
    SetPaused(1);
}

// 0x00401e80 (folded with SoundGroup::OnEnable)
void MediaControl::OnEnable()
{
    GameObject::OnEnable();
    SetPaused(0);
}

// 0x004a27f0
int MediaControl::Tick(float frameTime)
{
    __int64 time;
    __int64 duration;

    GameObject::Tick(frameTime);
    if (!videoSample) {
        return 0;
    }
    if (IsRunning()) {
        GetPosition(&time);
        GetDuration(&duration);
        if (time >= duration) {
            Stop();
            if (doneCallback) {
                doneCallback(doneOwner);
            }
        } else if (videoSample->CompletionStatus(COMPSTAT_WAIT, 25) == 0) {
            BlitFrame(frameSurface, frameRect, 0, DDBLT_WAIT);
            if (videoSample->Update(SSUPDATE_ASYNC, 0, 0, 0) < 0) {
                return 0;
            }
        }
    }
    return 1;
}

// 0x004a28c0
int MediaControl::OnDeactivate()
{
    SetPaused(1);
    return GameObject::OnDeactivate();
}

// 0x004a28e0
int MediaControl::OnActivate()
{
    SetPaused(0);
    return GameObject::OnActivate();
}

// 0x004a2900. The break-out-of-do form places the shared `return 0` before
// `return 1`, as retail does (jl, then jge over it); the &&, nested-if,
// early-return, goto and result-flag forms all put `return 1` first.
int MediaControl::Restart()
{
    do {
        if (multiMediaStream->SetState(STREAMSTATE_RUN) < 0) {
            break;
        }
        if (videoSample->Update(0, 0, 0, 0) < 0) {
            break;
        }
        return 1;
    } while (0);
    return 0;
}

// 0x004a2940
void MediaControl::Stop()
{
    if (IsRunning() && multiMediaStream->SetState(STREAMSTATE_STOP) >= 0) {
        SeekToStart();
    }
}

// 0x004a2970
int MediaControl::SetPaused(int value)
{
    if (value) {
        if (!isPaused) {
            resumeAfterPause = IsRunning();
            GetPosition(&pausedTime);
            multiMediaStream->SetState(STREAMSTATE_STOP);
        }
    } else if (resumeAfterPause) {
        Seek(pausedTime);
        multiMediaStream->SetState(STREAMSTATE_RUN);
    }
    return GameObject::SetPaused(value);
}

// 0x004a29f0
int MediaControl::Seek(__int64 time)
{
    return multiMediaStream->Seek(time) >= 0;
}

// 0x004a2a10
int MediaControl::SeekToStart()
{
    return Seek(0);
}

// 0x004a2a20
int MediaControl::IsRunning()
{
    int state;
    if (multiMediaStream->GetState(&state) >= 0 && state == STREAMSTATE_RUN) {
        return 1;
    }
    return 0;
}

// 0x004a2a50
int MediaControl::GetPosition(__int64* time)
{
    return multiMediaStream->GetTime(time) >= 0;
}

// 0x004a2a70
int MediaControl::GetDuration(__int64* duration)
{
    return multiMediaStream->GetDuration(duration) >= 0;
}

// 0x004a2a90
long MediaControl::BlitFrame(DirectDrawSurface* destination, void* destinationRect,
                                         void* sourceRect, int flags)
{
    if (!sampleSurface) {
        return E_FAIL;
    }
    return destination->Blt(destinationRect, sampleSurface, sourceRect, flags, 0);
}
