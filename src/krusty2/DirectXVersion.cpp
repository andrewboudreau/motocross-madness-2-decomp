// DirectXVersion.cpp
//
// The DirectX version check: the DirectX SDK's GetDXVersion sample, with a
// third output that says whether the software rasterizer "Blade.dll" loads
// (on Windows 2000, and on Windows 9x in place of DDRAW.DLL when present).

#include <windows.h>
#include <ddraw.h>

#include "DeviceSetup.h"

typedef HRESULT(WINAPI* DIRECTDRAWCREATE)(GUID*, LPDIRECTDRAW*, IUnknown*);
typedef HRESULT(WINAPI* DIRECTDRAWCREATEEX)(GUID*, VOID**, REFIID, IUnknown*);
typedef HRESULT(WINAPI* DIRECTINPUTCREATE)(HINSTANCE, DWORD, VOID**, IUnknown*);

// The VC6 DDRAW.H is the DirectX 5 header; the two later interface IDs come
// from DirectXGuids.cpp.
extern "C" const GUID IID_IDirectDrawSurface4;
extern "C" const GUID IID_IDirectDraw7;

//! codegen: the DirectDraw7 test's two early returns, and & 0xffff on the build -> DEVICESETUP.md#getdxversion
void GetDXVersion(DWORD* pdwDXVersion, DWORD* pdwDXPlatform, DWORD* pdwBlade)
{
    HRESULT              hr;
    HINSTANCE            DDHinst = NULL;
    HINSTANCE            DIHinst = NULL;
    LPDIRECTDRAW         pDDraw = NULL;
    LPDIRECTDRAW2        pDDraw2 = NULL;
    DIRECTDRAWCREATE     DirectDrawCreate = NULL;
    DIRECTDRAWCREATEEX   DirectDrawCreateEx = NULL;
    DIRECTINPUTCREATE    DirectInputCreate = NULL;
    OSVERSIONINFO        osVer;
    LPDIRECTDRAWSURFACE  pSurf = NULL;
    LPDIRECTDRAWSURFACE3 pSurf3 = NULL;
    IUnknown*            pSurf4 = NULL;   // IDirectDrawSurface4 (DirectX 6)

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
            if (DIHinst == NULL)
            {
                return;
            }

            DirectInputCreate = (DIRECTINPUTCREATE)GetProcAddress(DIHinst, "DirectInputCreateA");
            FreeLibrary(DIHinst);

            if (DirectInputCreate == NULL)
            {
                return;
            }

            *pdwDXVersion = 0x300;
            return;
        }

        // Windows 2000 or later.
        *pdwDXVersion = 0x700;
        DDHinst = LoadLibrary("Blade.dll");
        if (DDHinst == NULL)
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
    if (DDHinst == NULL)
    {
        *pdwBlade = 0;
        DDHinst = LoadLibrary("DDRAW.DLL");
        if (DDHinst == NULL)
        {
            *pdwDXVersion = 0;
            *pdwDXPlatform = 0;
            return;
        }
    }

    DirectDrawCreate = (DIRECTDRAWCREATE)GetProcAddress(DDHinst, "DirectDrawCreate");
    if (DirectDrawCreate == NULL)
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
    if (DIHinst == NULL)
    {
        pDDraw->Release();
        FreeLibrary(DDHinst);
        return;
    }

    DirectInputCreate = (DIRECTINPUTCREATE)GetProcAddress(DIHinst, "DirectInputCreateA");
    FreeLibrary(DIHinst);

    if (DirectInputCreate == NULL)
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

    // DirectX 7 if a DirectDraw7 object can be created.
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
