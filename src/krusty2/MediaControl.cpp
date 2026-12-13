// MediaControl.cpp
//
// The movie player: opening a movie file as DirectShow multimedia streams,
// running, pausing and seeking it, and drawing its frames.

#include <windows.h>
#include <string.h>

#include "MediaControl.h"

#include "D3DConstants.h"
#include "DebugAlloc.h"
#include "PCVideoCard.h"
#include "PCRenderTarget.h"
#include "SdkCompat.h"

extern "C" const Guid CLSID_FilterGraph;
extern "C" const Guid IID_IGraphBuilder;
extern "C" const Guid CLSID_AMMultiMediaStream;
extern "C" const Guid IID_IAMMultiMediaStream;
extern "C" const Guid MSPID_PrimaryVideo;
extern "C" const Guid MSPID_PrimaryAudio;
extern "C" const Guid IID_IDirectDrawMediaStream;
extern "C" const Guid IID_IDirectDraw;
extern "C" const Guid IID_IDirectDrawSurface4;

#define TARGET() ((PCRenderTarget*)renderContext)

int MediaControl::IsDirectShowInstalled()
{
    IDirectDrawSurface7* graph;
    if (CoCreateInstance(*(const GUID*)&CLSID_FilterGraph, NULL, CLSCTX_INPROC_SERVER,
                         *(const GUID*)&IID_IGraphBuilder, (void**)&graph) >= 0) {
        graph->Release();
        return 1;
    }
    return 0;
}

MediaControl::MediaControl(int flags)
    : GameObject(flags)
{
    pausedTimeLow = 0;
    resumeAfterPause = 0;
    field_0x4c = NULL;
    multiMediaStream = NULL;
    videoStream = NULL;
    videoDrawStream = NULL;
    videoSample = NULL;
    frameSurface = NULL;
    sampleSurface = NULL;
    frameWidth = 0;
    frameHeight = 0;
    directDraw = NULL;
    displayDirectDraw = NULL;
    doneCallback = NULL;
    doneOwner = NULL;
    pausedTimeHigh = 0;
}

MediaControl::~MediaControl()
{
    Stop();
    if (frameSurface) {
        frameSurface->Release();
        frameSurface = NULL;
    }
    if (sampleSurface) {
        sampleSurface->Release();
        sampleSurface = NULL;
    }
    if (videoSample) {
        videoSample->Release();
        videoSample = NULL;
    }
    if (videoDrawStream) {
        videoDrawStream->Release();
        videoDrawStream = NULL;
    }
    if (videoStream) {
        videoStream->Release();
        videoStream = NULL;
    }
    if (multiMediaStream) {
        multiMediaStream->Release();
        multiMediaStream = NULL;
    }
    if (field_0x4c) {
        field_0x4c->Release();
        field_0x4c = NULL;
    }
    if (directDraw) {
        directDraw->Release();
        directDraw = NULL;
    }
}

// The DirectShow SDK's multimedia-streaming open sequence: opens `file` as
// multimedia streams with a video stream, and makes the frame surface and
// its stream sample.
//! codegen: every result kept in `hr`, as the SDK's CHECK_ERROR does; the width set before the height -> MEDIACONTROL.md#mediacontrolopen
MediaControl* MediaControl::Open(RenderTarget* target, const char* file,
                                                  void (*done)(UIDialog* dialog), UIDialog* owner)
{
    IDirectDrawSurface7* surface;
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
    if (CoCreateInstance(*(const GUID*)&CLSID_AMMultiMediaStream, NULL, CLSCTX_INPROC_SERVER,
                         *(const GUID*)&IID_IAMMultiMediaStream, (void**)&multiMediaStream)) {
        goto failed;
    }
    hr = multiMediaStream->Initialize(STREAMTYPE_READ, 0, NULL);
    if (FAILED(hr)) {
        goto failed;
    }
    hr = multiMediaStream->AddMediaStream(displayDirectDraw, &MSPID_PrimaryVideo, 0, NULL);
    if (FAILED(hr)) {
        goto failed;
    }
    // A machine without a sound card still plays the video.
    hr = multiMediaStream->AddMediaStream(NULL, &MSPID_PrimaryAudio, AMMSF_ADDDEFAULTRENDERER, NULL);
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
    hr = videoDrawStream->GetFormat(&format, NULL, NULL, NULL);
    if (FAILED(hr)) {
        goto failed;
    }
    frameWidth = format.width;
    frameHeight = format.height;
    surface = NULL;
    hr = TARGET()->targetDisplay->directDraw->QueryInterface(&IID_IDirectDraw, (void**)&directDraw);
    if (hr != S_OK) {
        goto failed;
    }
    hr = directDraw->CreateSurface((DDSurfaceDesc2*)&format, &surface, NULL);
    if (hr != S_OK) {
        goto failed;
    }
    hr = videoDrawStream->CreateSample(surface, NULL, DDSFF_PROGRESSIVERENDER, &videoSample);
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
    hr = displayDirectDraw->CreateSurface(&frameDesc, &frameSurface, NULL);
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
    return NULL;
}

void MediaControl::Disable()
{
    GameObject::Disable();
    SetPaused(1);
}

void MediaControl::Enable()
{
    GameObject::Enable();
    SetPaused(0);
}

void MediaControl::OnDisable()
{
    GameObject::OnDisable();
    SetPaused(1);
}

void MediaControl::OnEnable()
{
    GameObject::OnEnable();
    SetPaused(0);
}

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
            BlitFrame(frameSurface, frameRect, NULL, DDBLT_WAIT);
            if (videoSample->Update(SSUPDATE_ASYNC, NULL, NULL, 0) < 0) {
                return 0;
            }
        }
    }
    return 1;
}

int MediaControl::OnDeactivate()
{
    SetPaused(1);
    return GameObject::OnDeactivate();
}

int MediaControl::OnActivate()
{
    SetPaused(0);
    return GameObject::OnActivate();
}

// Runs the streams again and asks the sample for the next frame.
//! codegen: `do`/`while (0)` with breaks, so the shared `return 0` comes before `return 1` -> MEDIACONTROL.md#mediacontrolrestart
int MediaControl::Restart()
{
    do {
        if (multiMediaStream->SetState(STREAMSTATE_RUN) < 0) {
            break;
        }
        if (videoSample->Update(0, NULL, NULL, 0) < 0) {
            break;
        }
        return 1;
    } while (0);
    return 0;
}

void MediaControl::Stop()
{
    if (IsRunning() && multiMediaStream->SetState(STREAMSTATE_STOP) >= 0) {
        SeekToStart();
    }
}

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

int MediaControl::Seek(__int64 time)
{
    return multiMediaStream->Seek(time) >= 0;
}

int MediaControl::SeekToStart()
{
    return Seek(0);
}

int MediaControl::IsRunning()
{
    int state;
    if (multiMediaStream->GetState(&state) >= 0 && state == STREAMSTATE_RUN) {
        return 1;
    }
    return 0;
}

int MediaControl::GetPosition(__int64* time)
{
    return multiMediaStream->GetTime(time) >= 0;
}

int MediaControl::GetDuration(__int64* duration)
{
    return multiMediaStream->GetDuration(duration) >= 0;
}

long MediaControl::BlitFrame(IDirectDrawSurface7* destination, void* destinationRect,
                                         void* sourceRect, int flags)
{
    if (!sampleSurface) {
        return E_FAIL;
    }
    return destination->Blt(destinationRect, sampleSurface, sourceRect, flags, NULL);
}
