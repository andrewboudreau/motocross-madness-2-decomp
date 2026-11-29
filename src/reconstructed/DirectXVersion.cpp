// DirectXVersion.cpp (provisional name): the DirectX probe 0x00448560
// (1011 bytes, strict exact), the first function of the gap between
// DebugOverlay.cpp and dirlist.cpp, before the control-layout code in
// DeviceSetup.cpp. No __FILE__ or RTTI. Whether it shares that unit is
// unproven; under alphabetical linking the SDK file name GetDXVer.cpp cannot
// sit in this gap as its own object (strong inference). See
// docs/DEVICESETUP.md and docs/PUBLISHED_SOURCES.md.
//
// It is the DirectX SDK's GetDXVersion sample (GetDXVer.cpp, DirectX 6 body
// with the DirectX 7 SDK's DirectDraw7 test; external context, reconstructed
// from memory of the published listing, not from a copy). The sample's
// declarations, return blocks and tests are kept; the changes below are each
// confirmed from retail's bytes:
// - no OutputDebugString diagnostics and no DirectMusic test;
// - a third output reports whether "Blade.dll" (the software rasterizer)
//   loads: on NT 5, and on Windows 9x in place of DDRAW.DLL when present;
// - NT 5 reports 0x700 without probing DirectDraw;
// - a failed DDRAW.DLL load returns without FreeLibrary;
// - a failed Surface3 or Surface4 query also releases the surface;
// - 0x501 for builds above 1353, tested after the Surface3 query.
// Kept from the sample: NT below 4 clears the platform, not the version, and
// DINPUT.DLL is freed before its entry point is tested.
//
// Source forms that matter (strict scores of the alternatives):
// - the DirectDraw7 test as two early returns; the combined
//   `if (create && SUCCEEDED(...))` swaps edi and ebp for the whole function
//   (165/1011, 1006 bytes);
// - `(dwBuildNumber & 0xffff)`; LOWORD gives 835/1011;
// - the Surface3 failure's `pSurf->Release()`; without it 808/1011.

#include <windows.h>
#include <ddraw.h>

#include "DeviceSetup.h"

typedef HRESULT(WINAPI* DIRECTDRAWCREATE)(GUID*, LPDIRECTDRAW*, IUnknown*);
typedef HRESULT(WINAPI* DIRECTDRAWCREATEEX)(GUID*, VOID**, REFIID, IUnknown*);
typedef HRESULT(WINAPI* DIRECTINPUTCREATE)(HINSTANCE, DWORD, VOID**, IUnknown*);

// The VC6 DDRAW.H is the DirectX 5 header; the two later interface IDs come
// from DirectXGuids.cpp (retail values at the commented addresses).
extern "C" const GUID IID_IDirectDrawSurface4; // 0x005560f0
extern "C" const GUID IID_IDirectDraw7;        // 0x005560b0

