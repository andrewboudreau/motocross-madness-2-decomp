// MediaControl.h
//
// The movie player behind the menus' video control (UIVideoStatic):
// MediaControl plays a movie file through DirectShow's multimedia streams
// and draws its frames into a DirectDraw surface. The streaming interfaces
// are declared here by slot, in the amstream.h and mmstream.h layouts.
#ifndef MEDIA_CONTROL_H
#define MEDIA_CONTROL_H

#include "GameObject.h"
#include "Guid.h"
#include "RenderInterfaces.h"

class UIDialog;

// The DDSURFACEDESC layout, as IDirectDrawMediaStream::GetFormat
// fills it.
struct DDSurfaceDesc {
    unsigned long size;
    unsigned long flags;
    unsigned long height;
    unsigned long width;
    long pitch;                               // lPitch (a union with dwLinearSize)
    unsigned long backBufferCount;            // dwBackBufferCount
    unsigned long mipMapCount;                // dwMipMapCount (a union with the z-buffer depth and refresh rate)
    unsigned long alphaBitDepth;              // dwAlphaBitDepth
    unsigned long reserved;                   // dwReserved
    void* surface;                            // lpSurface
    unsigned char field_0x28[0x6c - 0x28];    // the four DDCOLORKEYs, ddpfPixelFormat and ddsCaps
};

// IStreamSample / IDirectDrawStreamSample.
struct IDirectDrawStreamSample {
    virtual long __stdcall QueryInterface(const Guid* iid, void** object);
    virtual long __stdcall AddRef();
    virtual long __stdcall Release();
    virtual long __stdcall GetMediaStream();
    virtual long __stdcall GetSampleTimes();
    virtual long __stdcall SetSampleTimes();
    virtual long __stdcall Update(unsigned long flags, void* event, void* apc, unsigned long context);
    virtual long __stdcall CompletionStatus(unsigned long flags, unsigned long milliseconds);
};

// IMediaStream / IDirectDrawMediaStream.
struct IDirectDrawMediaStream {
    virtual long __stdcall QueryInterface(const Guid* iid, void** object);
    virtual long __stdcall AddRef();
    virtual long __stdcall Release();
    virtual long __stdcall GetMultiMediaStream();
    virtual long __stdcall GetInformation();
    virtual long __stdcall SetSameFormat();
    virtual long __stdcall AllocateSample();
    virtual long __stdcall CreateSharedSample();
    virtual long __stdcall SendEndOfStream();
    virtual long __stdcall GetFormat(DDSurfaceDesc* current, void* palette,
                                     DDSurfaceDesc* desired, unsigned long* flags);
    virtual long __stdcall SetFormat();
    virtual long __stdcall GetDirectDraw();
    virtual long __stdcall SetDirectDraw();
    virtual long __stdcall CreateSample(IDirectDrawSurface7* surface, const void* rect,
                                        unsigned long flags, IDirectDrawStreamSample** sample);
};

// IMultiMediaStream / IAMMultiMediaStream.
struct IAMMultiMediaStream {
    virtual long __stdcall QueryInterface(const Guid* iid, void** object);
    virtual long __stdcall AddRef();
    virtual long __stdcall Release();
    virtual long __stdcall GetInformation();
    virtual long __stdcall GetMediaStream(const Guid* purpose, IDirectDrawMediaStream** stream);
    virtual long __stdcall EnumMediaStreams();
    virtual long __stdcall GetState(int* state);
    virtual long __stdcall SetState(int state);
    virtual long __stdcall GetTime(__int64* time);
    virtual long __stdcall GetDuration(__int64* duration);
    virtual long __stdcall Seek(__int64 time);
    virtual long __stdcall GetEndOfStreamEventHandle();
    virtual long __stdcall Initialize(int type, unsigned long flags, void* graph);
    virtual long __stdcall GetFilterGraph();
    virtual long __stdcall GetFilter();
    virtual long __stdcall AddMediaStream(void* object, const Guid* purpose, unsigned long flags,
                                          IDirectDrawMediaStream** stream);
    virtual long __stdcall OpenFile(const unsigned short* file, unsigned long flags);
};

class MediaControl : public GameObject {
public:
    MediaControl(int flags);
    virtual ~MediaControl();
    // Each calls GameObject's, then pauses (Disable, OnDisable) or resumes
    // (Enable, OnEnable) the movie.
    virtual void Disable();
    virtual void Enable();
    virtual void OnDisable();
    virtual void OnEnable();
    virtual int Tick(float frameTime);                 // next frame, end of movie
    virtual int SetPaused(int value);            // pauses (value != 0) or resumes
    virtual int OnDeactivate();
    virtual int OnActivate();

    // 1 when DirectShow's filter graph can be created.
    static int IsDirectShowInstalled();
    // Opens `file` for `target`; `done` is called with `owner`
    // at its end. Releases itself and returns 0 when it fails.
    MediaControl* Open(RenderTarget* target, const char* file, void (*done)(UIDialog* dialog),
                                        UIDialog* owner);
    int Restart();
    void Stop();
    int Seek(__int64 time);
    int SeekToStart();
    int IsRunning();
    int GetPosition(__int64* time);
    int GetDuration(__int64* duration);
    // Blits the frame into `destination`.
    long BlitFrame(IDirectDrawSurface7* destination, void* destinationRect, void* sourceRect, int flags);

    IDirectDrawSurface7* frameSurface;  // the frame's surface (the display's DirectDraw)
    int frameWidth;                           // the video format's width
    int frameHeight;                          // and height
    IDirectDrawSurface7* sampleSurface; // the sample's surface (IDirectDrawSurface4)
    int frameRect[4];
    IDirectDrawSurface7* field_0x4c;    // released by the destructor only
    IAMMultiMediaStream* multiMediaStream;
    IDirectDraw7* directDraw; // IDirectDraw of the display's DirectDraw
    IDirectDraw7* displayDirectDraw; // the display's DirectDraw (not released)
    IDirectDrawMediaStream* videoStream; // the primary video stream
    IDirectDrawMediaStream* videoDrawStream; // its DirectDraw stream
    IDirectDrawStreamSample* videoSample;
    union {
        __int64 pausedTime;                   // the time SetPaused saves
        struct {
            unsigned long pausedTimeLow;
            long pausedTimeHigh;
        };
    };
    void (*doneCallback)(UIDialog* dialog);   // called with doneOwner at the movie's end
    UIDialog* doneOwner;
    unsigned char resumeAfterPause : 1;       // was running when SetPaused paused it
};

#endif