// 0x00448560
void GetDXVersion(DWORD* pdwDXVersion, DWORD* pdwDXPlatform, DWORD* pdwBlade)
{
    HRESULT              hr;
    HINSTANCE            DDHinst = 0;
    HINSTANCE            DIHinst = 0;
    LPDIRECTDRAW         pDDraw = 0;
    LPDIRECTDRAW2        pDDraw2 = 0;
    DIRECTDRAWCREATE     DirectDrawCreate = 0;
    DIRECTDRAWCREATEEX   DirectDrawCreateEx = 0;
    DIRECTINPUTCREATE    DirectInputCreate = 0;
    OSVERSIONINFO        osVer;
    LPDIRECTDRAWSURFACE  pSurf = 0;
    LPDIRECTDRAWSURFACE3 pSurf3 = 0;
    IUnknown*            pSurf4 = 0;   // IDirectDrawSurface4 (DirectX 6)

    // The Windows platform first.
    osVer.dwOSVersionInfoSize = sizeof(osVer);
    if (!GetVersionEx(&osVer))
    {
        *pdwDXVersion = 0;
        *pdwDXPlatform = 0;
        return;
    }

    if (osVer.dwPlatformId == VER_PLATFORM_WIN32_NT)
    {
        *pdwDXPlatform = VER_PLATFORM_WIN32_NT;

        // No DirectX before NT 4. As in the sample, this clears the
        // platform, not the version.
        if (osVer.dwMajorVersion < 4)
        {
            *pdwDXPlatform = 0;
            return;
        }

        if (osVer.dwMajorVersion == 4)
        {
            // NT 4 has DirectX 2; Service Pack 3 adds DirectInput (DirectX 3).
            *pdwDXVersion = 0x200;

            DIHinst = LoadLibrary("DINPUT.DLL");
            if (DIHinst == 0)
            {
                return;
            }

            DirectInputCreate = (DIRECTINPUTCREATE)GetProcAddress(DIHinst, "DirectInputCreateA");
            FreeLibrary(DIHinst);

            if (DirectInputCreate == 0)
            {
                return;
            }

            *pdwDXVersion = 0x300;
            return;
        }

        // Windows 2000 or later.
        *pdwDXVersion = 0x700;
        DDHinst = LoadLibrary("Blade.dll");
        if (DDHinst == 0)
        {
            *pdwBlade = 0;
            return;
        }
        *pdwBlade = 1;
        FreeLibrary(DDHinst);
        return;
    }

    // Windows 9x.
    *pdwDXPlatform = VER_PLATFORM_WIN32_WINDOWS;

    DDHinst = LoadLibrary("Blade.dll");
    *pdwBlade = 1;
    if (DDHinst == 0)
    {
        *pdwBlade = 0;
        DDHinst = LoadLibrary("DDRAW.DLL");
        if (DDHinst == 0)
        {
            *pdwDXVersion = 0;
            *pdwDXPlatform = 0;
            return;
        }
    }

    DirectDrawCreate = (DIRECTDRAWCREATE)GetProcAddress(DDHinst, "DirectDrawCreate");
    if (DirectDrawCreate == 0)
    {
        *pdwDXVersion = 0;
        *pdwDXPlatform = 0;
        FreeLibrary(DDHinst);
        return;
    }

    hr = DirectDrawCreate(NULL, &pDDraw, NULL);
    if (FAILED(hr))
    {
        *pdwDXVersion = 0;
        *pdwDXPlatform = 0;
        FreeLibrary(DDHinst);
        return;
    }

    // A DirectDraw object: at least DirectX 1.
    *pdwDXVersion = 0x100;

    hr = pDDraw->QueryInterface(IID_IDirectDraw2, (VOID**)&pDDraw2);
    if (FAILED(hr))
    {
        pDDraw->Release();
        FreeLibrary(DDHinst);
        return;
    }

    // IDirectDraw2: at least DirectX 2.
    pDDraw2->Release();
    *pdwDXVersion = 0x200;

    // DirectInput arrived with DirectX 3.
    DIHinst = LoadLibrary("DINPUT.DLL");
    if (DIHinst == 0)
    {
        pDDraw->Release();
        FreeLibrary(DDHinst);
        return;
    }

    DirectInputCreate = (DIRECTINPUTCREATE)GetProcAddress(DIHinst, "DirectInputCreateA");
    FreeLibrary(DIHinst);

    if (DirectInputCreate == 0)
    {
        FreeLibrary(DDHinst);
        pDDraw->Release();
        return;
    }

    *pdwDXVersion = 0x300;

    // IDirectDrawSurface3 means DirectX 5; it needs a surface to query.
    DDSURFACEDESC ddsd;
    ZeroMemory(&ddsd, sizeof(ddsd));
    ddsd.dwSize = sizeof(ddsd);
    ddsd.dwFlags = DDSD_CAPS;
    ddsd.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;

    hr = pDDraw->SetCooperativeLevel(NULL, DDSCL_NORMAL);
    if (FAILED(hr))
    {
        pDDraw->Release();
        FreeLibrary(DDHinst);
        *pdwDXVersion = 0;
        return;
    }

    hr = pDDraw->CreateSurface(&ddsd, &pSurf, NULL);
    if (FAILED(hr))
    {
        pDDraw->Release();
        FreeLibrary(DDHinst);
        *pdwDXVersion = 0;
        return;
    }

    if (FAILED(pSurf->QueryInterface(IID_IDirectDrawSurface3, (VOID**)&pSurf3)))
    {
        pSurf->Release();
        pDDraw->Release();
        FreeLibrary(DDHinst);
        return;
    }

    *pdwDXVersion = 0x500;
    if ((osVer.dwBuildNumber & 0xffff) > 1353)
        *pdwDXVersion = 0x501;

    // IDirectDrawSurface4 arrived with DirectX 6.
    if (FAILED(pSurf->QueryInterface(IID_IDirectDrawSurface4, (VOID**)&pSurf4)))
    {
        pSurf->Release();
        pDDraw->Release();
        FreeLibrary(DDHinst);
        return;
    }

    *pdwDXVersion = 0x600;
    pSurf->Release();
    pDDraw->Release();

    // DirectX 7 if a DirectDraw7 object can be created. Written as the
    // sample's two early returns; the combined test (`if (create != NULL &&
    // SUCCEEDED(...))`) swaps edi and ebp for the whole function (165 of 1011).
    IUnknown* pDD7;
    DirectDrawCreateEx = (DIRECTDRAWCREATEEX)GetProcAddress(DDHinst, "DirectDrawCreateEx");
    if (NULL == DirectDrawCreateEx)
    {
        FreeLibrary(DDHinst);
        return;
    }

    if (FAILED(DirectDrawCreateEx(NULL, (VOID**)&pDD7, IID_IDirectDraw7, NULL)))
    {
        FreeLibrary(DDHinst);
        return;
    }

    *pdwDXVersion = 0x700;
    pDD7->Release();

    FreeLibrary(DDHinst);
}
